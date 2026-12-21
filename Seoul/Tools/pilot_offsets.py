"""Describe departures far from catalog pins. Read-only, after pilot_plan topology.

The diagnostic describes the closest mapped road segment and whether that
segment is usable, separately from what the driver actually did. A distance
to a centreline is not a walking itinerary or evidence of public access.
"""
import argparse
from collections import Counter
import csv
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from pilot_rules import (OUTPUT, METRO, graph, digest, EXCLUDED, REVERSE, HAZARD,
                         UNCERTAIN, NO_START)


def read(path):
    with path.open(encoding='utf-8-sig',newline='') as stream:
        return list(csv.DictReader(stream))


def report(cache, output):
    output.mkdir(parents=True,exist_ok=True)
    origins, starts=read(OUTPUT/'Origins.csv'), read(OUTPUT/'Starts.csv')
    if not (len(origins)==len(starts) and all(a['id']==b['id'] for a,b in zip(origins,starts))):
        raise ValueError('Start / catalog order mismatch')
    nodes,edges=graph(cache)
    status=np.fromfile(cache/'Status.bin',dtype='<i4')
    raw=(METRO/'PilotRules.bin').read_bytes()
    flags=np.frombuffer(raw,dtype=np.uint8,count=len(edges),offset=20)
    if len(status)!=len(edges) or struct.unpack_from('<I',raw,4)[0]!=len(edges):
        raise ValueError('Run topology against the same graph first')
    tags=json.loads((cache/'matched.json').read_bytes())
    rejected={(j,int(k)) for j,k in map(str.split,(OUTPUT/'RejectedStarts.txt').read_text().splitlines())}
    coords=nodes['p']
    axes=g.linestrings(np.stack((coords[edges['a']],coords[edges['b']]),axis=1))
    tree=g.STRtree(axes)
    counts=Counter()
    distances=np.array([float(item['gap']) for item in starts])
    subsets={}
    for group in sorted({q['type'] for q in origins}|{'all'}):
        indices=np.array([group=='all' or q['type']==group for q in origins])
        gaps=distances[indices]
        subsets[group]=dict(count=len(gaps),median_m=round(float(np.median(gaps)),2),
                            p95_m=round(float(np.percentile(gaps,95)),2),max_m=float(max(gaps)),
                            above_50m=int(sum(gaps>50.)),above_150m=int(sum(gaps>150.)))
    with (output/'Offsets.csv').open('w',encoding='utf-8-sig',newline='') as stream:
        writer=csv.writer(stream)
        writer.writerow('index id type name district gap_m outside chosen_edge closest_edge closest_way road class closest_axis_m closest_status'.split())
        for j,(pin,chosen) in enumerate(zip(origins,starts)):
            if int(chosen['index'])!=j or status[int(chosen['edge'])]<-1:
                raise ValueError('Unreachable start')
            q=g.Point(float(pin['x']),float(pin['y']))
            diff=q.distance(g.Point(float(chosen['x']),float(chosen['y'])))
            if abs(diff-distances[j])>.004:
                raise ValueError('Start does not match reported offset')
            if distances[j]<=150. and not int(pin['outside']):
                continue
            def classify(k):
                f=int(flags[k])
                if int(edges[k]['flags'])&128:
                    return 'bus-only'
                if f&EXCLUDED:
                    return 'access or barrier'
                if f&REVERSE:
                    return 'reverse direction'
                if f&UNCERTAIN:
                    return 'unverified map geometry or access'
                if f&NO_START or int(edges[k]['flags'])&(32|2):
                    return 'ramp, expressway, bridge or covered road'
                if f&HAZARD:
                    return 'insufficient vehicle clearance'
                if status[k]<-1:
                    return 'no usable route to the gate'
                if (pin['id'],k) in rejected:
                    return 'failed departure check'
                return 'connected road'
            nearest=tree.query_nearest(q,all_matches=True)
            k=min(map(int,nearest),key=lambda i:(classify(i)!='connected road',bool(flags[i]&REVERSE),i))
            tag=tags.get(str(edges[k]['way']),{})
            reason=classify(k)
            if int(pin['outside']):
                reason='outside playable city'
            counts[reason]+=1
            writer.writerow([j,pin['id'],pin['type'],pin['name'],pin['district'],chosen['gap'],pin['outside'],
                             chosen['edge'],k,edges[k]['way'],tag.get('name',''),tag.get('highway',''),round(axes[k].distance(q),2),reason])
    stats=dict(groups=subsets,reviewed=dict(counts),threshold_m=150,
               note='Beyond 150 m or outside the city. Distances are Euclidean, not walking lengths. A pin can be in a park, complex, lake or underground. Reason describes the nearest compiled road, not all roads in the area.',
               catalog_sha256=digest(OUTPUT/'Origins.csv'),starts_sha256=digest(OUTPUT/'Starts.csv'),
               graph_sha256=digest(cache/'graph.bin'),csv_sha256=digest(output/'Offsets.csv'))
    (output/'Offsets.json').write_text(json.dumps(stats,ensure_ascii=False,indent=1)+'\n')
    print(subsets['all'],subsets['rail'],counts)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('--out',type=Path,default=OUTPUT)
    args=p.parse_args()
    report(args.cache,args.out)
