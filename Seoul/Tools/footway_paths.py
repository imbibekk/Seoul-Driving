"""Replace inferred crowd lines with continuous spans of measured walking links.
The active game never falls back to the offset network if this data is missing.
"""
import csv
from collections import Counter
import json
import math
from pathlib import Path
import struct
import sys
import time
import zlib

import numpy as np
import shapely as g

from field_base import db, ref, district, regions, root, sha
from footway_source import (OUTPUT,TILES,CITY,SHARED,SIDEWALK,OSM_PATH,TAG,read_index,write_index)
from footway_space import WalkSpace, clip, simple
from footway_roads import tiles, legs, unit, dot, size
from footway_check import by_district

KINDS={CITY:'Seoul link', SHARED:'Seoul shared link', SIDEWALK:'OSM sidewalk',
       OSM_PATH:'OSM path', TAG:'OSM sidewalk side'}
MIN_LENGTH=8.05


def inside(paths,idx):
    area=g.union_all([g.Polygon(v['ring']).buffer(0) for v in regions])
    g.prepare(area)
    valid=g.contains(area,paths)
    fringe=np.flatnonzero((~valid)&g.intersects(area,paths))
    fragment,owner=simple(g.intersection(paths[fringe],area),idx[fringe],MIN_LENGTH)
    return np.r_[paths[valid],fragment],np.r_[idx[valid],owner]


def no_twins(paths,idx,sources):
    result=[];ids=[]
    for typ in [SIDEWALK,CITY,OSM_PATH,TAG,SHARED]:
        use=sources[idx]==typ
        p=paths[use];v=idx[use]
        if result:
            # A single sidewalk is often present in both sources. Prefer the
            # detailed geometry. Suppress overlapping lengths only, not a
            # second sidewalk on the other side of a street.
            tree=g.STRtree(np.concatenate(result))
            p,v=clip(p,v,tree,1.85,MIN_LENGTH)
        result.append(p);ids.append(v)
    return np.concatenate(result),np.concatenate(ids)


