"""Identify divided-road turnarounds without a matching movement.

Prefer a supported route where a short pair of lefts would reverse across
a single measured junction. Missing records are never legal restrictions.
"""
from collections import defaultdict,Counter
import json
from pathlib import Path
import numpy as np
import shapely as g
from pilot_movements import Junctions,perpendicular
from pilot_records import load,rows,sha
from pilot_rules import graph,OUTPUT,EXCLUDED,REVERSE,UNCERTAIN,HAZARD,METRO


def pairs(src,cache):
    data=Junctions(src)
    nodes,links=graph(cache)
    names=load(cache/'matched.json')
    hazards=np.fromfile(METRO/'PilotRules.bin',dtype='u1',count=len(links),offset=20)
    # Verify both one-way carriageways against the motor lane bundles.
    eligible=np.flatnonzero(((links['flags']&(2|8|32|64|128))==8)&
                            (links['lanes']>=2)&((hazards&(EXCLUDED|REVERSE|UNCERTAIN|HAZARD))==0))
    endpoints=np.stack([nodes['p'][links[side][eligible]] for side in ('b','a')]).astype(float)
    axis=endpoints[0]-endpoints[1]
    axis=axis/np.linalg.norm(axis,axis=1)[:,None]
    roads=[names.get(str(links[k]['way']),{}).get('name','') for k in eligible]
    trees=[g.STRtree(g.points(pts)) for pts in endpoints]
    signs=[r for r in rows(OUTPUT/'Signs.csv') if r['code'] in ('309-2','311')]
    index=g.STRtree([g.Point(float(r['east']),float(r['south']))for r in signs])
    paint=[r for r in rows(OUTPUT/'Markings.csv') if abs(int(r['signed_mask']))&8]
    coords=np.asarray([(float(r['source_x']),float(r['source_y']))for r in paint])
    axes=np.asarray([(float(r['ux']),float(r['uy']))for r in paint])
    tips=g.STRtree(g.points(coords))
    positive={int(r['edge']) for r in paint if int(r['signed_mask'])>0}
    tallies=Counter()
    records={}
    known=defaultdict(list)
    for (k,a,b),moves in data.motions.items():
        for label,_ in moves:
            known[k,a].append((b,label))
    for site,(intersection,centre) in sorted(data.sites.items()):
        point=g.Point(centre)
        indexes=[tree.query(point,predicate='dwithin',distance=29.)for tree in trees]
        if any(len(h)==0 for h in indexes):
            continue
        def candidates(group):
            _,role,loc,u,lanes=data.bundles[group]
            matches=[]
            for j in indexes[role]:
                j=int(j)
                if not roads[j] or axis[j]@u<.941:
                    continue
                v=endpoints[role,j]-loc
                if not -4.<(1-2*role)*(u@v)<76. or abs(perpendicular(u)@v)>8.:
                    continue
                matches.append(j)
            return matches
        near_sign=bool(len(index.query(point,predicate='dwithin',distance=58.)))
        near=tips.query(point,predicate='dwithin',distance=126.)
        for f in data.by_site[site,0]:
            _,_,entry,u,lanes=data.bundles[f]
            incoming=sorted(v for _,v in lanes)
            allowed=sorted({kind for a in incoming for b,kind in known[site,a]})
            if (not allowed or 'uturn' in allowed or any('UTurn' in data.lanes[site,a][1]
                                                        for a in incoming)):
                tallies['movement_or_unknown']+=1
                continue
            approach=candidates(f)
            if not approach:
                continue
            aligned=[paint[j]for j in near if axes[j]@u>.94 and
                     -98.<(coords[j]-entry)@u<36. and abs((coords[j]-entry)@perpendicular(u))<14.]
            if any(int(row['signed_mask'])>0 for row in aligned) or any(int(eligible[i]) in positive for i in approach):
                tallies['paint_present']+=1
                continue
            if near_sign:
                tallies['near_sign']+=1
                continue
            for h in data.by_site[site,1]:
                _,_,exit,v,lanes_out=data.bundles[h]
                if u@v>-.937 or (f,h) in data.allowed or np.linalg.norm(entry-exit)>48.:
                    continue
                departure=candidates(h)
                outgoing=sorted(v for _,v in lanes_out)
                if any(b in outgoing for a in incoming for b,_ in known[site,a]):
                    continue
                for i in approach:
                    for j in departure:
                        if roads[i]!=roads[j] or axis[i]@axis[j]>-.94:
                            continue
                        d=endpoints[1,j]-endpoints[0,i]
                        if not (-35.<=perpendicular(axis[i])@d<=-5. and abs(axis[i]@d)<17.):
                            continue
                        key=int(eligible[i]),int(eligible[j])
                        dist=float(np.linalg.norm((endpoints[1,j]+endpoints[0,i])*.5-centre))
                        info=dict(site=site,junction=intersection,name=roads[i],edges=list(key),
                                  ways=[int(links[k]['way'])for k in key],incoming=incoming,
                                  outgoing=outgoing,mapped=allowed,
                                  no_turn_markings=sorted(r['id']for r in aligned),
                                  centre_m=round(dist,2))
                        if key not in records or dist<records[key]['centre_m']:
                            records[key]=info
    found=[records[k]for k in sorted(records)]
    sources={**data.sources,**{f:sha(OUTPUT/f)for f in ('Signs.csv','Markings.csv')}}
    return dict(graph=sha(cache/'graph.bin'),sources=sources,
                scope='Pairs of separate carriageways near the same T-Data intersection. Prefer alternatives '
                      'only across a short reversal. A matching U-turn connection, arrow or nearby sign '
                      'exempts the approach. This is a route preference only. No legal restriction is inferred.',
                screened=dict(tallies),count=len(found),pairs=found)


if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('src',type=Path)
    p.add_argument('cache',type=Path)
    args=p.parse_args()
    doc=pairs(args.src,args.cache)
    print(doc['count'],'arm pairs at',len({r['site']for r in doc['pairs']}),'junctions.',doc['screened'])
    (OUTPUT/'Turnbacks.json').write_text(json.dumps(doc,ensure_ascii=False,separators=(',',':'))+'\n')

