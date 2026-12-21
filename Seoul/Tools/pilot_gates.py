"""Estimate missing approach stops from municipal inbound lane endpoints.

A lane endpoint is a geometric proxy, never labelled as painted or live.
Calibrate the method on matching stripes without using those stripes in
the fit. Only apply it upstream of existing lights and use painted lines
in preference to any proxy. No change to signals, phasing or access.
"""
import argparse
from collections import Counter,defaultdict
import csv
import hashlib
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from pilot_bars import lateral
from pilot_movements import Junctions
from pilot_rules import METRO,OUTPUT,digest,graph


def infer(nodes,edges,m,access,*,broad=False,paired=False,curved=False):
    y=edges['b']
    x=edges['a']
    pts=nodes['p']
    delta=pts[y]-pts[x]
    lengths=np.linalg.norm(delta,axis=1)
    u=delta/np.maximum(.001,lengths[:,None])
    v=np.stack((-u[:,1],u[:,0]),axis=1)
    signals=nodes['signal']
    ok=((edges['flags']&226)==0)&((access&163)==0)&(lengths>.15)
    approach=(signals[y]>=0)&(signals[x]!=signals[y])&ok&(edges['width']>=6.2)
    incoming=defaultdict(list)
    for j in np.flatnonzero(ok).tolist():incoming[int(y[j])].append(j)
    def anchor(k,hint):
        # The pole often terminates a very short link that curves into
        # the intersection. Match the lane cross-section against the
        # tangent under the endpoint itself. Require a single continuous
        # upstream carriageway with no intervening controlled junction.
        at,before=k,0.
        for step in range(18):
            back=float((pts[y[at]]-hint)@u[at])
            if back<-.18:break
            if back<=lengths[at]+.18:return at,before
            if signals[x[at]]>=0 or before+lengths[at]>(46. if broad else 35.):break
            # A short arm may bend toward the junction just after
            # the stop. Test this separately from the straight fit.
            cosine=.95 if curved else .972
            options=[j for j in incoming.get(x[at],()) if u[j]@u[at]>cosine and u[j]@u[k]>min(cosine,.954) and
                     (edges[j]['flags']&8)==(edges[k]['flags']&8) and
                     (abs(edges[j]['width']-edges[k]['width'])<.80 or
                      (broad and edges[j]['way']==edges[k]['way'] and edges[j]['width']>=5.6))]
            if len(options)!=1:break
            before+=lengths[at];at=options[0]
        return -1,None

    inbound=[i for i,(_,role,_,_,lanes) in enumerate(m.bundles) if not role and (broad or len(lanes)>=2)]
    tree=g.STRtree(g.points([m.bundles[i][2]for i in inbound]))
    idx=np.flatnonzero(approach)
    left,right=tree.query(g.points(pts[y[idx]]),predicate='dwithin',distance=58.)
    problem=Counter()
    options=defaultdict(list)
    def skip(label):
        problem[label]+=1
    for i,j in zip(idx[left].tolist(),right.tolist()):
        entry=inbound[j]
        site,_,center,direction,bands=m.bundles[entry]
        if u[i]@direction<.937:skip('bearing');continue
        if np.linalg.norm(pts[y[i]]-m.sites[site][1])>38.:skip('junction');continue
        lane_ids=[q[1]for q in bands]
        endpoints=np.array([m.geometry[site,k][0]for k in lane_ids])
        prior,before=anchor(i,endpoints.mean(axis=0))
        if prior<0:skip('continuity');continue
        road=edges[prior]
        width=float(road['width'])/(1 if road['flags']&8 else 2)
        if u[prior]@direction<.981:skip('tangent');continue
        pivot=pts[y[prior]]
        carriage=pivot+(0. if road['flags']&8 else width*.5)*v[prior]
        # A two-way road widens for turn lanes at the light. Three
        # registered incoming lanes and one opposite lane need not match
        # half of the total width. Keep the lane-end location only where
        # the reciprocal bundle is distinct and parallel to this road.
        split=False
        if not road['flags']&8 and len(bands)==3 and width<4.65:
            distinct=[]
            for pair in m.by_site[site,1]:
                _,_,c2,d2,other=m.bundles[pair]
                if len(other)!=1 or direction@d2>-.983:continue
                sep=(center-c2)@v[prior]
                if 4.25<sep<8.7 and abs((c2-center)@direction)<10.:distinct.append(pair)
            split=len(distinct)==1
        if abs((center-carriage)@v[prior])>(5.8 if broad else 3.1 if split else min(3.65,width*.37)):skip('axis');continue
        if not split and abs(width-len(bands)*3.25)>(10. if broad else 5.1):skip('width');continue
        # Insist on a junction with a vehicle continuation. Do not
        # infer the need to wait from a diverging slip lane alone.
        movements={kind for b in m.by_site[site,1] for _,_,kind,_ in m.allowed.get((entry,b),())}
        if 'straight' not in movements and not {'left','right'}<=movements:
            skip('no_through');continue
        mid=carriage+v[prior]*(lateral(road)-(0. if road['flags']&8 else width*.5))
        lateral_d=(endpoints-mid)@v[prior]
        upstream=(mid-endpoints)@u[prior]
        single=len(bands)==1
        if single and (not broad or width>4.5 or abs(lateral_d[0])>(4.5 if paired else 1.35) or len(movements)<2
                       or u[prior]@direction<.995):
            skip('unconfirmed_single');continue
        if not single and (np.min(np.diff(lateral_d))<1.72 or np.max(np.diff(lateral_d))>5.35 or
                lateral_d[0]>(1.95 if broad else 1.36) or lateral_d[-1]<(-1.95 if broad else -1.36) or np.min(abs(lateral_d))>2.05):
            skip('coverage');continue
        # Interpolate the cross-section only between adjacent lane ends.
        # A surveyed skew is different from a staggered waiting pocket.
        slopes=np.array([0.]) if single else np.diff(upstream)/np.diff(lateral_d)
        skew=float(np.max(abs(slopes)))
        if np.ptp(upstream)>(9. if broad else 5.1) or skew>.76 or np.ptp(slopes)>.42:skip('spread');continue
        if broad and not single and (lateral_d[0]>1.36 or lateral_d[-1]<-1.36) and skew>.13:
            skip('unsupported_slope');continue
        local=float(np.interp(0.,lateral_d,upstream))
        setback=local+before
        if not 5.<=setback<=(45. if broad else 34.) or not -.02<=local<=lengths[prior]+.02:skip('range');continue
        at=mid-u[prior]*local
        if abs((at-pts[y[i]])@v[i]-lateral(edges[i]))>4.5:skip('skewed');continue
        row=dict(edge=i,signal=int(signals[y[i]]),node=int(y[i]),osm_way=int(edges[i]['way']),
                 upstream_edge=prior,continuation_m=round(float(before),3),site=site,lanes=lane_ids,points=endpoints.round(3).tolist(),
                 east=round(float(at[0]),3),south=round(float(at[1]),3),setback_m=round(setback,3),
                 baseline_m=round(min(13.,max(7.,float(edges[i]['width'])*.51+3.)),3),
                 dot=round(float(u[prior]@direction),4),skew=round(skew,4),
                 axis_gap=round(abs(float((center-carriage)@v[prior])),3))
        if broad:
            row.update(motions=sorted(movements),span_m=round(float(np.ptp(upstream)),3),span_change=round(float(np.ptp(slopes)),4),
                       register=round(float(np.min(abs(lateral_d))),3),lane_gap=round(abs(width-len(bands)*3.25),2),
                       axis=mid.tolist(),bearing=u[prior].tolist(),length=float(lengths[prior]))
        if split:
            pair=distinct[0]
            row['reciprocal']={'lane':m.bundles[pair][4][0][1],
                'distance_m':round(float((center-m.bundles[pair][2])@v[prior]),3),
                'dot':round(float(direction@m.bundles[pair][3]),4)}
        options[i].append((entry,row))
    grouped=defaultdict(set)
    for i,rows in options.items():
        for b,_ in rows:grouped[b].add(i)
    found={}
    for i,rows in sorted(options.items()):
        if len(rows)!=1 or len(grouped[rows[0][0]])!=1:skip('competing');continue
        found[i]=rows[0][1]
    return found,problem

