"""Check the three reverse drives through Seoripul.
Resolve westbound samples against sorted graph adjacency, independent of trip length.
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
    goal=data['origins'][3]
    if goal['index']!=1727:raise ValueError('The Dongjak approach changed')
    starts={e['index']:e for e in data['places'] if e['number'] in (5,6,10)}
    graph=json.loads(manifest.read_bytes())['graph']
    west,east=graph['portals']
    nodes=[west]+list(range(graph['nodes'],graph['nodes']+graph['added_nodes']))+[east]
    pairs=sorted([*zip(nodes,nodes[1:]),*zip(nodes[1:],nodes)])
    if len(pairs)!=graph['added_edges'] or len(set(nodes))!=len(nodes):raise ValueError('Unexpected graph')
    pos={n:i for i,n in enumerate(nodes)}
    by_edge={graph['edges']+i:(pos[a],pos[b]) for i,(a,b) in enumerate(pairs)}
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
        if (len(samples)<2 or any(b>=a for a,b in samples) or
                any(current[0]>=prev[0] for prev,current in zip(samples,samples[1:]))):
            raise ValueError((start,'Unexpected path or insufficient westbound samples'))
        stats=fields(detail)
        delta=math.dist(goal['approach'],(float(stats['x']),float(stats['y'])))
        guards={k:int(checks[k]) for k in ('static_guard','vehicle_guard','walker_guard','red')}
        planned=float(stats['planned'])
        driven=float(stats['drive'])
        if (not 0<=delta<3 or any(guards.values()) or int(stats['edge'])!=goal['edge'] or
                not 5000<planned<16000 or not planned-20<driven<=planned+1 or
                int(checks['grade_samples'])<100):
            raise ValueError((line,delta,guards))
        rows[active]=dict(start=site['label'],id=active,from_no=site['number'],end=goal['location'],
             westbound_samples=len(samples),status=status,hash=str(order),edges=hops,
             planned_m=planned,driven_m=driven,endpoint_m=round(delta,3),
             simulation_s=float(stats['time']),**guards)
        active=None
    if active is not None or len(rows)!=3 or rows.keys()!=starts.keys():
        raise ValueError('Expected all three trips')
    ordered=sorted(rows.values(),key=lambda v:v['from_no'])
    output.mkdir(exist_ok=True,parents=True)
    with (output/'Seoripul returns.csv').open('w',encoding='utf-8-sig',newline='') as f:
        out=csv.DictWriter(f,fieldnames=list(ordered[0]))
        out.writeheader()
        out.writerows(ordered)
    report=dict(drives=ordered,executable=digest(app/'Contents/MacOS/Seoul'),log=digest(log),
                graph=digest(manifest),places=digest(places))
    (output/'Seoripul returns.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    print('Verified all three westbound drives through Seoripul to Dongjak.')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ['log','places','manifest','output','app']:p.add_argument('--'+key,type=Path,required=True)
    verify(**vars(p.parse_args()))
