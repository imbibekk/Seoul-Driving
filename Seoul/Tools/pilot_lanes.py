"""Compare mapped and modeled lane counts, keeping opposing traffic distinct.

A model edge is a directed movement. OSM's lanes is the total on the
carriageway, whereas MOCT_LINK is per direction. A non-divided road needs
two matched links. A midpoint or a zoning boundary is not enough evidence
to edit a street. This report remains separate from routing permission.
"""
from collections import Counter, defaultdict
import argparse
import csv
import json
import math
from pathlib import Path
import re

import numpy as np
import shapely as g

from pilot_rules import OUTPUT, METRO, digest, graph
from pilot_results import rows, save


def align(cache,its):
    """Read five stations per directed shape. Keep explicit ambiguities."""
    nodes,edges=graph(cache)
    tags={int(i):v for i,v in json.loads((cache/'matched.json').read_bytes()).items()}
    records=[]
    geometry=[]
    for line in (its/'roads.jsonl').open():
        _,rec,wkb=json.loads(line)
        if rec[5]=='0' and rec[1] in range(1,9) and rec[4] in ('000','001','002','004'):
            records.append(rec)
            geometry.append(wkb)
    links=g.from_wkb(geometry)
    query=g.STRtree(links)
    origin=nodes['p'][edges['a']]
    delta=nodes['p'][edges['b']]-origin
    run=np.linalg.norm(delta,axis=1)
    axes=delta/np.maximum(.01,run)[:,None]
    labels=[tags.get(int(w),{}).get('name','') for w in edges['way']]
    wanted=np.flatnonzero(np.array(list(map(bool,labels))))
    table={}
    ambiguity=set()
    stations=np.array([.11,.30,.5,.70,.89])
    for first in range(0,len(wanted),12000):
        ids=wanted[first:first+12000]
        pts=origin[ids,None,:]+delta[ids,None,:]*stations[None,:,None]
        probes=g.points(pts.reshape(-1,2))
        slots,candidates=query.query(probes,predicate='dwithin',distance=12.)
        same=np.fromiter((labels[ids[i//5]]==records[j][2] for i,j in zip(slots,candidates)),dtype=bool)
        slots,candidates=slots[same],candidates[same]
        arcs=ids[slots//5]
        shape=links[candidates]
        points=probes[slots]
        length=g.length(shape)
        distance=g.line_locate_point(shape,points)
        axis=g.get_coordinates(g.line_interpolate_point(shape,np.minimum(length,distance+2.)))-g.get_coordinates(
            g.line_interpolate_point(shape,np.maximum(0.,distance-2.)))
        cosine=np.sum(axes[arcs]*axis,axis=1)/np.maximum(.01,np.linalg.norm(axis,axis=1))
        gap=g.distance(shape,points)
        one=(edges['flags'][arcs]&8)!=0
        # The OSM axis of an undivided road lies between the two opposing
        # ITS axes. On a one-way road the axes should be much closer.
        width=edges['width'][arcs]
        near=np.where(one,np.clip(width*.36,3.,5.6),np.clip(width*.50+1.,4.,11.5))
        valid=(cosine>.974)&(gap<=near)&((np.minimum(distance,length-distance)>.015)|(gap<1.1))
        best={}
        conflicts=defaultdict(list)
        for idx in np.flatnonzero(valid):
            k=int(slots[idx])
            rec=int(candidates[idx])
            order=float(gap[idx]+14*(1.-cosine[idx]))
            row=order,rec,float(gap[idx]),float(cosine[idx])
            if k not in best or order<best[k][0]:
                best[k]=row
            conflicts[k].append(row)
        for j,edge in enumerate(ids.tolist()):
            accepted=[]
            doubtful=False
            for key in range(j*5,j*5+5):
                if key not in best:
                    continue
                rank,ref,d,c=best[key]
                count=records[ref][1]
                if any(other<=rank+1.65 and records[r][1]!=count for other,r,*_ in conflicts[key]):
                    doubtful=True
                accepted.append((ref,d,c))
            if len(accepted)<4:
                continue
            if doubtful or len({records[r][1] for r,_,_ in accepted})!=1:
                ambiguity.add(edge)
                continue
            rr=list(dict.fromkeys(r for r,d,c in accepted))
            table[edge]=(records[rr[0]][1],len(accepted),max(v[1] for v in accepted),
                min(v[2] for v in accepted),[records[r][0] for r in rr],[records[r][4] for r in rr])
    return edges,run,tags,table,ambiguity


def collect(cache,its):
    edges,run,tags,proof,ambiguity=align(cache,its)
    reverse={(int(way),int(b),int(a)):int(i) for i in proof for a,b,way in
             [(edges[i]['a'],edges[i]['b'],edges[i]['way'])]}
    table={}
    for i,arc in enumerate(edges):
        way=int(arc['way'])
        tag=tags.get(way,{})
        lane=tag.get('lanes','')
        one=bool(arc['flags']&8)
        osm=int(lane) if re.fullmatch('[1-9]|1[0-2]',lane) else 0
        model=int(arc['lanes'])
        other=reverse.get((way,int(arc['a']),int(arc['b'])))
        refs=[proof[i]] if i in proof else []
        if not one and other is not None:
            refs.append(proof[other])
        total=0
        if len(refs)==(1 if one else 2):
            total=sum(r[0] for r in refs)
        overlap=i in ambiguity or (other in ambiguity and not one)
        flag='unmarked'
        if osm or total:
            flag='one_source' if not (osm and total) else 'agreed'
            if total and osm and total!=osm:
                flag='conflict'
            elif model!=(osm or total):
                flag='review' if total and osm else 'one_disagrees'
        if flag=='unmarked' and not refs and not overlap:
            continue
        table[i]=dict(osm= osm or '',national=total or '',outbound=proof[i][0] if i in proof else '',
                      checked=min([r[1] for r in refs],default=0),links=' '.join(code for r in refs for code in r[4]),
                      road_types=' '.join(sorted({code for r in refs for code in r[5]})),
                      gap=round(max(r[2] for r in refs),2) if refs else '',
                      cosine=round(min(r[3] for r in refs),4) if refs else '',ambiguous=int(overlap),status=flag)
    doc=dict(source_sha=digest(its/'roads.jsonl'),inputs={k:digest(cache/k) for k in ('graph.bin','matched.json')},
             by_edge=table)
    (cache/'lanes.json').write_text(json.dumps(doc,ensure_ascii=False,separators=(',',':')))
    print('Stored lane comparisons',len(table),Counter(v['status'] for v in table.values()))


def export(cache,folder=OUTPUT):
    """One row in Evidence order per used road segment, including unmarked streets."""
    doc=json.loads((cache/'lanes.json').read_bytes())
    for label,check in doc['inputs'].items():
        if digest(cache/label)!=check:
            raise ValueError('Lane matches use a different graph or OSM tags')
    restripe=json.loads((OUTPUT/'Restriping.json').read_bytes())
    comparison=json.loads((OUTPUT/'Comparison.json').read_bytes())
    graph_sha=doc['inputs']['graph.bin']
    if (digest(METRO/'PilotLanes.bin')!=restripe['after_sha'] or
        digest(OUTPUT/'Evidence.csv')!=comparison['sha256'] or
        json.loads((OUTPUT/'Rules.json').read_bytes())['graph_sha256']!=graph_sha):
        raise ValueError('Stale road sections')
    nodes,edges=graph(cache)
    changes={}
    for v in restripe['selected']:
        for k in v['edges']:
            link=edges[k]
            if (k in changes or int(link['way'])!=v['way'] or int(link['lanes'])!=v['target']
                    or abs(float(link['width'])-v['estimated_width_m'])>.002):
                raise ValueError(f'Model disagrees with lane correction at {k}')
            changes[k]=v
    if len(changes)!=restripe['links']:
        raise ValueError('Incomplete lane section proof')
    data=[]
    total=Counter()
    km=Counter()
    ways=defaultdict(set)
    section_ids=set()
    flags=Counter()
    for road in rows(OUTPUT/'Evidence.csv'):
        key=road['edge']
        k=int(key)
        link=edges[k]
        if int(link['way'])!=int(road['osm_way']) or int(link['lanes'])!=int(road['lanes']):
            raise ValueError(f'Wrong lane reference at {k}')
        v=doc['by_edge'].get(key,{})
        new=changes.get(k,{})
        status=v.get('status','unmarked')
        total[status]+=1
        km[status]+=float(np.linalg.norm(nodes['p'][link['a']]-nodes['p'][link['b']]))/1000.
        ways[status].add(int(road['osm_way']))
        if new:
            section_ids.add((new['tile'],new['index']))
            flags[new['basis']]+=1
        data.append(dict(edge=key,osm_way=road['osm_way'],modeled_lanes=road['lanes'],one_way=int(bool(link['flags']&8)),
            osm_lanes=v.get('osm',''),its_total=v.get('national',''),its_directional=v.get('outbound',''),
            lane_status=status,lane_links=v.get('links',''),lane_probes=v.get('checked',0),
            lane_max_m=v.get('gap',''),lane_cosine=v.get('cosine',''),lane_ambiguous=v.get('ambiguous',0),
            previous_lanes=new.get('old',''),previous_width_m=new.get('width_m',''),lane_basis=new.get('basis','')))
    folder.mkdir(parents=True,exist_ok=True)
    save(folder/'LaneAudit.csv',data)
    report=dict(segments=len(data),by_status=dict(total),by_status_ways={s:len(w) for s,w in ways.items()},
                directed_km={k:round(d,3) for k,d in km.items()},adjusted_sections=len(section_ids),
                adjusted_edges=sum(flags.values()),adjustments=dict(flags),
                source='OpenStreetMap lanes and ITS MOCT_LINK, 2026-12-01. The two sources may differ in date and junction conventions.',
                method='At least four of five probes matched per required direction, with the same name, orientation and lane count. Two-way comparisons require both directions.',
                meaning=dict(agreed='Game and both sources agree.',one_source='One count available and consistent.',
                    unmarked='No comparable total.',one_disagrees='One available total differs from the game.',
                    conflict='The two sources disagree.',review='Sources agree on a different count. Check the entire section before changing it.'),
                lanes_sha=digest(METRO/'PilotLanes.bin'),restripe_sha=digest(OUTPUT/'Restriping.json'),
                its_source_sha=doc['source_sha'],graph=graph_sha,evidence=comparison['sha256'],
                files={'LaneAudit.csv':digest(folder/'LaneAudit.csv')})
    (folder/'LaneAudit.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
    print('Lane audit',len(data),dict(total),'adjusted',report['adjusted_sections'],report['adjusted_edges'])


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache',type=Path)
    parser.add_argument('--its',type=Path,help='Folder with roads.jsonl. Omit when reusing a verified cache.')
    parser.add_argument('--export',action='store_true',help='Report on the final graph and selected itineraries')
    parser.add_argument('--out',type=Path,default=OUTPUT)
    args=parser.parse_args()
    if args.its:
        collect(args.cache,args.its)
    if args.export:
        export(args.cache,args.out)
    elif not args.its:
        parser.error('Provide --its or --export')
