"""Locate differences between two game plans for user-initiated Kakao Map review.

Only game data is read. A candidate is never treated as a real-world correction.
"""
import csv
import hashlib
import json
import math

from pilot_reference import PROVIDER


def rows(path):
    with path.open(encoding='utf-8-sig', newline='') as f:
        yield from csv.DictReader(f)


def load_plan(folder):
    path=folder/'Evidence.csv'
    meta=json.loads((folder/'Comparison.json').read_bytes())
    if hashlib.sha256(path.read_bytes()).hexdigest()!=meta['sha256']:
        raise ValueError('Mismatched game road records')
    plan={}
    for r in rows(path):
        points=tuple(float(r[k]) for k in ('start_x','start_y','end_x','end_y'))
        if not all(math.isfinite(v) and abs(v)<50000 for v in points):
            raise ValueError('Invalid road position')
        plan[int(r['edge'])]=(int(r['next']),points)
    if len(plan)!=meta['edges']:
        raise ValueError('Duplicate or missing edge')
    return plan


def path(start, plan):
    k=int(start['edge'])
    points=[(float(start['x']),float(start['y']))]
    for _ in range(int(start['links'])):
        k,xy=plan[k]
        if len(points)>1 and points[-1]!=xy[:2]:
            raise ValueError('Disconnected game path for '+start['id'])
        points.append(xy[2:])
    if k!=-1:
        raise ValueError('Incomplete path for '+start['id'])
    return points


def changes(base, other):
    # Compare coordinates instead of graph indexes or way ids. A split link
    # can also change vertices, so flag differences only for inspection.
    a,b=load_plan(base),load_plan(other)
    left,right=[{s['id']:s for s in rows(f/'Starts.csv')} for f in (base,other)]
    if left.keys()!=right.keys():
        raise ValueError('Catalog changed')
    gate='start-yonsei'
    if any(left[gate][k]!=right[gate][k] for k in ('x','y')):
        raise ValueError('Gate changed')
    result={}
    for name,start in left.items():
        if name==gate:continue
        target=right[name]
        s,t=path(start,a),path(target,b)
        if s==t:continue
        # Clip the last link at the actual arrival point for display.
        t[-1]=(float(right[gate]['x']),float(right[gate]['y']))
        i=0
        while i<min(len(s),len(t)) and s[i]==t[i]:i+=1
        focus=max(0,i-1)
        result[name]=dict(focus=t[focus],plan=t,delta=round(float(target['route_m'])-float(start['route_m']),2),
                          shifted=s[0]!=t[0])
    return result


def district_counts(origins, diffs):
    areas={}
    for p in origins:
        if p['id']=='start-yonsei':continue
        area=p['district'] or 'Outside'
        r=areas.setdefault(area,dict(district=area,provider=PROVIDER,drives=0,rail=0,
                                     candidate_changes=0,spot_checks=0,fully_verified=0,status='pending'))
        if p.get('spot'):
            r['spot_checks']+=1
            r['status']='partial'
        r['drives']+=1
        r['rail']+=int(p['group']=='rail')
        r['candidate_changes']+=int(p['id'] in diffs)
    return [areas[k] for k in sorted(areas)]
