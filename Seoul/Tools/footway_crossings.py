"""Match municipal zebra footprints to road arms and verify both waiting banks.
Preserve original crossing indices used by the signal, mission and transit tables.
"""
from pathlib import Path
import csv
import json
import math
import struct
import sys

import numpy as np
import shapely as g

from field_base import db, ref, district, sha
from footway_roads import size, unit, dot, right, legs
from footway_source import TILES, OUTPUT, read_index
from footway_space import WalkSpace
from footway_section import CROSSING
from footway_register import identify
from footway_check import by_district


def work_orders():
    data=(db/'shift.bin').read_bytes()
    magic,n=struct.unpack_from('<ii',data)
    assert magic==0x53514631
    sites=[]
    pos=8
    for _ in range(n):
        for k in range(2):
            labels=struct.unpack_from('<i',data,pos+24)[0]
            pos+=28+4*labels
        m,k=struct.unpack_from('<ii',data,pos)
        pos+=8+8*m
        for j in range(k):
            sites.append(struct.unpack_from('<ff',data,pos+4))
            pos+=12
    assert pos==len(data)
    return np.array(sites)


def available(space,walks,approaches,check_support=True):
    """Return per-leg reason flags. A path along a median needs its own island
    geometry and cannot be inferred from an isolated bus-stop point."""
    bad=np.zeros(len(approaches),np.uint16)
    for bit,(tree,d) in enumerate([(space.street,.32),(space.pairs,.26),(space.zones,.34),(space.blocks,.4),
                                   (space.trunks,.43),(space.barriers,.4),(space.cars,.4),
                                   (space.denied,.05),(space.negative,.61)]):
        bad[tree.query(approaches,predicate='dwithin',distance=d)[0]] |= 1<<bit
    if check_support:
        # Check the curb, the short approach and its far end. The nearest
        # walk must be on this bank, not an unrelated crossing in the road.
        for s in (0.,.5,1.):
            p=g.line_interpolate_point(approaches,s,normalized=True)
            known=np.zeros(len(p),bool)
            known[walks.query(p,predicate='dwithin',distance=3.05)[0]]=True
            known[space.area.query(p,predicate='dwithin',distance=.35)[0]]=True
            bad[~known]|=512
    return bad


def banks(space,cache):
    original=np.fromfile(db/'crossings.bin','<f4',offset=8).reshape(-1,9).astype(float)
    count=len(original)
    walks,_=read_index(cache/'direct.npz')
    tree=g.STRtree(walks)
    points=original[:,:2];u=original[:,2:4];v=right(u)
    taxi=work_orders()
    mission=np.zeros(count,bool)
    mission[g.STRtree(g.points(points)).nearest(g.points(taxi))]=True
    assert np.max(g.distance(g.points(taxi),g.points(points)[g.STRtree(g.points(points)).nearest(g.points(taxi))]))<.12
    valid=np.zeros((count,2),bool)
    final=np.zeros((count,2))
    original_flags=np.zeros((count,2),'i4')
    # Keep the curb contact, use the full approach where justified and shorten
    # or reverse only to a clear, supported interval on the same bank.
    for k,sign in enumerate((-1,1)):
        ends=points+sign*v*original[:,5:6]
        for scale in (100.,9.,5.2,3.,-5.2,-3.):
            exit_distance=original[:,6+k] if scale>10 else np.sign(original[:,6+k])*np.sign(scale)*np.minimum(abs(original[:,6+k]),abs(scale))
            # The arriving traveller and departing traveller use opposite
            # sides of this landing. Check the full union, including turns.
            a=ends+u*np.minimum(-.72,exit_distance)[:,None]
            b=ends+u*np.maximum(.72,exit_distance)[:,None]
            steps=g.linestrings(np.stack([a,b],1))
            bad=available(space,tree,steps)
            if scale>10:
                original_flags[:,k]=bad
            take=~valid[:,k]&(bad==0)
            final[take,k]=exit_distance[take]
            valid[take,k]=True
    # Walk only inside the zebra. No foliage, fence or parked car may cut
    # through the traversals, even if both individual landing points are free.
    conflict=np.zeros(count,bool)
    for offset in (-.72,.72):
        p=points+u*offset
        span=g.linestrings(np.stack([p-v*original[:,5:6],p+v*original[:,5:6]],1))
        for obstacles in [space.trunks,space.blocks,space.barriers,space.cars,space.negative,space.zones]:
            conflict[obstacles.query(span,predicate='dwithin',distance=.42)[0]]=True
    supported=valid.all(axis=1)&~conflict
    for k,sign in enumerate((-1,1)):
        # The zebra itself documents a crossing. It cannot justify a parallel
        # sidewalk. When the approach beyond the landing is unverified, keep
        # the turn and wait inside the width of the 3.12 m painted corridor.
        ends=points+sign*v*original[:,5:6]
        pos=ends-u*.72*sign
        short=1.04*sign
        q=ends+u*short
        steps=g.linestrings(np.stack([pos,q],1))
        good=(available(space,tree,steps,False)==0)
        take=(~valid[:,k])&good
        final[take,k]=short
        valid[take,k]=True
    ok=valid.all(axis=1)&~conflict
    print('Both long banks supported',int(supported.sum()),flush=True)
    flags=original_flags[:,0]|original_flags[:,1]
    print('Waiting banks',count,'verified',ok.sum(),'old transfer flags',[(i,int(((flags&(1<<i))>0).sum())) for i in range(10)],
          'through obstacles',int(conflict.sum()),'mission',int(mission.sum()),'checked',int((mission&ok).sum()),flush=True)
    print('Mission exceptions',[(int(i),int(flags[i]),bool(conflict[i])) for i in np.flatnonzero(~ok&mission)][:24],flush=True)
    np.savez(cache/'banks.npz',old=original,now=final,valid=ok,extended=supported,flags=flags,blocked=conflict,mission=mission)
    return original,ok,final,mission


