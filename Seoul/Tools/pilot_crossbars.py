"""Infer an upstream stop for a missing signal approach from a surveyed crossing.

The stripe registry and lane endpoints remain authoritative. This positional
estimate adds no turn permission and never installs a new traffic light.
"""
import argparse
import json
import struct
from collections import Counter,defaultdict
from pathlib import Path
import numpy as np
import shapely as g

from pilot_rules import METRO,OUTPUT,graph,digest
from pilot_bars import lateral
from pilot_records import load,rows,sha

CROSSINGS=OUTPUT.parent/'Footways'/'CrossingDecisions.csv'


def sections(nodes,edges,*,include_pins=False):
    samples=[]
    for k,row in enumerate(rows(CROSSINGS)):
        if (row['match']=='both' and row['signal']=='2' and
            (row['source'] in ('A004_A','registered','OSM','Seoul') or include_pins and row['source']=='district pin') and
            2.7<=float(row['width'])<=11.5 and 5.2<=float(row['length'])<=52.):
            samples.append((k,row))
    p=np.array([[float(row['east']),float(row['south'])] for _,row in samples])
    d=np.array([[float(row['dx']),float(row['dy'])] for _,row in samples])
    span=np.array([float(row['length']) for _,row in samples])
    z=np.array([float(row['width']) for _,row in samples])
    if np.any(np.abs(np.linalg.norm(d,axis=1)-1.)>.015):
        raise ValueError('Non-unit crossing axis')
    flags=edges['flags']
    start,end=edges['a'],edges['b']
    lights=nodes['signal']
    pts=nodes['p'].astype(float)
    change=pts[end]-pts[start]
    lengths=np.linalg.norm(change,axis=1)
    u=change/np.maximum(.01,lengths[:,None])
    v=u[:,::-1]*[-1.,1.]
    eligible=((flags&(2|32|64|128))==0)&(edges['width']>=5.2)&(lengths>=.7)
    ids=np.flatnonzero((lights[end]>=0)&(lights[start]!=lights[end])&eligible)
    upstream=defaultdict(list)
    for i in np.flatnonzero(eligible):
        upstream[int(end[i])].append(int(i))
    # Walk back from each junction on the actual connected centreline.
    # Do not jump a previous light, a split, a changed way or a sharp turn.
    intervals=[]
    for i in ids:
        k=int(i)
        before=0.
        for _ in range(16):
            intervals.append((int(i),k,before))
            before+=lengths[k]
            if before>=42. or lights[start[k]]>=0:break
            previous=[j for j in upstream[start[k]] if
                      u[j]@u[k]>.974 and u[j]@u[i]>.954 and
                      abs(float(edges['width'][i]-edges['width'][j]))<.85]
            if len(previous)!=1 or edges['way'][previous[0]]!=edges['way'][i]:break
            k=previous[0]
    # Casting a wide search net here permits a measured centre close to a
    # short chord joint. Resolve its ownership only after the intersection.
    which=np.array([i for _,i,_ in intervals])
    tree=g.STRtree(g.linestrings(np.stack((pts[start[which]],pts[end[which]]),axis=1)))
    record,link=tree.query(g.points(p),predicate='dwithin',distance=3.)
    probes=defaultdict(list)
    register=defaultdict(set)
    links=defaultdict(list)
    for i,k,x in intervals:links[i].append((k,x))
    for t,slot in zip(record,link,strict=True):
        i,k,before=intervals[slot]
        # The crossing has to cover both kerbs of this particular road.
        w=float(edges[k]['width'])
        a,b=d[t]@u[k],d[t]@v[k]
        delta=p[t]-pts[end[k]]
        centre=delta@v[k]
        if (abs(a)>.225 or abs(centre)>1.65 or
            abs(centre)+.5*w>abs(b)*.5*span[t]+1.05 or span[t]>w*1.23+1.45):
            continue
        # Project each lane separately. A common stop must leave the full
        # near side clear, including the skew at the outermost lane.
        half=(w*.5-1.4)
        positions=[-half if flags[k]&8 else min(1.45,half),half]
        along=lambda offset:float(-(delta@u[k]+a*(offset-centre)/b))
        dist=along(lateral(edges[k]))
        if not -.20<=dist<=lengths[k]+.20:continue
        s=before+dist
        if s<=5. or s>39.:continue
        near=before+max(along(side) for side in positions)+z[t]*.5/abs(b)
        stop=near+3.
        rowid,row=samples[t]
        key=row['register']
        register[key].add(i)
        probes[i].append(dict(edge=i,signal=int(lights[end[i]]),node=int(end[i]),osm_way=int(edges[i]['way']),
            crossing_edge=k,record=rowid,register=key,source=row['source'],skew=round(float(abs(a)),4),
            crossing_m=round(float(s),3),near_m=round(float(near),3),setback_m=round(float(stop),3),
            baseline_m=round(float(np.clip(float(edges['width'][i])*.51+3.,7.,13.)),3)))
    valid={}
    stats=Counter()
    for i,tests in sorted(probes.items()):
        if len({r['register'] for r in tests})!=1 or np.ptp([r['setback_m'] for r in tests])>.85:
            stats['multiple']+=1;continue
        r=max(tests,key=lambda q:(q['setback_m'],-q['record']))
        if len(register[r['register']])!=1:
            stats['several_approaches']+=1;continue
        stop=r['setback_m']
        if stop>42.:stats['distance']+=1;continue
        prior=next(((j,x)for j,x in links[i]if x<=stop<=x+lengths[j]),None)
        if prior is None:stats['outside_approach']+=1;continue
        j,before=prior
        location=pts[end[j]]-u[j]*(stop-before)+v[j]*lateral(edges[j])
        r.update(upstream_edge=int(j),east=round(float(location[0]),3),south=round(float(location[1]),3))
        valid[i]=r
    return valid,stats


