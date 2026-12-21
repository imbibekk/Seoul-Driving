"""Physical constraints shared by walking, road paint and curb approaches."""
from pathlib import Path
import json
import struct
import time

import numpy as np
import shapely as g

from field_base import db, ref
from footway_source import (read_index, write_index, polygons, SHARED, CITY, OSM_PATH, SIDEWALK,
                            CROSS, OSM_CROSS, WALL, FORBIDDEN, PLATFORM, TAG)
from footway_roads import Streets, legs, unit, size, right, dot
from footway_section import roadway


def field_split(lines,owners):
    """Split a collection into plain paths, retaining the original owner index."""
    pieces,which=g.get_parts(lines,return_index=True)
    return pieces,owners[which]


def ranges(mask):
    lo=np.flatnonzero(mask & ~np.r_[False,mask[:-1]])
    hi=np.flatnonzero(mask & ~np.r_[mask[1:],False])
    return lo,hi


def paired(cache):
    with np.load(cache/'pairs.npz') as z:
        return g.polygons(z['rings'])


def simple(lines,ids,minimum):
    p,which=field_split(lines,ids)
    use=(g.get_type_id(p)==1)&(g.length(p)>=minimum)
    return p[use],which[use]


def buffers(lines,margin):
    return g.buffer(lines,margin,quad_segs=5)


def shapes(tree,indices,margin):
    raw=tree.geometries[indices]
    return raw if margin<=0 else buffers(raw,margin)


def clip(lines,indices,tree,margin,minimum=8.05,verbose=False):
    """Subtract each obstacle from the full polyline. Work on vectorised rounds
    instead of clipping against a small number of sample points on long curves.
    """
    if not len(lines) or not len(tree):
        return lines,indices
    a,b=tree.query(lines,predicate='dwithin',distance=margin)
    if not len(a):
        return lines,indices
    order=np.lexsort((b,a))
    a,b=a[order],b[order]
    unique,first,count=np.unique(a,return_index=True,return_counts=True)
    # Hundreds of registrations may touch the same long path. Combine these
    # locally instead of looping over every feature in the city.
    selected=np.flatnonzero(count>8)
    if len(selected):
        for k in selected:
            which=b[first[k]:first[k]+count[k]]
            union=g.union_all(shapes(tree,which,margin))
            lines[unique[k]]=g.difference(lines[unique[k]],union)
    for k in range(min(8,int(count.max()))):
        active=(count<=8)&(count>k)
        i=unique[active]
        j=b[first[active]+k]
        lines[i]=g.difference(lines[i],shapes(tree,j,margin))
    return simple(lines,indices,minimum)


def ordinary_road_geometry(r):
    # The normal join in MetroDriver uses a miter except at sharp reversals.
    # Include both the visible edge and the radial swath of the segment query.
    area=g.buffer(r.lines,r.half+.03,quad_segs=6,join_style='mitre',mitre_limit=1.42)
    return area


def palace():
    # The game rebuilds Sejong-daero between the two junctions of the square.
    # These envelope samples mirror the actual taper with a small safety allowance.
    y=np.arange(-162.,266.,2.)
    x=np.where(y<0,13.58+.0272*y,13.58+.0268*y)
    s=np.clip((-y-24.95)/(52.81-24.95),0,1)
    taper=3.2*s*s*(3-2*s)
    return g.Polygon(np.column_stack((np.r_[x-9.65-taper,(x+12.85+taper)[::-1]],np.r_[y,y[::-1]])))