def build(cache,src):
    from pilot_gate_records import encode_gates
    m=Junctions(src)
    nodes,edges=graph(cache)
    rules=(METRO/'PilotRules.bin').read_bytes()
    access=rules[20:20+len(edges)]
    found,problem=infer(nodes,edges,m,np.frombuffer(access,'u1'))
    base=json.loads((OUTPUT/'StopLines.json').read_bytes())
    source=METRO/'PilotBars.bin'
    if (digest(source)!=base['sha256'] or base['graph_sha256']!=digest(cache/'graph.bin') or
            digest(OUTPUT/'StopLines.csv')!=base['csv_sha256']):
        raise ValueError('Changed painted stop lines')
    raw=source.read_bytes()
    magic,n,count=struct.unpack_from('<III',raw)
    if magic not in (0x31534250,0x32534250) or len(raw)!=12+32*count or n!=len(edges):
        raise ValueError('Unknown stripe data')
    painted=base['matched']
    raw=raw[12:12+32*painted]
    if len(raw)!=painted*32:
        raise ValueError('Missing stripe')
    if magic==0x31534250:
        base['painted_sha256']=base['sha256']
    with (OUTPUT/'StopLines.csv').open(encoding='utf-8-sig') as f:
        lines={int(row['edge']):row for row in csv.DictReader(f)}
    from pilot_gate_wide import extend
    extras,_=infer(nodes,edges,m,np.frombuffer(access,'u1'),broad=True)
    curved,_=infer(nodes,edges,m,np.frombuffer(access,'u1'),broad=True,curved=True)
    curved={i:v for i,v in curved.items() if i not in extras and len(v['lanes'])>=2 and
            v['dot']>=.995 and 'straight' in v['motions'] and v['skew']<=.4 and
            v['axis_gap']<=3.25 and v['span_change']<=.18}
    with np.load(cache/'stop_ink.npz',allow_pickle=False) as archive:
        if str(archive['original'])!=base['painted_sha256']:
            raise ValueError('Refresh stop_ink.npz with pilot_bars.py')
        from pilot_gate_wide import reliable
        # Keep the original screening thresholds. Consider a bend only
        # if the lane ends are parallel to the actual upstream segment.
        curved={i:r for i,r in curved.items() if i not in found and reliable(r)}
        found,extra=extend(found,{**extras,**curved},edges,lines,archive['segments'])
        for j in curved.keys() & found.keys():found[j]['curved']=True
        from pilot_single import supplement
        pairs=supplement(nodes,edges,m,np.frombuffer(access,'u1'),found,lines,archive['segments'],infer)
        found=dict(sorted({**found,**pairs}.items()))
    problem.update(extra)
    use=[]
    check=[]
    for k,row in found.items():
        if k in lines:
            check.append(dict(edge=k,extended='extended' in row,painted_m=float(lines[k]['setback_m']),
                              estimate_m=row['setback_m'],baseline_m=row['baseline_m']))
        elif row['setback_m']>=row['baseline_m']+2.5:
            # Never move an estimated signal stop closer to crossing traffic.
            use.append(row)
        else:problem['no_extra_margin']+=1
    if not check:
        raise ValueError("No painted approaches to validate lane ends. Keeping the existing stop lines.")
    deltas=np.array([[a['estimate_m']-a['painted_m'],a['baseline_m']-a['painted_m']] for a in check])
    def stats(column):
        error=np.abs(deltas[:,column])
        return dict(mean_m=round(float(error.mean()),3),median_m=round(float(np.median(error)),3),
                    p95_m=round(float(np.percentile(error,95)),3),over_6_m=int(sum(error>6.)))
    doc=dict(sources=m.sources,graph_sha256=base['graph_sha256'],access_sha256=hashlib.sha256(access).hexdigest(),
             calibration=dict(n=len(check),endpoint=stats(0),width=stats(1)),overlap=check,additional=use,rejected=problem,
             method='Estimate from adjacent T-Data inbound lane ends. Existing signals only, painted approaches always take precedence.')
    for family,select in [('original',False),('extended',True)]:
        delta=deltas[np.array([r['extended']==select for r in check])]
        if not len(delta):continue
        err=np.abs(delta)
        doc['calibration'][family]=dict(n=len(err),
            median_m=np.median(err,axis=0).round(3).tolist(),
            p95_m=np.percentile(err,95,axis=0).round(3).tolist(),
            over_6_m=(err>6.).sum(axis=0).tolist())
    if pairs:
        from pilot_crossbars import CROSSINGS
        from pilot_records import sha
        doc.update(paired=len(pairs),crossings_sha256=sha(CROSSINGS))
    doc.update(confirmed=sum('paint_match' in r for r in use),
               extended=sum('extended' in r for r in use),
               method='Approaches projected at the upstream model lane. Original paint, then corroborated '
                      'skewed stripes, then T-Data lane-end estimates. The paint table is excluded from '
                      'the estimate. Statistics compare geometry with existing paint during calibration, '
                      'not an independent test. Paired values list lane endpoints then road width. '
                      'Single-lane cases marked pin_pair use two opposite lane ends plus a district crossing anchor.')
    from pilot_publish import staged
    with staged(OUTPUT,METRO,['LaneEnds.json','StopLines.json'],['PilotBars.bin'],
                ['StopLines.csv']) as (data,metro):
        source=metro/'PilotBars.bin'
        variant=data/'LaneEnds.json'
        variant.write_text(json.dumps(doc,separators=(',',':'),ensure_ascii=False)+'\n')
        result=struct.pack('<III',0x32534250,n,painted+len(use))+raw+encode_gates(doc,len(edges))
        source.write_bytes(result)
        base.update(sha256=digest(source),lane_ends=len(use),supplemental_paint=doc["confirmed"],lane_ends_sha256=digest(variant),
                    note='A058_L stop lines take precedence, followed by T-Data lane-end estimates and then the width model.')
        (data/'StopLines.json').write_text(json.dumps(base,indent=1,ensure_ascii=False)+'\n')
        from pilot_gate_records import verify_gates
        verify_gates(data,metro,evidence=OUTPUT,city=METRO)
    print('Additional',len(use),'calibration',doc['calibration'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('src',type=Path)
    args=p.parse_args()
    build(args.cache,args.src)

