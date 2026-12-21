"""Identify the *inside* of paired carriageways, including across 1 km tile seams.
Build in east/south metres, using the post-survey road widths that Unreal renders.
"""
from collections import defaultdict
import json
import math
from pathlib import Path
import struct
import sys
import zlib

import numpy as np
import shapely as g

from field_base import db, district, ref, book, earth
from footway_source import CARRIAGE, read_index, write_index, polygons, OUTPUT


def size(v):
    return np.linalg.norm(v,axis=-1)


def dot(a,b):
    return (a*b).sum(-1)


def right(x):
    return np.stack((-x[...,1],x[...,0]),axis=-1)


def unit(x):
    return x/np.maximum(.000001,size(x)[...,None])


def legs(lines):
    p,idx=g.get_coordinates(lines,return_index=True)
    valid=(idx[:-1]==idx[1:])&(size(np.diff(p,axis=0))>.08)
    return p[:-1][valid],p[1:][valid],idx[:-1][valid]


def tiles():
    return sorted(db.glob('*[0-9]_*[0-9].bin'))


def read_tile(file):
    data=zlib.decompress(file.read_bytes()[4:])
    n=50816
    def take(fmt):
        nonlocal n
        result=struct.unpack_from('<'+fmt,data,n)
        n+=struct.calcsize('<'+fmt)
        return result
    obstacles=[]
    for k in range(take('i')[0]):
        height,kind,r,count,mesh=take('fiiii')
        ends=take('i'*r)
        if kind!=5 and ends[0]>2:
            obstacles.append(np.frombuffer(data,dtype='<f4',count=ends[0]*2,offset=n).reshape(-1,2))
        n+=8*count+4*mesh
    paths=[]
    for k in range(take('i')[0]):
        _,flags,_,count=take('fiii')
        pts=np.frombuffer(data,dtype='<f4',count=count*3,offset=n).reshape(-1,3)[:,:2]
        paths.append((flags,pts))
        n+=12*count
    trees=take('i')[0]
    trunks=np.frombuffer(data,dtype='<f4',count=trees*3,offset=n).reshape(-1,3)[:,:2]
    n+=12*trees
    npins=take('i')[0]
    pins=np.frombuffer(data,dtype='<f4',count=npins*3,offset=n).reshape(-1,3)
    assert len(data)==n+12*npins
    return obstacles,paths,trunks,pins


def prepare_streets(atlas,cache):
    """Verify the survey join in game order. Use packed vertices even at tile boundaries."""
    tags=json.loads((cache/'ways.json').read_bytes())
    table=defaultdict(list)
    for line in (atlas/'roads.jsonl').open(encoding='utf8'):
        t,idx,way,w,n,s,f,typ,name,p=json.loads(line)
        assert len(table[t])==idx
        table[t].append((int(way),w,n,s,f,typ,name,p[0]))
    rec=[]; lines=[]; pins=[]; blocks=[];trees=[]
    for tile in tiles():
        t=tile.stem
        walls,roads,trunks,spots=read_tile(tile)
        assert len(roads)==len(table[t])
        for i,(flags,xy) in enumerate(roads):
            way,w,n,s,f,typ,name,start=table[t][i]
            assert flags==f and math.dist(start,xy[0])<.12
            if flags&3:
                continue
            l=g.LineString(xy)
            if l.length<.1:
                continue
            left=rightside=0
            blocked=typ in CARRIAGE
            if str(way) in tags:
                left,rightside,closed,waypoints=tags[str(way)]
                blocked|=closed
                if len(waypoints)>=2:
                    axis=g.LineString(waypoints)
                    mid=l.interpolate(.5,normalized=True)
                    h=axis.project(mid)
                    u=np.subtract(axis.interpolate(h+1).coords[0],axis.interpolate(max(0,h-1)).coords[0])
                    v=np.subtract(l.interpolate(.51,normalized=True).coords[0],l.interpolate(.49,normalized=True).coords[0])
                    if axis.distance(mid)>1.4 or abs(dot(unit(u),unit(v)))<.65:
                        left=rightside=0
                    elif dot(u,v)<0:
                        left,rightside=rightside,left
            lines.append(l)
            rec.append((t,i,way,w,n,s,f,name or '',left,rightside,blocked))
        trees.extend(trunks)
        pins.extend((t,i,float(p[0]),float(p[1]),int(p[2])) for i,p in enumerate(spots) if p[2]<=2)
        blocks.extend([g.LineString(v) for v in walls])
    # Closed outlines for the collision check, including buildings over a tile edge.
    write_index(cache/'blocks.npz',blocks)
    np.save(cache/'trees.npy',np.array(trees,dtype='<f4').reshape(-1,2))
    columns='tile order way width lanes limit flags name left right blocked'.split()
    write_index(cache/'roads.npz',lines,**dict(zip(columns,zip(*rec))))
    (cache/'pins.json').write_text(json.dumps(pins,separators=(',',':')))
    print('Survey',len(tiles()),len(lines),len(blocks),len(trees),len(pins),flush=True)