def rects(shapes):
    with np.errstate(invalid="ignore",divide="ignore"):
        rect=g.oriented_envelope(shapes)
    pts=g.get_coordinates(rect).reshape(-1,5,2)
    u=pts[:,1]-pts[:,0];v=pts[:,2]-pts[:,1]
    side=size(u)<size(v)
    lengths=np.where(side,size(v),size(u))
    widths=np.where(side,size(u),size(v))
    axis=unit(np.where(side[:,None],v,u))
    centres=pts[:,:4].mean(1)
    frac=g.area(shapes)/g.area(rect)
    return centres,axis,lengths,widths,frac


def stripes(space,cache,old,valid):
    points=json.loads((cache/'pins.json').read_bytes())
    registered=identify(cache,points)
    by_number={registered[t,j][0]:i for i,(t,j,*_) in enumerate(points)}
    assert len(registered)==len(by_number)
    old_index=g.STRtree(g.points(old[:,:2]))
    centres,axes,lengths,widths,frac=rects(space.stripe)
    # Work only with current register IDs on both sides of the same street.
    # Eliminate ambiguous oblique, compound or differently oriented shapes.
    target=(frac>.83)&(widths>2.4)&(widths<11.5)&(lengths>=8)&(lengths<=65)
    r=space.roads
    index=r.segment_tree()
    ids=space.auth['ids']
    files={};corrected=[];claims=set()
    paths=np.stack([centres-axes*lengths[:,None]*.5,centres+axes*lengths[:,None]*.5],1)
    links=g.linestrings(paths)
    # No category or count is inferred from an OSM intersection alone.
    matched=0
    for i in np.flatnonzero(target):
        p=centres[i];u=axes[i];l=lengths[i];w=widths[i]
        if abs(p[0])<55 and -270<p[1]<420:
            continue
        hits=index.query(links[i],predicate='intersects')
        if not len(hits):continue
        across=hits[np.abs(r.axis[hits]@u)<.32]
        if not len(across):continue
        # Determine the actual two outside edges along the crossing axis.
        d=right(r.axis[across])
        scale=abs(d@u)
        s=dot(r.a[across]-p,d)/(d@u)
        extent=r.half[r.ids[across]]/scale
        lo,hi=(s-extent).min(),(s+extent).max()
        wide=(hi-lo)>10.5
        pair=len(np.unique(r.ids[across]))>=2 and np.any((r.axis[across]@r.axis[across].T)<-.83)
        if not pair and not wide:continue
        special=ids[i]==CROSSING
        if not special:
            if max(abs(lo+.5*l),abs(hi-.5*l))>max(2.9,.135*l):continue
            if not .77<l/(hi-lo)<1.32:continue
        # No nearest-neighbour assignment across junction arms. The ID,
        # date-matched position and signal flag all have to agree.
        key=by_number.get(ids[i])
        if key is None or key in claims:continue
        t,f,x,y,signal=points[key]
        _,anchor,origin=registered[t,f]
        if origin=='conflict' or (signal==2)!=bool(space.auth['signal'][i]):continue
        if size(p-anchor)>3.3:continue
        # Preserve legacy phase alignment where a pair already uses this paint.
        near=old_index.query(links[i],predicate='dwithin',distance=w*.5+2.7)
        if any(valid[j] and (abs(old[j,2:4]@u)>.31 or abs((old[j,:2]-p)@right(u))>w*.5-1.0)
               for j in near):continue
        # Split legs stopping at islands keep their own crossing. The observed
        # footprint must already span the entire gap before extending stripes.
        if pair and not special:
            if len(space.zones.query(links[i],predicate='intersects')):continue
            if len(space.barriers.query(links[i],predicate='dwithin',distance=.45)):continue
        t,f,*_=points[key]
        claims.add(key)
        entry=[t,f,str(ids[i]),*p.tolist(),*u.tolist(),float(l),float(w),int(pair),len(across)]
        corrected.append(entry)
        files.setdefault(t,[]).append(entry)
        if pair:matched+=1
    print('Paint',len(corrected),'across divided roads',matched,flush=True)
    print('Measured crossing', [item for item in corrected if item[2]==CROSSING],flush=True)
    assert sum(r[2]==CROSSING for r in corrected)==1
    (cache/'zebras.json').write_text(json.dumps(corrected,separators=(',',':')))
    return files




