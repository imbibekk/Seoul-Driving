"""Validate soft turnaround costs against the selected graph and lane records."""
import struct
from pilot_records import load,sha


def encode(data,graph):
    path=data/'Turnbacks.json'
    doc=load(path)
    authority=load(data.parent/'Field/Junctions.json')['sources']
    ref={f'TData-{i}.csv':authority['Crossroads.csv' if i==10144 else f'TData-{i}.csv']
         for i in range(10144,10148)}
    ref.update({k:sha(data/k) for k in ('Signs.csv','Markings.csv')})
    pairs=doc['pairs']
    if doc['graph']!=graph or doc['sources']!=ref or not 0<len(pairs)==doc['count']<=50000:
        raise ValueError('Turnaround sources changed')
    result=bytearray(struct.pack('<I',len(pairs)))
    prior=(-1,-1)
    for r in pairs:
        key=tuple(r['edges'])
        if (key<=prior or len(key)!=2 or key[0]==key[1] or min(key)<0 or len(r['ways'])!=2
              or not r['incoming'] or not r['outgoing'] or not r['mapped'] or not r['name']
              or not set(r['mapped'])<={'straight','left','right'} or not 0<=r['centre_m']<=29.01):
            raise ValueError('Invalid turnaround case')
        # Simulated routing seconds, never presented as signal timings.
        result.extend(struct.pack('<3I',*key,240 if r['no_turn_markings'] else 210))
        prior=key
    return result,pairs


def confirmed(data,rules):
    buffer,records=encode(data,rules['graph_sha256'])
    if (rules['turnback_pairs']!=len(records) or
            rules['turnbacks_sha256']!=sha(data/'Turnbacks.json')):
        raise ValueError('Changed turnaround coverage')
    return buffer,records


def comparisons(data,starts,inputs):
    from pilot_records import rows
    rules=load(data/'Rules.json')
    _,records=confirmed(data,rules)
    lookup={'%d/%d'%tuple(r['edges']):r for r in records}
    file=data/'TurnComparison.csv'
    if sha(file)!=inputs.get('Reference/Pilot/TurnComparison.csv'):
        raise ValueError('Unexpected turnaround comparison')
    cases={}
    changes=[]
    prior_count=current_count=miss=0
    for row in rows(file):
        i=int(row['index'])
        if not 0<=i<len(starts) or i in cases:
            raise ValueError('Unrecognised comparison')
        place=starts[i]
        before,after=float(row['prior_m']),float(row['current_m'])
        local=float(place["route_m"])==0.
        missing=row['prior_hash']=='0'
        changed=row['prior_hash']!=row['path_hash']
        split=tuple(int(row[v])for v in ('diverge_at','prior_next','current_next'))
        old,new=([lookup[p]for p in row[v].split()]for v in ('prior_pairs','current_pairs'))
        if (row['id']!=place['id'] or row['path_hash']!=place['path_hash'] or
                not 0<=after<100000 or local!=(after==0.) or (local and (changed or old or new or missing)) or abs(after-float(place['route_m']))>.002 or
                (missing and (before!=-1. or old)) or (not missing and (not 0<=before<100000 or (before==0.)!=local))
                or ((not changed or missing) and split!=(-1,-1,-1))
                or (not changed and (before!=after or old!=new))
                or (changed and not missing and (min(split)<0 or split[1]==split[2]))):
            raise ValueError('Route comparison out of sync at '+str(i))
        if missing:
            miss+=1
        elif changed and not local:
            changes.append(round(after-before,3))
        prior_count+=len(old)
        current_count+=len(new)
        cases[i]=dict(origin=row['id'],changed=changed,control_route_found=not(missing or local),
                      comparison_m=before if not (missing or local) else None,selected_m=after,
                      difference_m=None if missing or local else round(after-before,3),
                      first_change=None if split[0]<0 else dict(edge=split[0],comparison=split[1],selected=split[2]),
                      comparison_reversals=old,selected_reversals=new)
    if len(cases)!=len(starts):
        raise ValueError('Incomplete turnaround comparison')
    summary=dict(assessed=len(cases),pairs=len(lookup),sites=len({r['site']for r in records}),
                 matched_comparisons=len(changes),unrouted_control=miss,with_prior=prior_count,
                 with_selected=current_count,additional_km=round(sum(changes)/1000,3),
                 maximum_extra_m=max(changes,default=None),shortest_change_m=min(changes,default=None),
                 scope='Planner comparison with the same lane positions and endpoint, disabling only '
                       'the preference for avoiding unconfirmed reversals. Distances follow graph links. '
                       'Only the selected routes are driven here.')
    return cases,summary


def tangent_bytes(items):
    seen=set()
    if not 1<=len(items)<=50000:
        raise ValueError('Missing fitted movements')
    data=bytearray(struct.pack('<I',len(items)))
    for item in items:
        a,b=item['edges']
        u,v=item['tangents_m']
        if ((a,b) in seen or min(a,b)<0 or max(abs(u),abs(v))>1.65 or
                not .01<abs(u)+abs(v)<3.31 or not item['measurements'] or not item['ways']):
            raise ValueError('Invalid corner measurements')
        seen.add((a,b))
        data.extend(struct.pack('<2I2f',a,b,u,v))
    return data
