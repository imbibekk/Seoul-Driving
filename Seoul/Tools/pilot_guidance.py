"""Propose lane guidance only where both surveyed cuts fit a connected street.

Requires the four official files and the pre-guidance position and junction
surveys. No coordinates, cost weights or rules depend on the origin id.
Candidates require observed, aligned motion and an explicit inward-to-outward
connection. Route topology, crosswalks, stop bars and street geometry stay fixed.
"""
from __future__ import annotations
import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import numpy as np
from pilot_movements import Junctions, perpendicular, unit
from pilot_records import rows, load, sha
from pilot_controls import validate_summary, check_parts, decode_part
from pilot_client import DATA
from pilot_rules import graph


def anchor(m, nodes, arcs, gate, lane, key):
    _,_,centre,axis,arms=m.bundles[gate]
    source=centre+perpendicular(axis)*next(d for d,k in arms if k==lane)
    road=arcs[key]
    a,b=nodes['p'][road['a']],nodes['p'][road['b']]
    heading=unit(b-a)
    along=(source-a)@heading
    cross=(source-a)@perpendicular(heading)
    half=road['width']*.5
    if (int(road['flags'])&(2|32|64|128) or
            axis@heading<.972 or not -1.5<=along<=np.linalg.norm(b-a)+1.5):
        return
    low=1.24-half if road['flags']&8 else 1.24
    high=half-1.24
    if high<=low:
        return
    q=np.clip(cross,low,high)
    if abs(q-cross)>.88:
        return
    aim=source+(q-cross)*perpendicular(heading)
    return dict(source=list(np.round(source,4)),aim=list(np.round(aim,4)),
                lateral_m=round(float(q),4),fit_m=round(abs(float(q-cross)),4),
                road_alignment=round(float(axis@heading),5))


def occupied(road,mask,target):
    """Use the same six lateral variants as Network::lateral and PilotSpace."""
    if not mask:
        return False
    one=int(road['flags'])&8
    width=float(road['width'])
    count=int(road['lanes'])
    n=min(count,max(1,int(width/2.77))) if one else max(1,min(count//2,int(width/5.75)))
    default=width*((n//2+.5)/n-.5) if one else (n//2+.5)*width/(2*n)
    if abs(target-default)<.35:
        return False
    for variant in range(1,7):
        if not (mask&(1<<(variant-1))):
            continue
        j=max(0,min(n-1,(n-1)//2+variant%3-1)) if one else variant%n
        offset=width*((j+.5)/n-.5) if one else (j+.5)*width/(2*n)
        if (offset-default)*(target-default)>0 and abs(target-default)>=.46*abs(offset-default):
            return True
    return False


def targets(m,n,e,record,first,last,hazards):
    k,j=record['in_edge'],record['out_edge']
    if k==j or record['direction'] not in ('straight','left','right'):
        return
    for link in record['connections']:
        if record['direction']!=link['movement']:
            continue
        a=anchor(m,n,e,record['approach_group'],link['lane'],k)
        b=anchor(m,n,e,record['exit_group'],link['exit_lane'],j)
        if not a or not b:
            continue
        if occupied(e[k],hazards[k],a['lateral_m']) or occupied(e[j],hazards[j],b['lateral_m']):
            continue
        da=float(np.linalg.norm(a['aim']-first))
        db=float(np.linalg.norm(b['aim']-last))
        if max(da,db)>3.8 or max(da,db)<.86:
            continue
        if record['match']=='incoming' and link['lane']!=record['nearest_in']:
            continue
        cost=da**2+db**2+3.*(a['fit_m']+b['fit_m'])
        yield cost,dict(site=record['site'],name=record['name'],edges=[k,j],
                        ways=[int(e[k]['way']),int(e[j]['way'])],connection=link,
                        baseline=record['match'],nearest=[record['nearest_in'],record['nearest_out']],
                        entry=a,exit=b)


def collect(src, cache, folder, output, omit=(), starts=None):
    m=Junctions(src)
    n,e=graph(cache)
    hazard_file=DATA.parents[1]/'Content/Metro/PilotTraffic.bin'
    hazards=hazard_file.read_bytes()
    if len(hazards)!=len(e) or any(v>=64 for v in hazards):
        raise ValueError('Stale lane clearance overlay')
    meta=validate_summary(DATA,folder)
    if meta['sources']!=m.sources:
        raise ValueError('Lane source edition differs from observations')
    base=starts or DATA/'Starts.csv'
    if sha(base)!=meta['starts']:
        raise ValueError('Select the exact departure list used by the pre-guidance drive survey')
    parts,entries=check_parts(folder,meta,list(rows(base)))
    stats=Counter()
    points=defaultdict(list)
    with (folder/'Movements.z').open('rb') as f:
        for part in parts:
            for key,x,y,u,v,t,q,a,b,c,d,clear in decode_part(f,part):
                if entries[key]['match'] not in ('movement','incoming'):
                    continue
                stats[key]+=1
                if clear and min(c,d)>=9800:
                    points[key].append([x,y,u,v])
    by_movement=defaultdict(list)
    screened=Counter()
    for key,weight in stats.items():
        r=entries[key]
        k,j=r['in_edge'],r['out_edge']
        if len(points[key])<max(1,weight*.7):
            screened['uncertain_lane']+=1
            continue
        if (k,j) in omit:
            screened['excluded_after_drive']+=1
            continue
        xy=np.median(np.array(points[key],dtype='f8'),axis=0)/100.
        options=list(targets(m,n,e,r,xy[:2],xy[2:],hazards))
        if not options:
            screened['fit_or_direction']+=1
            continue
        _,best=min(options,key=lambda v:v[0])
        by_movement[k,j].append(best)
    eligible=[]
    for group in by_movement.values():
        first=group[0]
        if any(r['connection']!=first['connection'] or r['site']!=first['site'] for r in group):
            screened['ambiguous_turn']+=1
            continue
        eligible.append(first)
    eligible.sort(key=lambda r:tuple(r['edges']))
    record=dict(source='Seoul T-Data, intersection lane and connection geometries',sources=m.sources,
                hazards_sha256=sha(hazard_file),graph_sha256=sha(cache/'graph.bin'),baseline_sha256=sha(folder/'Movements.json'),
                eligible=len(eligible),screened=screened,
                method='Direct lane connections with close, directionally aligned observations. Lane centre fitted to carriageway within 0.88 m. Applied only if the path has sufficient usable space.',
                movements=eligible)
    output.write_text(json.dumps(record,ensure_ascii=False,indent=1)+'\n')
    print(len(eligible),'movement candidates',screened,flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('official',type=Path)
    p.add_argument('cache',type=Path)
    p.add_argument('baseline',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--omit',type=Path,help='JSON list of rejected approach and exit road id pairs')
    p.add_argument('--starts',type=Path,help='Departure list used by the pre-guidance survey')
    a=p.parse_args()
    collect(a.official,a.cache,a.baseline,a.output,
            {tuple(v) for v in load(a.omit)} if a.omit else set(),a.starts)