class Streets:
    def __init__(self,cache):
        self.lines,fields=read_index(cache/'roads.npz')
        self.__dict__.update(fields)
        self.half=self.width*.5
        self.one=(self.flags&8)>0
        self.major=(self.flags&4)>0
        self.index=g.STRtree(self.lines)
        self.a,self.b,self.ids=legs(self.lines)
        self.axis=unit(self.b-self.a)
        self.length=size(self.b-self.a)

    def segment_tree(self):
        return g.STRtree(g.linestrings(np.stack((self.a,self.b),axis=1)))


def paired_roads(roads,cache):
    """Orthogonal transects from the inner edge. Do not treat an arbitrary close
    road through a junction or the rail/foot line of a bridge as an opposite lane.
    Rows have a 0.2 m overlap so a knot cannot open a gap for an actor.
    """
    r=roads
    idx=np.flatnonzero(r.one[r.ids] & (r.major[r.ids]|(r.width[r.ids]>=4.5)))
    sub=g.STRtree(g.linestrings(np.stack([r.a[idx],r.b[idx]],1)))
    n=np.maximum(1,np.ceil(r.length[idx]/3.5).astype(int))
    segment=np.repeat(idx,n)
    width=(r.length[idx]/n).repeat(n)
    middle=np.arange(len(segment))-np.repeat(n.cumsum()-n,n)+.5
    point=r.a[segment]+r.axis[segment]*(width*middle)[:,None]
    inside=-right(r.axis[segment])
    route=r.ids[segment]
    half=r.half[route]
    check=point+inside*(half[:,None]+7.5)
    i,j=sub.query(g.points(check),predicate='dwithin',distance=26.)
    k=idx[j]
    other=r.ids[k]
    # Opposite streams, same name or sufficiently similar scale and separation.
    diff=dot(inside[i],right(r.axis[k]))
    near=dot(point[i]-r.a[k],r.axis[k])
    gap0=dot(r.a[k]-point[i],right(r.axis[k]))/np.maximum(diff,.01)
    along=near+gap0*dot(inside[i],r.axis[k])
    distance=gap0-half[i]-r.half[other]
    shared=(r.name[route[i]]!='')&(r.name[route[i]]==r.name[other])
    ok=(other!=route[i])&(diff>.84)&(distance>-.7)&(distance<np.where(shared,26.,9.))&(
        (along>=-1.6)&(along<=r.length[k]+1.6))&(shared|((diff>.93)&(r.major[route[i]]|r.major[other])))
    i,k,other,shared,distance=(val[ok] for val in (i,k,other,shared,distance))
    rank=np.lexsort((k,distance+~shared*10,i))
    rank=rank[np.r_[True,i[rank][1:]!=i[rank][:-1]]]
    i,k,other,shared,distance=(val[rank] for val in (i,k,other,shared,distance))
    # The small overrun takes care of fragmented intersections on the far side.
    a=point[i]+inside[i]*(half[i]-.36)[:,None]
    b=point[i]+inside[i]*(half[i]+np.maximum(.01,distance)+.36)[:,None]
    l=r.axis[segment[i]]*(width[i,None]*.5+.2)
    ring=np.stack([a-l,a+l,b+l,b-l,a-l],1)
    corridors=g.polygons(ring)
    stop=np.load(cache/'sites.npz')['stops']
    bs=g.STRtree(g.points(stop))
    platforms=np.zeros(len(i),bool)
    platforms[bs.query(corridors,predicate='dwithin',distance=2.4)[0]]=True
    boundary,attr=read_index(cache/'marking.npz')
    streetmask=attr['kinds']==1
    bus=g.STRtree(boundary[~streetmask])
    bus_match=np.zeros(len(i),bool)
    bus_match[bus.query(corridors,predicate='dwithin',distance=2.5)[0]]=True
    count=len(i)
    print('Paired roads',count,'sections, width > 1.5m',int((distance>1.5).sum()),
          'near platform',int(platforms.sum()),'bus lanes',int(bus_match.sum()),flush=True)
    np.savez(cache/'pairs.npz',rings=ring.astype('<f4'),left=route[i],right=other,seg=segment[i],opp=k,
             a=a,b=b,halfwidth=l,same=shared,gap=distance,stops=platforms,blue=bus_match)


if __name__=='__main__':
    atlas,cache=map(Path,sys.argv[1:])
    prepare_streets(atlas,cache)
    paired_roads(Streets(cache),cache)