def pack(space,cache,old,valid,exits,marked,secondary):
    data=np.load(cache/'banks.npz')
    existing=g.STRtree(g.points(old[:,:2]))
    extra=[];dual=0;short_only=0
    controlled=dict(zip(space.auth['ids'],space.auth['signal']))
    path_lines,_=read_index(cache/'current.npz')
    paths=g.STRtree(path_lines)
    first=[v for group in marked.values() for v in group]
    items=sorted(first+secondary,key=lambda v:-v[9])
    assert len({v[2] for v in items})==len(items)
    # Respect each continuous measured footprint. Never join two outlines
    # over an island. Lookup uses the outline and retains actual bank offsets.
    shapes=dict(zip(space.auth['ids'],space.stripe))
    for t,f,key,x,y,vx,vy,length,width,paired,count in items:
        if not (3.15<=width<11.8 and 4.85<=length<=50.):continue
        p=np.array([x,y]);v=np.array([vx,vy]);u=-right(v)
        half=length*.5
        trace=g.LineString([p-v*half,p+v*half])
        near=existing.query(trace,predicate='dwithin',distance=width*.5+3.2)
        if any(valid[near]) or any(data['mission'][near]):continue
        if any(len(tree.query(trace,predicate='dwithin',distance=1.04))
               for tree in (space.trunks,space.blocks,space.barriers,space.cars,space.negative)):
            continue
        if any(len(tree.query(trace,predicate='intersects')) for tree in (space.zones,)):continue
        signal=controlled[key]
        for extent in (.84,1.12,1.44,1.67,1.94,2.24):
            depth=half+extent
            end=p+np.array([-1.,1.])[:,None]*v*depth
            starts=end+np.array([.72,-.72])[:,None]*u
            tips=end+np.array([-1.04,1.04])[:,None]*u
            approach=g.linestrings(np.stack([starts,tips],1))
            flags=available(space,paths,approach)
            if np.any(flags&511):continue
            # The register certifies the landing but does not establish a
            # parallel sidewalk. A turn wholly inside the zebra's width is
            # possible at the measured end, even without a connected way.
            isolated=bool(np.any(flags&512))
            if isolated and not paired:
                if extent>1.44 or max(g.distance(g.points(end),shapes[key]))>1.54:continue
            # Inspect the continuation from the paint to the actual bank.
            # Check the two actual parallel traversals separately. A radial
            # buffer at each endpoint overstates how far into the block a
            # pedestrian on the left or right of the centre will go.
            walks=g.linestrings(np.stack((end+.72*u,end-.72*u)))
            if any(len(tree.query(walks,predicate='dwithin',distance=.42)[0])
                   for tree in (space.trunks,space.blocks,space.barriers,space.cars,space.zones,space.negative)):continue
            if paired:dual+=1
            if isolated:short_only+=1
            extra.append([key,*p,*u,half,depth,-1.04,1.04,2 if signal else 1,width])
            break
    print('Registered additions',len(extra),'spanning both carriageways',dual,flush=True)
    assert sum(v[0]==CROSSING for v in extra)==1
    raw=bytearray(struct.pack('<III',0x46424B31,len(old),len(extra)))
    for ok,(a,b) in zip(valid,exits):
        raw.extend(struct.pack('<iff',int(ok),a,b))
    for row in extra:
        raw.extend(struct.pack('<10f',*row[1:]))
    with (OUTPUT/'ExtraCrossings.csv').open('w',encoding='utf8') as f:
        wr=csv.writer(f,lineterminator='\n')
        wr.writerow(['id','mgmt','east','south','ux','uy','half','depth','a','b','signal','width'])
        wr.writerows([[len(old)+i,*row] for i,row in enumerate(extra)])
    target=TILES/'Banks.bin'
    target.write_bytes(raw)
    ordered=[v for a in marked.values() for v in a]
    counts=by_district(district(np.array([v[3:5] for v in ordered])))
    with (OUTPUT/'Paint.csv').open('w',encoding='utf8') as f:
        wr=csv.writer(f,lineterminator='\n')
        wr.writerow(['tile','index','mgmt','east','south','axis_x','axis_y','length','width','divided','road_segments'])
        for row in ordered:
            wr.writerow(row[:3]+[round(x,5) for x in row[3:9]]+row[9:])
    result=dict(banks=len(old),extended_approaches=int((data['extended']&valid).sum()),restricted_to_landing=int((~data['extended']&valid).sum()),
                inactive=int((~valid).sum()),paired_additions=dual,additions=len(extra),short_landing_additions=short_only,active=int(valid.sum())+len(extra),
                blocked_by_island=int(((data['flags']&2)>0).sum()),paint=len(ordered),by_district=counts.tolist(),
                divided=sum(v[9] for v in ordered),sha256=sha(target),registry=[v[0] for v in extra])
    (OUTPUT/'Banks.json').write_text(json.dumps(result,indent=2)+'\n')


if __name__=='__main__':
    cache=Path(sys.argv[1])
    space=WalkSpace(cache)
    old,ok,exits,mission=banks(space,cache)
    stripes(space,cache,old,ok)