def join_seams(paths,source,ids):
    """Only weld identical endpoints of the same role and dataset. At a branch
    keep separate walks. Never bridge nearby but disconnected sidewalk ends.
    """
    ends=g.get_coordinates(np.column_stack([g.get_point(paths,0),g.get_point(paths,-1)]))
    key=np.column_stack([np.rint(ends*1000).astype('i8'),source.repeat(2)])
    _,pos,rev,num=np.unique(key,axis=0,return_inverse=True,return_counts=True,return_index=True)
    order=np.argsort(rev,kind='stable')
    pair=np.full(len(key),-1,dtype=int)
    start=(num.cumsum()-num)[num==2]
    a,b=order[start],order[start+1]
    m=(a//2!=b//2)&(size(ends[a]-ends[b])<.0015)
    a=a[m];b=b[m]
    pair[a]=b;pair[b]=a
    visited=np.zeros(len(paths),bool)
    merged=[];linkids=[];classes=[]
    # Use open endpoints first, then any closed circuits left over.
    xy,ix=g.get_coordinates(paths,return_index=True)
    bounds=np.r_[0,np.cumsum(np.bincount(ix,minlength=len(paths)))]
    for k in np.r_[np.flatnonzero(pair<0),np.arange(len(paths))*2]:
        n=k//2
        if visited[n]:
            continue
        parts=[];links=[];distance=0
        while k>=0 and not visited[k//2]:
            j=k//2
            verts=xy[bounds[j]:bounds[j+1]]
            if k&1:verts=verts[::-1]
            if parts:
                u=parts[-1][-1]-parts[-1][-2] if len(parts[-1])>1 else parts[-1][0]-parts[-2][-1]
                v=verts[1]-verts[0]
                if u@v<-.45*np.linalg.norm(u)*np.linalg.norm(v) or distance>430.:
                    break
                verts=verts[1:]
            parts.append(verts)
            links.append(int(ids[j]))
            distance+=paths[j].length
            visited[j]=True
            k=pair[k^1]
        merged.append(g.LineString(np.vstack(parts) if len(parts)>1 else parts[0]))
        linkids.append(links)
        classes.append(int(source[n]))
    assert visited.all()
    return np.array(merged),np.array(classes),linkids


def round_corners(lines):
    # Quadratic corner rounding. With .82 m of trim, the deviation from the
    # measured vertex is at most 41 cm, and clearance is rechecked afterwards.
    xy,ids=g.get_coordinates(lines,return_index=True)
    steps=np.diff(xy,axis=0)
    d=size(steps)
    u=unit(steps)
    angle=dot(u[:-1],u[1:])
    mid=(ids[:-2]==ids[1:-1])&(ids[1:-1]==ids[2:])
    inset=np.minimum(.82,.34*np.minimum(d[1:],d[:-1]))
    use=mid&(angle<.979)&(angle>-.56)&(inset>=.32)
    i=np.flatnonzero(use)+1
    count=np.ones(len(xy),int)
    count[i]=6
    a=xy[i]-u[i-1]*inset[use,None];b=xy[i]+u[i]*inset[use,None]
    t=np.linspace(0.,1.,6)[None,:,None]
    arc=(1-t)**2*a[:,None]+2*t*(1-t)*xy[i,None]+t**2*b[:,None]
    out=np.repeat(xy,count,axis=0)
    out[np.cumsum(count)[i,None]-6+np.arange(6)]=arc
    return g.linestrings(out.astype('<f4'),indices=np.repeat(ids,count))


def elevation(lines):
    """Test the exact ground coverage bytes and local ramp grade. The bridge
    renderer and tunnel interiors use separate height models, excluded here.
    """
    bad=np.zeros(len(lines),bool)
    scan=g.segmentize(lines,1.15)
    xy,keys=g.get_coordinates(scan,return_index=True)
    cells=np.floor(xy/1000).astype(int)
    packed=(cells[:,0]+40)*100+cells[:,1]+40
    order=np.argsort(packed,kind='stable')
    files={f.stem:f for f in tiles()}
    starts=np.r_[0,np.flatnonzero(np.diff(packed[order]))+1,len(order)]
    water=np.zeros(len(order),bool)
    z=np.zeros(len(order),'f4')
    for a,b in zip(starts[:-1],starts[1:]):
        pick=order[a:b]
        x,y=cells[pick[0]]
        name=f'{x}_{y}'
        if name not in files:
            bad[keys[pick]]=True
            continue
        f=files[name]
        raw=zlib.decompress((db/'Ground'/f.name).read_bytes()[4:])
        texture=np.frombuffer(raw,dtype='u1').reshape(1024,1024,4)
        terrain=np.frombuffer(zlib.decompress(f.read_bytes()[4:]),'<f4',10201,12).reshape(101,101)
        local=xy[pick]-np.array([x,y])*1000
        ix,iy=local.astype(int).T
        water[pick]=texture[12+iy,12+ix,1]!=0
        grid=local*.1
        px,py=np.minimum(99,grid.astype(int)).T
        dx,dy=(grid-np.column_stack([px,py])).T
        z[pick]=terrain[py,px]*(1.-np.maximum(dx,dy))+terrain[py+1,px+1]*np.minimum(dx,dy)+np.abs(dx-dy)*np.where(dx>=dy,terrain[py,px+1],terrain[py+1,px])
    bad[keys[water]]=True
    steep=(keys[1:]==keys[:-1])&(np.abs(np.diff(z))>.235*size(np.diff(xy,axis=0))+.006)
    bad[keys[:-1][steep]]=True
    return ~bad


def limits(space,paths,src):
    """A per-segment radius also bounds avoidance and passing. Apply the
    lower limit at a corner to prevent cutting inside a road on the next tick.
    """
    xy,ids=g.get_coordinates(paths,return_index=True)
    begin=np.flatnonzero(ids[:-1]==ids[1:])
    edges=g.linestrings(np.stack([xy[begin],xy[begin+1]],1))
    gap=np.full(len(edges),.88,dtype=float)
    unsafe=np.zeros(len(paths),bool)
    for tree,minimum,name in space.physical():
        margin={'road':.32,'safety':.32,'building':.38,'tree':.48,'parked':.35,'access':.66,'barrier':.32}[name]
        (a,b),dist=tree.query_nearest(edges,max_distance=margin+.91,all_matches=False,return_distance=True)
        gap[a]=np.minimum(gap[a],dist-margin)
        unsafe[ids[begin[a[dist<minimum-.109]]]]=True
    for tree,allowed in [(space.pairs,[SIDEWALK,OSM_PATH]),(space.denied,[CITY,SIDEWALK,OSM_PATH])]:
        (a,_),dist=tree.query_nearest(edges,max_distance=1.22,all_matches=False,return_distance=True)
        # A direct sidewalk may only enter a reservation along a mapped
        # segment that already lies there. A nearby path gets no exemption.
        keep=(dist>.01)|~np.isin(src[ids[begin[a]]],allowed)
        gap[a[keep]]=np.minimum(gap[a[keep]],dist[keep]-.02)
        unsafe[ids[begin[a[keep&(dist<=.01)]]]]=True
    # Index i is the limit from knot i to i+1. Include the neighbour on each end.
    lim=np.full(len(xy),.88)
    np.minimum.at(lim,begin,gap)
    np.minimum.at(lim,begin+1,gap)
    out=np.column_stack([xy,lim.clip(0,.88)]).astype('<f4')
    length=size(np.diff(out[:,:2],axis=0))[begin]
    unsafe[ids[begin[(length<.053)|(length>1099.)]]]=True
    dt=np.bincount(ids,minlength=len(paths))
    return ~unsafe,out,np.r_[0,np.cumsum(dt)]


def scout(paths,labels,owner,xyz,starts):
    # Identify a bend with two long clear approaches for the local street
    # shortcuts. Source paths have varying point density, so compare tangents
    # by distance travelled, not by counting vertices.
    choices=[]
    xy,ix=g.get_coordinates(paths,return_index=True)
    change=np.diff(xy,axis=0)
    change[ix[1:]!=ix[:-1]]=0
    u=unit(change)
    a=np.flatnonzero((size(change[:-5])>6.)&(size(change[4:-1])<.48)&(size(change[5:])<.48))
    # Round-corner output has exactly five short arc segments.
    a=a[a+6<len(change)]
    a=a[(ix[a]==ix[a+7])&(size(change[a+6])>7.5)&(size(change[a+5])<.5)]
    cosine=dot(u[a],u[a+6])
    a=a[(cosine<.61)&(cosine>-.5)]
    total=np.r_[0.,size(change).cumsum()]
    centroid=(xy[a+3]+xy[a+4])*.5
    d=district(centroid)
    centres=json.loads((ref/'Cafes/Districts.json').read_bytes())['districts']
    for town,area in enumerate(centres):
        indices=np.flatnonzero(d==town)
        dist=size(centroid[indices]-[area['x'],area['y']])
        # Prefer an unobstructed, two-way passing spot in an active neighbourhood.
        order=indices[np.argsort(dist+80*np.abs(dot(u[a[indices]],u[a[indices]+6])))]
        found=[]
        for k in order:
            j=a[k];index=ix[j]
            start,end=starts[index:index+2]
            enter=total[j+1]-total[start]
            leave=total[j+6]-total[start]
            if enter<9.5 or total[end-1]-total[j+6]<10.5:
                continue
            if np.min(xyz[j:j+8,2])<.525:
                continue
            if any(size(centroid[k]-r['at'])<45. for r in found):
                continue
            found.append(dict(id=int(index),at=centroid[k].round(3).tolist(),enter=round(float(enter),4),
                              leave=round(float(leave),4),source=KINDS[labels[index]],link=owner[index]))
            if len(found)>=36:
                break
        choices.append(dict(name=area['name'],corners=found))
    return choices


def build(cache):
    OUTPUT.mkdir(exist_ok=True,parents=True)
    TILES.mkdir(exist_ok=True,parents=True)
    start=time.monotonic()
    space=WalkSpace(cache)
    def progress(label,paths):
        print(label,len(paths),round(g.length(paths).sum()/1000,1),'km',round(time.monotonic()-start,1),'s',flush=True)
    raw,meta=read_index(cache/'direct.npz')
    paths,which=inside(raw,np.arange(len(raw)))
    progress('inside',paths)
    paths,which=no_twins(paths,which,meta['source'])
    progress('overlaps checked',paths)
    # Store the allowed entitlements before merging. A cut fragment or an
    # unrelated way may not acquire the right to enter a road divider.
    confirmed=np.unique(space.pairs.query(paths,predicate='intersects')[0])
    island_ids=set(meta['ids'][which[confirmed]].tolist())
    links,src,records=join_seams(paths,meta['source'][which],meta['ids'][which])
    progress('joined',links)
    paths=round_corners(g.simplify(links,.025,preserve_topology=False))
    valid,packed,bounds=limits(space,paths,src)
    valid &= g.is_simple(paths)&(g.length(paths)>8.)&(np.diff(bounds)<20000)
    near=np.unique(space.pairs.query(paths,predicate='intersects')[0])
    for ix in near:
        if src[ix] not in (SIDEWALK,OSM_PATH) or not island_ids.intersection(records[ix]):
            valid[ix]=False
    progress('clearance',paths[valid])
    tested=np.flatnonzero(valid)
    valid[tested]=elevation(paths[tested])
    retained=np.flatnonzero(valid)
    current=paths[valid];types=src[valid]
    refs=[records[j] for j in retained]
    keep=np.repeat(valid,np.diff(bounds))
    xyz=packed[keep]
    offsets=np.r_[0,np.cumsum(np.diff(bounds)[valid])]
    assert len(xyz)==offsets[-1] and np.isfinite(xyz).all()
    progress('land and slope',current)
    joins=sum(len(v)-1 for v in refs)
    write_index(cache/'current.npz',current,source=types,ids=np.array([r[0] for r in refs]))
    starts=scout(current,types,refs,xyz,offsets)
    print('Bend options',list(map(lambda v:len(v['corners']),starts)),flush=True)
    assert min(len(v['corners']) for v in starts)>=4
    corners=[]
    for c in starts:
        corners.append(' {'+','.join('{%d,%.4f,%.4f}'%(x['id'],x['enter'],x['leave']) for x in c['corners'])+'}')
    (OUTPUT/'Corners.json').write_text(json.dumps(starts,ensure_ascii=False,separators=(',',':'))+'\n')
    (root/'Source/Seoul/Private/FootwayStarts.inl').write_text(',\n'.join(corners)+'\n')
    outfile=TILES/'Routes.bin'
    with outfile.open('wb') as out:
        out.write(struct.pack('<ii',0x46575032,len(current)))
        for ix,k in enumerate(types):
            block=xyz[offsets[ix]:offsets[ix+1]]
            ring=np.array_equal(block[0,:2],block[-1,:2])
            out.write(struct.pack('<iiq',-len(block) if ring else len(block),int(k),refs[ix][0]))
            out.write(block.tobytes())
    centres=g.get_coordinates(g.line_interpolate_point(current,.5,normalized=True))
    towns=district(centres)
    assert np.all(towns>=0)
    lengths=g.length(current)
    hit=np.unique(space.pairs.query(current,predicate='intersects')[0])
    with (OUTPUT/'Routes.csv').open('w',encoding='utf8') as f:
        wr=csv.writer(f,lineterminator='\n')
        wr.writerow(['route','district','source','link_or_way_ids','metres','enters_mapped_island'])
        allowed=set(hit)
        for j,k in enumerate(types):
            wr.writerow([j,regions[towns[j]]['name'],KINDS[k],' '.join(map(str,refs[j])),round(lengths[j],2),int(j in allowed)])
    result=dict(routes=len(current),km=round(lengths.sum()*.001,2),vertices=len(xyz),seam_joins=joins,
                registered_island_routes=len(hit),sha256=sha(outfile),sources={KINDS[k]:int(np.sum(types==k)) for k in KINDS},
                count=by_district(towns).tolist(),metres=by_district(towns,lengths).round(1).tolist())
    (OUTPUT/'Network.json').write_text(json.dumps(result,indent=2)+'\n')
    print(result,flush=True)


if __name__=='__main__':
    build(Path(sys.argv[1]))
