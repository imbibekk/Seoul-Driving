"""Compare left turns with the Seoul lane-connection, sign and arrow registers.

The evidence changes route *preference* only. Never infer traffic law from
an absent connection or apply a sign to an arbitrary direction at its site.
"""
from pathlib import Path
from collections import Counter,defaultdict
import json

import shapely as g
import numpy as np

from pilot_records import rows,load,sha
from pilot_openings import OPENINGS
from pilot_movements import Junctions,perpendicular
from pilot_rules import graph,OUTPUT


def collect(m,cache,props,tags,banned,osm_key,access):
    nodes,e=graph(cache)
    props=np.frombuffer(props,dtype='u1')
    kind={int(k):v.get('highway') for k,v in tags.items() if v.get('junction','') not in ('roundabout','circular')
          and v.get('bridge','no')=='no' and v.get('tunnel','no')=='no'}
    active=np.flatnonzero(((e['flags']&226)==0)&((props&163)==0)&(e['width']>=5.4))
    ends=nodes['p'][e['b']]
    vectors=ends-nodes['p'][e['a']]
    vectors/=np.maximum(.01,np.linalg.norm(vectors,axis=1)[:,None])
    surface={'primary','secondary','tertiary','trunk'}
    out=defaultdict(list)
    receiving=surface|{'primary_link','secondary_link','tertiary_link'}
    for k in active.tolist():
        if kind.get(int(e[k]['way'])) in receiving:out[int(e[k]['a'])].append(k)
    from_end=g.STRtree(g.points(ends[active]))
    deny=[r for r in rows(OUTPUT/'Signs.csv')if r['code']=='214']
    sign_tree=g.STRtree(g.points([[float(q['east']),float(q['south'])]for q in deny]))
    arrows=list(rows(OUTPUT/'Markings.csv'))
    ink=np.array([[float(r['source_x']),float(r['source_y'])]for r in arrows])
    axes=np.array([[float(r['ux']),float(r['uy'])]for r in arrows])
    arrow_tree=g.STRtree(g.points(ink))
    roles=defaultdict(set)
    assigned=defaultdict(set)
    for (site,a,b),moves in m.motions.items():
        for label,_ in moves:
            roles[site,a].add(label)
            assigned[site,a].add(b)
    choices={}
    blocked=set()
    tally=Counter()
    for site,(name,centre) in sorted(m.sites.items()):
        point=g.Point(centre)
        signs=sorted(deny[i]['id']for i in sign_tree.query(point,predicate='dwithin',distance=58.))
        paint=arrow_tree.query(point,predicate='dwithin',distance=132.)
        near=active[from_end.query(point,predicate='dwithin',distance=36.)]
        inward=m.by_site[site,0]
        outward=m.by_site[site,1]
        for group in inward:
            _,_,pt,direction,lanes=m.bundles[group]
            if len(lanes)<2:continue
            # Include additional parallel pockets. Keep an explicitly
            # described or connected left-turn lane even if it is remote
            # from the selected lane centre (e.g. the bay at Sinchon).
            parallel=[k for k in inward if m.bundles[k][3]@direction>.92]
            incoming=sorted({j for k in parallel for _,j in m.bundles[k][4]})
            if any(not roles[site,j] or roles[site,j]-{'straight','right'} or
                   'LeftAllowed' in m.lanes[site,j][1] or 'UTurnAllowed' in m.lanes[site,j][1] for j in incoming):
                tally['positive_or_incomplete']+=1
                continue
            if not any('straight' in roles[site,j] for j in incoming):continue
            normal=perpendicular(direction)
            aligned=[arrows[i]for i in paint if axes[i]@direction>.944 and
                     -101.<(ink[i]-pt)@direction<20. and abs(normal@(ink[i]-pt))<12.]
            if any(int(a['signed_mask'])>0 and int(a['signed_mask'])&10 for a in aligned):
                tally['turn_paint']+=1
                continue
            evidence=sorted({a['id']for a in aligned if (int(a['signed_mask'])&1 and int(a['signed_mask'])>0)
                          or (int(a['signed_mask'])<0 and -int(a['signed_mask'])&2)})
            if not signs and len(evidence)<2:continue
            for i in near.tolist():
                if kind.get(int(e[i]['way'])) not in surface or vectors[i]@direction<.963:continue
                if not -3.<(ends[i]-pt)@direction<88. or abs(normal@(ends[i]-pt))>11.:continue
                for j in out.get(int(e[i]['b']),()):
                    if ((i,j) in banned or e[i]['a']==e[j]['b'] or vectors[i]@vectors[j]<-.54 or
                            perpendicular(vectors[i])@vectors[j]>-.76):continue
                    exits=[k for k in outward if m.bundles[k][3]@vectors[j]>.94 and
                           abs(perpendicular(m.bundles[k][3])@(ends[i]-m.bundles[k][2]))<12. and
                           -4.<m.bundles[k][3]@(m.bundles[k][2]-ends[i])<86.]
                    if not exits or (str(kind.get(int(e[j]['way']))).endswith('_link') and not signs):continue
                    outgoing=sorted({v for k in exits for _,v in m.bundles[k][4]})
                    pair=i,j
                    if any(assigned[site,f].intersection(outgoing) for f in incoming):
                        blocked.add(pair);continue
                    observation=dict(site=site,name=name,edges=[i,j],ways=[int(e[z]['way'])for z in pair],
                                incoming=incoming,exits=outgoing,metres=round(float(np.linalg.norm(ends[i]-centre)),2),
                                links={str(q):sorted(roles[site,q])for q in incoming},
                                arrows=evidence,nearby_signs=signs)
                    if pair in choices and choices[pair]['site']!=site:blocked.add(pair)
                    choices[pair]=observation
    screened=[choices[k] for k in sorted(choices.keys()-blocked)]
    matched=[r for r in screened if r['site'] not in OPENINGS]
    openings=[]
    for site,entry in OPENINGS.items():
        if m.sites[site][0]!=entry['name']:
            raise ValueError('Junction changed since published opening')
        openings.append(dict(entry,withheld=[r['edges'] for r in screened if r['site']==site]))
    return dict(graph=sha(cache/'graph.bin'),osm_sha256=osm_key,access_sha256=access,sources={**m.sources,**{p:sha(OUTPUT/p)for p in ('Signs.csv','Markings.csv')}},
                method='All aligned inbound motor lanes linked, straight/right movements only, no mapped left or U-turn pocket or arrow. Corresponding receiving alignment, with a nearby sign or two corroborating arrows. Sign facing is not assumed. Advisory only.',
                screening=tally,uncertain=len(blocked),openings=openings,turns=matched)


def rebuild(junctions,cache,flags,tags,banned,osm,access):
    proof=collect(Junctions(junctions),cache,flags,tags,banned,osm,access)
    (OUTPUT/'LeftTurns.json').write_text(json.dumps(proof,ensure_ascii=False,indent=1)+'\n')
