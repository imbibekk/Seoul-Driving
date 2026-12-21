"""Second pass for narrow two-way roads with a continuous painted divider.

The ordinary survey searches inside the old road. This supplement can detect
a systematic displacement of most of a lane. Both approaches must show the
same three registered markings. The update is capped and tapered. No graph
connection, lane count or access permission is inferred from paint.
"""
from __future__ import annotations

import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g
from pilot_fit import alignment, land, placement, raw, restrict
from pilot_records import load,sha
from pilot_register import accepted
from pilot_registration import Lines,observe
from pilot_rules import graph,METRO,OUTPUT
from pilot_stripes import FILES


def survey(n,e,t,material):
    valid,info=accepted(METRO,OUTPUT)
    sources=load(OUTPUT.parent/'Field/Streets.json')['sources']
    if np.load(material)['stamps'].tolist()!=[sources[k]for k in FILES] or info['csv_sha256']!=sha(OUTPUT/'CurrentLines.csv'):
        raise ValueError('Wrong edition of the city lines')
    stripe=Lines(material,np.flatnonzero(valid))
    observations=defaultdict(dict)
    eligible=np.flatnonzero((e['a']<e['b'])&(e['lanes']==2)&((e['flags']&(2|8|32|64|128))==0))
    for j in eligible:
        q=e[j]
        if not t.get(str(q['way']),{}).get('name'):
            continue
        k,l=int(q['a']),int(q['b'])
        a=n['p'][k]
        d=n['p'][l]-a
        length=np.linalg.norm(d)
        if not 9<=length<220:
            continue
        estimate=stripe.index.query(g.Point(a+d*.5),predicate='dwithin',distance=6.)
        if 1 not in stripe.kind[estimate] or len(estimate)<2:
            continue
        u=d/length
        count=int(np.ceil(length/1.45))
        dist=(np.arange(count)+.5)*length/count
        marks=stripe.transverse(a+u*dist[:,None],u)
        for i,h,m in ((k,l,marks),(l,k,marks[::-1])):
            row=observe(int(j),u,dist,m,2)
            if row:
                observations[i][h]=row
    return observations


def select(n,e,t,observations,prior):
    used={q['node'] for q in prior['updates']}
    for name in ('LaneVeto','AlignmentVeto'):
        used.update(i for v in load(OUTPUT/(name+'.json'))['collisions'] for i in v['nodes'])
    neighbours=defaultdict(lambda:defaultdict(list))
    ids=list(observations)
    for j in np.flatnonzero(np.isin(e['a'],ids)|np.isin(e['b'],ids)):
        a,b=int(e[j]['a']),int(e[j]['b'])
        if a in observations:
            neighbours[a][b].append(int(j))
        if b in observations:
            neighbours[b][a].append(int(j))
    base=raw(METRO/'lanes.bin')
    chosen={}
    for k,cuts in observations.items():
        if k in used or len(cuts)!=2 or len(neighbours[k])!=2:
            continue
        roads=sorted({j for ids in neighbours[k].values()for j in ids})
        links=e[roads]
        if (len(roads)!=4 or len(set(links['way']))!=1 or any(links['flags']&(2|8|32|64|128))
                or any(links['lanes']!=2)):
            continue
        way=int(links['way'][0])
        tag=t[str(way)]
        if (tag.get('tunnel','no')!='no' or tag.get('bridge','no')!='no' or tag.get('layer','0')!='0'
                or tag.get('junction') or tag.get('lanes','2')!='2'):
            continue
        pieces=list(cuts.values())
        evidence={tuple(sorted(x[3] for x in vals))for a in pieces for _,vals in a['cuts']}
        if len(evidence)!=1 or len(set(next(iter(evidence))))!=3:
            continue
        first,second=[v['intercept']*np.array(v['normal'])for v in pieces]
        if np.linalg.norm(first-second)>.82:
            continue
        members=sorted(neighbours[k])
        center=n['p'][k]
        lines=[n['p'][j]-center for j in members]
        sizes=[np.linalg.norm(s) for s in lines]
        if lines[0]@lines[1]>-.964*sizes[0]*sizes[1]:
            continue
        displacement=(first+second)*.5
        size=np.linalg.norm(displacement)
        if size<1.1:
            continue
        factor=min(.865,2.225/size,.070*min(sizes)/size)
        end=(center+displacement*factor).astype('<f4').astype(float)
        moved=np.linalg.norm(end-center)
        if (moved<.84 or moved>2.231 or
                any(np.floor(center/1000.)!=np.floor(end/1000.)) or
                min(abs((center+500)%1000-500))<.04 or abs(land(end)-land(center))>.48 or
                abs(land(center)-n['z'][k])>.04 or
                not np.array_equal(struct.unpack_from('<3f',base,16+k*20),(*center,n['z'][k]))):
            continue
        chosen[k]=dict(node=k,road=tag['name'],ways=[way],edges=roads,neighbours=members,
            before=center.tolist(),after=end.tolist(),moved_m=round(float(moved),3),
            guides=members,sections=pieces,paired_nodes=[],continuous_markings=list(next(iter(evidence))))
    return chosen