def reviewed_arms(nodes,edges,excluded):
    """Use the near edge of a crossing on a continuous, mapped approach.

    Intersect lane rays with the full crosswalk rectangle. A line projected
    along the final 24 m of Arirang-ro 18-gil misses the bend just before it.
    Do not introduce new traffic lights or change any pedestrian phases.
    """
    from pilot_crossbar_records import REVIEWED, registration, reviewed_skew
    pts=nodes['p'].astype(float)
    book={r['register']:(i,r) for i,r in enumerate(rows(CROSSINGS))}
    output=[]
    for k,(code,signal,family,way,group,path) in REVIEWED.items():
        if k in excluded:
            continue
        rowid,r=book[code]
        anchor=np.array([float(r['east']),float(r['south'])])
        across=np.array([float(r['dx']),float(r['dy'])])
        span=float(r['length'])*.5
        main=edges[k]
        if k in (370549,370553):
            # The archived 6.4 m city-pin span was projected from the old
            # importer. Extend the pin across both verified pairs of lanes.
            if abs(span-3.2)>.01 or abs(float(main['width'])-13.8)>.01:
                raise ValueError('Unexpected Dongnam-ro section')
            span=float(main['width'])*.5
        target=int(main['b'])
        w=float(main['width'])
        if (nodes[target]['signal']!=group or r['match']!=registration(k) or r['source']!=family
                or r['signal']!=signal or abs(np.linalg.norm(across)-1.)>.005 or
                abs(w-span*2)>.4 or not 2.7<=float(r['width'])<=7.):
            raise ValueError(f'Changed crosswalk or traffic light on {code}')
        axis=g.LineString([anchor-span*across,anchor+span*across])
        band=axis.buffer(float(r['width'])*.5,cap_style='flat')
        # Direction is away from the junction. Positive lateral offsets
        # are on the incoming side. Measure both edges of its lane group.
        offsets=(lateral(main),min(1.45,w*.5-1.4),w*.5-1.4)
        links=[]
        stations=[[] for _ in offsets]
        pos=0.
        for j in path:
            segment=edges[j]
            if (segment['b']!=target or segment['way']!=way or segment['flags']&226
                or nodes['signal'][segment['a']]>=0 or abs(float(segment['width'])-w)>.01):
                raise ValueError(f'Changed upstream branch at {code}')
            a=pts[target]
            target=int(segment['a'])
            b=pts[target]
            length=float(np.linalg.norm(b-a))
            u=(b-a)/length
            side=np.array([u[1],-u[0]])
            skew=abs(float(across@u))
            if links and u@links[-1][3]<.80:
                raise ValueError(f'Unrelated turn at {code}')
            links.append((j,pos,a,u,side))
            for off,res in zip(offsets,stations):
                lane=g.LineString([a+side*off,b+side*off])
                centre=lane.intersection(axis)
                if centre.is_empty:
                    continue
                cover=lane.intersection(band)
                if (centre.geom_type!='Point' or cover.geom_type!='LineString' or
                        skew>reviewed_skew(k) or cover.length<float(r['width'])*.48):
                    raise ValueError(f'Unconfirmed crossing on {code}')
                near=pos+lane.project(g.Point(cover.coords[-1]))
                if near>=pos+length-.05:
                    raise ValueError(f'Crossing ends past source segment on {code}')
                res.append((j,pos+lane.project(centre),near,skew))
            pos+=length
        if any(len(q)!=1 for q in stations):
            raise ValueError(f'Missing lane or ambiguous crossing at {code}')
        crossing,station,_,skew=stations[0][0]
        near=max(q[0][2] for q in stations)
        setback=near+3.
        j,s,a,u,side=links[-1]
        if not 0.<setback-s<pos-s:
            raise ValueError(f'Hold outside approach at {code}')
        p=a+u*(setback-s)+side*offsets[0]
        output.append(dict(edge=k,signal=group,node=int(main['b']),osm_way=way,crossing_edge=crossing,
             record=rowid,register=code,source=family,skew=round(skew,4),crossing_m=round(station,3),
             near_m=round(near,3),setback_m=round(setback,3),baseline_m=round(float(np.clip(w*.51+3.,7.,13.)),3),
             upstream_edge=j,east=round(float(p[0]),3),south=round(float(p[1]),3),pedestrian_signal=signal,
             method='reviewed arm',approach=list(path)))
    return output


