"""Additional approaches beyond the first lane width and skew screen.

Use the lane at the actual upstream position, including width transitions.
A second pass accepts skewed paint only when the independently projected
city lane ends corroborate the mark on the correct directed road.
"""
from collections import defaultdict,Counter
import numpy as np


def confirmation(v,marks,edges):
    # Intersect the model lane with the retained cadastral segment on
    # the road under it. Do not copy a stripe from another carriageway.
    prior=v['upstream_edge']
    way=int(edges[prior]['way'])
    axis=np.asarray(v['axis'])
    vec=np.asarray(v['bearing'])
    right=np.array([-vec[1],vec[0]])
    candidates=[]
    for mark,both in marks[way]:
        a,b=(both-axis)@right
        if a*b>0 or abs(a-b)<.25:continue
        first,last=(axis-both)@vec
        d=first+(last-first)*(-a)/(b-a)
        distance=d+v['continuation_m']
        skew=float(abs((first-last)/(a-b)))
        if not (0<=d<=v['length'] and 2.75<=distance<=42. and skew<=.78):continue
        candidates.append(dict(mark=mark,way=way,metres=round(float(distance),3),
                               slope=round(skew,4),hit=(axis-vec*d).round(3).tolist(),
                               endpoints=both.round(3).tolist()))
    if not candidates:return None,False
    if (len({q['mark']for q in candidates})!=1 or
            any(abs(q['metres']-v['setback_m'])>2.15 for q in candidates)):
        return None,True
    return min(candidates,key=lambda q:q['slope']),False


def reliable(v):
    count=len(v['lanes'])
    # Beyond 34 metres the width-only check is a poor discriminator
    # between successive intersections. Require a wide skewed stop front.
    return ((v['setback_m']<=34. or (count>=4 and v['skew']>.24 and v['span_change']<.15 and
                                    v['setback_m']<=42.)) and
            v['axis_gap']<=4.1 and v['lane_gap']<=7. and v['dot']>=.99 and
            v['span_m']<8. and v['span_change']<=.33 and v['skew']<.63 and
            v['register']<=1.95 and (v['span_m']<=5.1 or v['span_change']<.15) and
            (v['register']<1.4 or v['skew']<=.22) and
            (count>1 or (v['register']<=.97 and v['dot']>=.997)) and 'straight' in v['motions'])


def extend(found,candidates,edges,lines,ink):
    marks=defaultdict(list)
    for way,shape,*points in ink:
        marks[int(way)].append((int(shape),np.array(points).reshape(2,2)))
    owners=defaultdict(set)
    for r in lines.values():owners[int(r['a058_row'])].add(int(r['signal']))
    linked={(r['site'],lane) for r in found.values() for lane in r['lanes']}
    selected={}
    diagnostics=Counter()
    for k,v in candidates.items():
        if k in found or any((v['site'],a) in linked for a in v['lanes']):continue
        # Withhold all original paint hits before testing the estimator.
        use=reliable(v)
        evidence=None
        if k not in lines:
            evidence,conflict=confirmation(v,marks,edges)
            if conflict:
                diagnostics['ambiguous_stripe']+=1
                continue
        if not use and not evidence:
            diagnostics['additional_screen']+=1
            continue
        if evidence:
            owners[evidence['mark']].add(v['signal'])
            if evidence['metres']<v['baseline_m']+2.5:continue
        rec={name:value for name,value in v.items()
                  if name not in ('axis','length','bearing','span_m','span_change','register','lane_gap','motions')}
        rec['extended']={name:v[name] for name in ('span_m','span_change','register','lane_gap','motions')}
        if evidence:
            rec['paint_match']=evidence
            rec['lane_end_m']=rec['setback_m']
            rec['setback_m']=evidence['metres']
            rec['east'],rec['south']=evidence['hit']
        selected[k]=rec
    # Use the closest registered approach for each contested lane.
    def score(k):
        r=selected[k]
        return ('paint_match' not in r,r['axis_gap'],r['extended']['register'],k)
    for k in sorted(selected,key=score):
        v=selected[k]
        if 'paint_match' in v and len(owners[v['paint_match']['mark']])!=1:
            diagnostics['competing_signal']+=1
            continue
        claimed={(v['site'],a) for a in v['lanes']}
        if linked.intersection(claimed):
            diagnostics['competing_lane']+=1
            continue
        found[k]=v
        linked.update(claimed)
    return dict(sorted(found.items())),dict(diagnostics)