def clipped(n,e,t,candidates,blocks,cache,planning,national):
    """Use the reviewed retained solid at Wirye, rechecking the same parcel.

    This is a joint fit. Use the authenticated footprint, both ITS references,
    and the real UQ151 boundary to recompute what would remain, including
    both sides of the road. Keep the entire raw polygon for other parcels.
    """
    from pilot_rechecks import read,limit
    from pilot_planning import load_shapes
    from pilot_footprints import attached
    key='g2091-17'
    affected={k:v for k,v in candidates.items() if v['ways']==[857253585]}
    if not affected:
        return {}
    current=n['p'].copy()
    for k,item in affected.items():
        current[k]=item['after']
    flags=np.fromfile(METRO/'PilotRules.bin',dtype='u1',offset=20,count=len(e))
    record=read(national,current,e,flags,t,*load_shapes(planning,cache))[key]
    with blocks.open() as lines:
        for row in lines:
            if '"g2091-17"' not in row:
                continue
            tile,index,tag,h,kind,floors,known,name,typ,shell,holes=json.loads(row)
            if (tag!=key or known or name or floors or abs(h-3.2)>.01 or
                    typ!='yes' or kind or holes or index in attached(tile)):
                raise ValueError('The provisional source feature has changed')
            poly=g.Polygon(shell)
            surface,support,_=limit(record,tile,index,shell,poly)
            retained=poly.difference(surface)
            if len(support[0]['its'])<2 or retained.area<.5*poly.area:
                raise ValueError('Check the retained roadside buildings')
            for k,item in affected.items():
                for j in item['neighbours']:
                    if g.LineString([current[k],current[j]]).distance(retained)<3.19:
                        raise ValueError('Retained geometry is too close to the street')
                item['verified_remainder']=tag
            return {key:retained}
    raise ValueError('Missing Wirye parcel')


def build(cache,material,atlas,blocks,planning,national):
    n,e=graph(cache)
    t=load(cache/'matched.json')
    previous=cache/'earlier.bin'
    prior=load(cache/'earlier.json')
    if (prior['sha256']!=sha(previous) or sha(cache/'graph.bin')!=sha(cache/'preEdge.bin')
            or 'continuous_nodes' in prior):
        raise ValueError('Expect the graph and overlay before the continuous-marking fit')
    observed=survey(n,e,t,material)
    proposed=select(n,e,t,observed,prior)
    excluded=set()
    log=OUTPUT/'ContinuityVeto.json'
    if log.exists():
        evidence=load(log)
        if evidence['before']!=sha(previous):
            raise ValueError('Veto for a different alignment')
        for case in evidence['issues']:
            affected=sorted(k for k,v in proposed.items() if case['edge'] in v['edges'])
            if not affected or case['nodes']!=affected or not case['cause']:
                raise ValueError('Incorrect continuity veto')
            excluded.update(affected)
    for k in excluded:
        del proposed[k]
    replacement=clipped(n,e,t,proposed,blocks,cache,planning,national)
    accepted=restrict(n,e,proposed,blocks,approaches=True,retained=replacement)
    accepted=placement(accepted,atlas)
    if any(k not in accepted for k,v in proposed.items() if v.get('verified_remainder')):
        raise ValueError('Incomplete joint fit')
    data=alignment(previous.read_bytes(),accepted)
    records=prior['updates']+list(accepted.values())
    prior.update(updates=records,nodes=len(records),edges=len({k for v in records for k in v['edges']}),
        max_move=max(v['moved_m']for v in records),roads=len({v['road']for v in records}),
        approach_nodes=prior['approach_nodes']+len(accepted),continuous_nodes=len(accepted),
        continuous_base=sha(previous),continuous_graph=sha(cache/'preEdge.bin'),
        continuous_method='Require the same divider and both road margins on both adjoining directions. '
             'Limit shifts to 2.225 m or 7 percent of the shorter link. A measured displacement may remain.',
        sha256=hashlib.sha256(data).hexdigest())
    (METRO/'PilotAlignment.bin').write_bytes(data)
    (OUTPUT/'StreetAlignment.json').write_text(json.dumps(prior,indent=1,ensure_ascii=False)+'\n')
    print(len(records),len(accepted),len({v['road']for v in accepted.values()}),sorted(accepted))


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','material','atlas','blocks','planning','national'):
        args.add_argument(name,type=Path)
    build(**vars(args.parse_args()))
