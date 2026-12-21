"""Use a district crossing pin to corroborate separated, two-way lane ends.

The pin is a location anchor. Its across-road axis and width were inferred
by the walking builder. Take the longitudinal coordinate from the direct
Seoul T-Data inbound endpoint, never the inferred crosswalk dimensions.
"""
import numpy as np
from pilot_crossbars import sections


def companion(m,r):
    u=np.asarray(r['bearing'])
    v=np.array([-u[1],u[0]])
    sid=r['site']
    pairs=[]
    for slot in m.by_site[sid,1]:
        _,_,_,axis,rows=m.bundles[slot]
        if axis@u>-.99 or len(rows)!=1:continue
        lane=rows[0][1]
        end=m.geometry[sid,lane][0]
        diff=np.array(r['points'][0])-end
        if 2.5<=diff@v<=5. and abs(diff@u)<=6.:
            pairs.append(dict(lane=lane,opposing=end.round(3).tolist(),parallel=round(float(axis@u),4),
                              spacing_m=round(float(diff@v),3),stagger_m=round(float(diff@u),3)))
    return pairs[0] if len(pairs)==1 else None


def supplement(nodes,edges,m,access,known,lines,ink,infer):
    candidates,_=infer(nodes,edges,m,access,broad=True,paired=True)
    pins,_=sections(nodes,edges,include_pins=True)
    allocated={(r['site'],b) for r in known.values() for b in r['lanes']}
    # Reject any ambiguity in the stop-line archive, including a nearby
    # mark missed by the first pass over the road centreline.
    centres=ink[:,2:].reshape(-1,2,2).mean(axis=1)
    estimates={}
    for i,r in candidates.items():
        if i in known or i in lines or i not in pins or len(r['lanes'])!=1:continue
        pin=pins[i]
        if (pin['source']!='district pin' or edges['flags'][i]&8 or r['dot']<.997 or
            r['lane_gap']>1.1 or r['register']>4.5 or r['axis_gap']>4.8 or
            'straight' not in r['motions'] or (r['site'],r['lanes'][0]) in allocated or
            not r['baseline_m']+2.5<=r['setback_m']<=34. or
            not 2.55<=r['setback_m']-pin['crossing_m']<=9.1):continue
        pair=companion(m,r)
        if not pair:continue
        if np.any(np.sum((centres-[r['east'],r['south']])**2,axis=1)<=8.**2):continue
        item={k:r[k] for k in ('span_m','span_change','register','lane_gap','motions')}
        rec={k:v for k,v in r.items() if k not in item and k not in ('axis','length','bearing')}
        rec['extended']=item
        rec['pin_pair']=dict(pair,record=pin['record'],register=pin['register'],
                             crossing_m=pin['crossing_m'],bearing=r['bearing'])
        estimates[i]=rec
    return estimates

