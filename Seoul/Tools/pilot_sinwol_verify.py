"""Check the eight westbound traffic replays that use the Sinwol tunnel.
The game logs one travel sample every 12 simulated seconds. Branch checks use the
actual edge IDs in those samples, independent of destination names or distances.
"""
import argparse
import csv
import json
import math
from pathlib import Path
from pilot_visitor_lanes import digest
from pilot_visitor_verify import fields,read_log

def verify(log,places,manifest,output,app):
    data=json.loads(places.read_bytes())
    goal=data['origins'][10]
    if goal['index']!=1734:raise ValueError('The Guro approach changed')
    starts={e['index']:e for e in data['places'] if e['number'] not in (2,6)}
    ranges=json.loads(manifest.read_bytes())['graph']['inclusive_edge_ranges']
    by_edge={i:int(k) for k,spans in ranges.items() for first,last in spans for i in range(first,last+1)}
    if len(by_edge)!=sum(last-first+1 for spans in ranges.values() for first,last in spans):
        raise ValueError('Overlapping edge ranges')
    active=None
    rows={}
    for line in read_log(log).splitlines():
        if 'PILOT_PATH ' in line:
            if active is not None:raise ValueError('Incomplete drive')
            active,order,hops=map(int,line.split('PILOT_PATH ')[1].split())
            samples=[]
            checks=None
        if 'PILOT_TRAVEL ' in line:
            if active is None:raise ValueError('Unexpected travel record')
            edge=int(line.split('PILOT_TRAVEL ')[1].split()[9])
            if edge in by_edge:samples.append(by_edge[edge])
        if 'PILOT_CHECKS ' in line:
            if active is None or checks is not None:raise ValueError('Unpaired signal checks')
            checks=fields(line.split('PILOT_CHECKS ')[1])
        if 'PILOT_TRIP_END ' not in line:continue
        start,end,status,detail=line.split('PILOT_TRIP_END ')[1].split(' ',3)
        if active!=int(start) or int(end)!=goal['index'] or active in rows or status!='arrived' or not checks:
            raise ValueError('Unexpected arrival '+line)
        site=starts[active]
        olympic=site['number'] in (5,7,10)
        branch,wrong=(862460947,931083419) if olympic else (931083419,862460947)
        if (wrong in samples or 862460944 in samples or samples.count(branch)<2 or
                samples.count(862460945)<20 or samples.index(branch)>samples.index(862460945)):
            raise ValueError((start,'Unexpected path or insufficient westbound samples'))
        stats=fields(detail)
        delta=math.dist(goal['approach'],(float(stats['x']),float(stats['y'])))
        guards={k:int(checks[k]) for k in ('static_guard','vehicle_guard','walker_guard','red')}
        planned=float(stats['planned'])
        driven=float(stats['drive'])
        if (not 0<=delta<3 or any(guards.values()) or int(stats['edge'])!=goal['edge'] or
                not 19000<planned<36000 or not planned-20<driven<=planned+1 or
                int(checks['grade_samples'])<1500):
            raise ValueError((line,delta,guards))
        rows[active]=dict(start=site['label'],id=active,from_no=site['number'],end=goal['location'],
             entry='Olympic-daero' if olympic else 'Yeoui-daero',branch_samples=samples.count(branch),
             trunk_samples=samples.count(862460945),status=status,hash=str(order),edges=hops,
             planned_m=planned,driven_m=driven,endpoint_m=round(delta,3),
             simulation_s=float(stats['time']),**guards)
        active=None
    if active is not None or len(rows)!=8 or rows.keys()!=starts.keys():
        raise ValueError('Expected all eight trips')
    ordered=sorted(rows.values(),key=lambda v:v['from_no'])
    output.mkdir(exist_ok=True,parents=True)
    with (output/'Sinwol returns.csv').open('w',encoding='utf-8-sig',newline='') as f:
        out=csv.DictWriter(f,fieldnames=list(ordered[0]))
        out.writeheader()
        out.writerows(ordered)
    report=dict(drives=ordered,executable=digest(app/'Contents/MacOS/Seoul'),log=digest(log),
                graph=digest(manifest),places=digest(places))
    (output/'Sinwol returns.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    print('Verified both westbound branches and all eight trips to Guro.')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ['log','places','manifest','output','app']:p.add_argument('--'+key,type=Path,required=True)
    verify(**vars(p.parse_args()))