class WalkSpace:
    def __init__(self,cache,buildings=True):
        self.cache=cache
        self.roads=r=Streets(cache)
        self.bands=ordinary_road_geometry(r)
        self.sajik=roadway(np.load(cache/'sajik.npy'))
        self.street=g.STRtree(np.r_[self.bands,self.sajik,palace()])
        self.pairs=g.STRtree(paired(cache))
        self.city,self.c=read_index(cache/'city.npz')
        self.osm,self.o=read_index(cache/'osm.npz')
        self.official,self.auth=read_index(cache/'A004_A.npz')
        self.stripe=polygons(self.official)
        self.safety,self.zone=read_index(cache/'A005_A.npz')
        self.islands=polygons(self.safety)
        self.zones=g.STRtree(self.islands)
        self.barriers=g.STRtree(self.osm[self.o['source']==WALL])
        self.negative=g.STRtree(np.r_[self.osm[self.o['source']==FORBIDDEN],self.city[self.c['source']==FORBIDDEN]])
        self.cross=g.STRtree(np.r_[self.osm[self.o['source']==OSM_CROSS],self.city[self.c['source']==CROSS]])
        # No inferred street route can run down the inner edge or use a ramp,
        # even where the opposite road was omitted from this extract.
        self.denied,self.explicit,self.tags=self.road_edges()
        self.public=[]
        self.island_sites=[]
        for key,ty,pts in json.loads((cache/'areas.json').read_bytes()):
            if len(pts)<4:
                continue
            if ty in (1,2):
                shape=g.Polygon(pts)
                if shape.is_valid and shape.area>2.:
                    self.public.append(shape)
                    if ty==2:
                        self.island_sites.append(shape)
        self.area=g.STRtree(self.public)
        if buildings:
            self.load_obstacles()

    def load_obstacles(self):
        cache=self.cache
        raw,_=read_index(cache/'blocks.npz')
        buildings=polygons(raw)
        bad=~g.is_valid(buildings)
        buildings[bad]=g.buffer(buildings[bad],0.)
        self.blocks=g.STRtree(buildings)
        mapped=np.load(cache/'sites.npz')['trees']
        trees=np.load(cache/'trees.npy')
        posts=np.vstack([mapped,trees])
        self.trunks=g.STRtree(g.points(posts))
        # Placement of static parked cars in the old game considered only the
        # offset routes. Use the actual parked vehicle rectangle for the new ones.
        car_sites=[]
        for f in sorted((db/'Kerb').glob('*.bin')):
            data=f.read_bytes()
            if len(data)==8:
                continue
            count=struct.unpack_from('<i',data,4)[0]
            if count==0:
                continue
            stride=(len(data)-8)//count
            assert 8+stride*count==len(data) and 16<=stride<=64
            v=np.ndarray((count,4),dtype='<f4',buffer=data,offset=8,strides=(stride,4))
            p=v[:,:2]
            u=unit(v[:,2:])
            assert np.all(size(u)>.99)
            a=u*2.58;b=right(u)*1.08
            car_sites.extend(g.polygons(np.stack([p-a-b,p+a-b,p+a+b,p-a+b,p-a-b],axis=1)))
        self.cars=g.STRtree(car_sites)

    def road_edges(self):
        r=self.roads
        a,b=r.a,r.b
        inset=np.where(r.width>=7.,1.28,.86)
        bans=[]
        ways=[];tags=[]
        for side,tag in [(-1,r.left),(1,r.right)]:
            blocked=(tag<0)|(r.blocked>0)
            # Clip to the outside edge of the correct side, not the entire
            # parallel block. Separate ways keep priority over a road tag.
            pick=np.flatnonzero(blocked[r.ids])
            lateral=side*right(r.axis[pick])
            start=lateral*(r.half[r.ids[pick],None]-.08)
            end=start+lateral*3.2
            bans.extend(g.polygons(np.stack([a[pick]+start,b[pick]+start,b[pick]+end,a[pick]+end,a[pick]+start],1)))
            pick=np.flatnonzero((tag==1)&(r.blocked==0))
            for k in pick:
                offset=side*(r.half[k]+inset[k])
                geom=g.offset_curve(r.lines[k],offset,quad_segs=3,join_style='round')
                for line in g.get_parts(geom):
                    if line.length>=8.05:
                        ways.append(line)
                        tags.append(r.way[k])
        return g.STRtree(bans),np.array(ways),np.array(tags)

    def physical(self):
        return [(self.street,.59,'road'),(self.zones,.46,'safety'),(self.blocks,.54,'building'),
                (self.trunks,.64,'tree'),(self.barriers,.5,'barrier'),(self.cars,.44,'parked'),
                (self.negative,.94,'access')]

    def candidates(self):
        # Dedicated sidewalk geometry has priority. Shared access is considered
        # only on the portion physically outside all motor lanes.
        p=[];s=[];refid=[]
        for typ,lines,fields in [(SIDEWALK,self.osm,self.o),(CITY,self.city,self.c),(OSM_PATH,self.osm,self.o),
                                  (TAG,self.explicit,dict(ids=self.tags,source=np.full(len(self.tags),TAG))),
                                  (SHARED,self.city,self.c)]:
            mask=(fields['source']==typ)&(g.length(lines)>8.05)
            p.extend(lines[mask])
            s.extend([typ]*int(mask.sum()))
            refid.extend(fields['ids'][mask])
        return np.array(p),np.array(s),np.array(refid)


