"""Compare the R menu to the C++ graph test and a separate fleet run.

An arrival on a different directed edge, an altered sequence or a nearby
building centre cannot substitute for the verified inbound street approach.
"""
import argparse
import csv
import json
import math
from pathlib import Path
from pilot_visitor_lanes import digest,write
from pilot_visitor_verify import fields,read_log

def require(ok,*why):
    if not ok:raise ValueError(why)

def verify(logs,label,places,choices,output,app):
    data=json.loads(places.read_bytes())
    pins=data['origins']
    starts=data['places']+[data['campus']]
    routes={(a['index'],b['index']):(a,b) for a in starts for b in pins}
    require(len(routes)==286 and len({v['district'] for v in pins})==25,'Menu changed')
    plan={}
    with choices.open(encoding='utf-8-sig') as src:
        for v in csv.DictReader(src):
            key=int(v['origin']),int(v['goal'])
            require(key not in plan and key in routes,'Unexpected route',key)
            a,b=routes[key]
            require(int(v['district'])==b['number'] and int(v['place'])==a['number'],'Route pin',key)
            plan[key]=v
    menu=logs/f'{label}-revMenu.log'
    hashes={menu.name:digest(menu)}
    shown=set()
    for line in read_log(menu).splitlines():
        if 'RETURN_NAV ' not in line:continue
        v=fields(line.split('RETURN_NAV ')[-1])
        key=int(v['origin']),int(v['goal'])
        require(key not in shown and key in plan,'Unexpected reverse preview',key)
        expected=plan[key]
        require(all(v[k]==expected[k] for k in ('district','place','hash')) and
                all(abs(float(v[k])-float(expected[k]))<.001 for k in ('metres','east','south')),
                'Plan/preview mismatch',key)
        shown.add(key)
    require(set(routes)==set(plan)==shown,'Incomplete menu')
    trips={}
    for anchor in pins:
        gid=anchor['index']
        path=logs/f'{label}-back-{gid}.log'
        hashes[path.name]=digest(path)
        current=test=None
        for line in read_log(path).splitlines():
            if 'PILOT_PATH ' in line:
                require(current is None and test is None,'No arrival',path)
                current,order,hops=map(int,line.split('PILOT_PATH ')[-1].split())
            if 'PILOT_CHECKS ' in line:
                require(current is not None and test is None,'Unassigned checks',path)
                test=fields(line.split('PILOT_CHECKS ')[-1])
            if 'PILOT_TRIP_END ' not in line:continue
            ai,bi,status,detail=line.split('PILOT_TRIP_END ')[-1].split(' ',3)
            key=int(ai),int(bi)
            require(key==(current,gid) and key not in trips and test and status=='arrived','Unfinished',key,status)
            info=fields(detail)
            ref=plan[key]
            require(order==int(ref['hash']) and hops==int(ref['links']) and info['edge']==ref['last'],'Wrong itinerary',key)
            planned=float(ref['metres'])
            driven=float(info['drive'])
            delta=math.hypot(float(ref['east'])-float(info['x']),float(ref['south'])-float(info['y']))
            guards={k:int(test[k]) for k in ('static_guard','vehicle_guard','walker_guard','red')}
            require(abs(planned-float(info['planned']))<.02 and .95*planned-12.<driven<planned*1.05+12. and
                    delta<1.50 and abs(delta-float(info['gap']))<.01 and not any(guards.values()),
                    'Arrival, distance or contact check failed',key,delta,guards)
            origin,destination=routes[key]
            trips[key]=dict(from_no=origin['number'],to_no=destination['number'],origin=origin['label'],
                destination=destination['location'],district=destination['district'],status=status,hash=str(order),
                edges=hops,planned_m=round(planned,3),driven_m=driven,endpoint_m=round(delta,4),
                approach_from_departure_m=round(float(ref['approach_gap']),3),simulation_s=float(info['time']),
                max_wait_s=float(test['max_wait']),signals=int(info['signals']),yields=int(info['yields']),
                bars=int(test['bars']),**guards)
            current=test=None
        require(current is None and test is None,'Truncated trip',path)
    require(set(trips)==set(routes),'Incomplete drives')
    rows=sorted(trips.values(),key=lambda x:(x['to_no'],x['from_no']))
    report=dict(version=digest(app/'Contents/MacOS/Seoul'),anchors=len(pins),places=len(starts),arrived=len(rows),
                districts=len({v['district'] for v in pins}),previews=len(shown),longest_m=max(v['planned_m'] for v in rows),
                max_to_endpoint_m=max(v['endpoint_m']for v in rows),max_wait_s=max(v['max_wait_s'] for v in rows),
                totals={k:round(sum(r[k]for r in rows),2)for k in ['driven_m','planned_m','signals','yields','bars',
                     'static_guard','vehicle_guard','walker_guard','red']},choices=digest(choices),pins=digest(places),
                logs=hashes,note='Each trip is independently routed. Endpoint error is to the inbound stopping point. Repeated streets count on each trip. Traffic is simulated.')
    output.mkdir(exist_ok=True,parents=True)
    write(output/'Return drives.csv',rows)
    (output/'Return verification.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
    print('Return arrivals',len(rows),report['totals'],'maximum gap',report['max_to_endpoint_m'])

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('logs','places','choices','output','app'):parser.add_argument('--'+k,type=Path,required=True)
    parser.add_argument('--label',required=True)
    verify(**vars(parser.parse_args()))