def compare(cache):
    n,e=graph(cache)
    found,stats=sections(n,e)
    painted={int(r['edge']):float(r['setback_m']) for r in rows(OUTPUT/'StopLines.csv')}
    lanes={}
    for item in load(OUTPUT/'LaneEnds.json')['additional']:
        table=painted if 'paint_match' in item else lanes
        table[item['edge']]=item['setback_m']
    # Compare the model with existing painted bars wherever both are
    # present. The three-metre clearance was calibrated on this comparison.
    overlap=[]
    selected=[]
    for i,r in found.items():
        if i in painted:
            overlap.append(dict(edge=i,record=r['record'],source=r['source'],estimated=r['setback_m'],
                                width=r['baseline_m'],painted=painted[i]))
        elif i not in lanes and r['setback_m']>=r['baseline_m']+2.5:
            selected.append(r)
    selected.extend(reviewed_arms(n,e,set(painted)|set(lanes)|set(found)))
    selected.sort(key=lambda r:r['edge'])
    if not overlap or not selected:raise ValueError('Insufficient crossing evidence')
    by_source={}
    for family in ['all','A004_A','registered','OSM','Seoul']:
        delta=np.array([[q['painted']-q['estimated'],q['painted']-q['width']] for q in overlap
                        if family=='all' or q['source']==family])
        if not len(delta):continue
        by_source[family]=dict(n=len(delta),median_error=np.median(abs(delta),axis=0).round(3).tolist(),
             p95_error=np.percentile(abs(delta),95,axis=0).round(3).tolist(),
             over_6_m=(abs(delta)>6.).sum(axis=0).tolist())
    base=METRO/'PilotBars.bin'
    return dict(holds=selected,count=len(selected),overlap=overlap,calibration=by_source,
          base=sha(base),base_count=struct.unpack_from('<I',base.read_bytes(),8)[0],
          inventory=sha(CROSSINGS),graph=digest(cache/'graph.bin'),edges=len(e),rejected=stats,
          method='Signalized crossings or individually checked crossings at an existing vehicle light. Require one unambiguous '
                 'road arm and no existing stop bar or T-Data estimate. The inferred hold is three metres '
                 'upstream of the near edge across the inbound lanes. It is not a surveyed stop stripe. '
                 'Absolute errors in metres compare crossing and width estimates with existing paint '
                 'during calibration. A match does not establish signal timing or legal access.')


def build(cache):
    from pilot_crossbar_records import verify,encode
    from pilot_publish import staged
    doc=compare(cache)
    with staged(OUTPUT,METRO,['CrosswalkHolds.json'],['PilotCrossbars.bin'],[]) as (data,metro):
        binary=metro/'PilotCrossbars.bin'
        binary.write_bytes(encode(doc))
        doc['binary']=sha(binary)
        (data/'CrosswalkHolds.json').write_text(json.dumps(doc,ensure_ascii=False,separators=(',',':'))+'\n')
        rows=verify(data,metro=metro,context=OUTPUT)
        print('Crossing estimates',len(rows),'Calibration',doc['calibration']['all'])


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache',type=Path)
    build(parser.parse_args().cache)