def direct(cache):
    started=time.monotonic()
    space=WalkSpace(cache)
    paths,src,ids=space.candidates()
    # Do not make an inner-side path out of an adjacent carriageway, a stale
    # shared link or a tagged sidewalk on a different service road. Reserve a
    # real mapped sidewalk or dedicated pedestrian path in its own right.
    keys=np.arange(len(paths))
    print('Inputs',len(paths),'start',time.monotonic()-started,flush=True)
    for tree,clearance,name in space.physical()+[(space.denied,.04,'no sidewalk'),(space.pairs,.26,'median')]:
        all_p=[];all_i=[]
        if name in ('no sidewalk','median'):
            direct_way=np.isin(src[keys],[SIDEWALK,OSM_PATH,CITY])
            if name=='median':
                # At-grade direct ways must have their own connection out of
                # the strip. Drop single isolated fragments after clipping.
                direct_way &= np.isin(src[keys],[SIDEWALK,OSM_PATH])
            all_p.append(paths[direct_way])
            all_i.append(keys[direct_way])
            paths=paths[~direct_way];keys=keys[~direct_way]
        for start in range(0,len(paths),12000):
            subset=paths[start:start+12000]
            ix=keys[start:start+12000]
            if name=='road':
                # Drop street-centre links contained completely in a road before buffering.
                cuts=tree.query(subset,predicate='within')[0]
                on=np.ones(len(subset),bool)
                on[cuts]=False
                subset,ix=subset[on],ix[on]
            p,q=clip(subset,ix,tree,clearance)
            all_p.append(p);all_i.append(q)
        paths=np.concatenate(all_p);keys=np.concatenate(all_i)
        print(name,len(paths),round(g.length(paths).sum()/1000,1),'km',round(time.monotonic()-started,1),flush=True)
    # Close the loop around median islands. A mapped path that just approaches
    # a divider is cut back. A footway running through must reach another
    # mapped footway, crossing, stop or pedestrian area at *both* ends.
    near=np.unique(space.pairs.query(paths,predicate='intersects')[0])
    if len(near):
        conn=g.STRtree(np.r_[space.osm[np.isin(space.o['source'],[SIDEWALK,OSM_PATH,PLATFORM,OSM_CROSS])],
                              space.city[np.isin(space.c['source'],[CROSS,CITY])],space.public,space.stripe])
        linked=np.ones(len(near),bool)
        for k in [0,-1]:
            tips=g.get_point(paths[near],k)
            matches=np.bincount(conn.query(tips,predicate='dwithin',distance=1.35)[0],minlength=len(near))
            linked &= matches>=2
        # Also require a separately tagged sidewalk, or a distinct footpath
        # with two outside connections. Never authorize a span from one pin.
        approved=near[linked]
        cut=np.zeros(len(paths),bool);cut[near[~linked]]=True
        a,b=clip(paths[cut],keys[cut],space.pairs,.32)
        paths=np.r_[paths[~cut],a];keys=np.r_[keys[~cut],b]
        print('Connected median footways',len(approved),flush=True)
    selected=g.is_simple(paths)&(g.length(paths)>8.05)
    paths=paths[selected];keys=keys[selected]
    write_index(cache/'direct.npz',paths,ids=ids[keys],source=src[keys])
    print('direct',len(paths),round(g.length(paths).sum()/1000,1),flush=True)


if __name__=='__main__':
    import sys
    direct(Path(sys.argv[1]))
