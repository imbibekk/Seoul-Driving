"""Match each headless Unreal traffic replay to the exact in-game menu itinerary.

Logs use LABEL-all.log from VisitorReview and LABELdrive-INDEX.log from PilotFleet.
A matching hash checks directed edge order. Coordinates check the actual endpoint.
"""
import json, re, argparse, csv, math
from pathlib import Path
from collections import Counter
from pilot_visitor_lanes import digest,write

def fields(row):
    return {k:v for k,v in re.findall(r'([a-z_0-9]+)=([^ ]+)',row)}
def read_log(name):
    s=name.read_text()
    if re.search(r'CITY_DATA_ERROR|_FAIL|Fatal error:|LogTemp: Error:|Assertion failed:|Ensure condition failed:|Unhandled Exception:',s) or 'LogExit: Exiting.' not in s:
        raise ValueError('Incomplete Unreal session '+name.name)
    return s

def validate(logs,label,places,source,output,app,previous=None):
    output.mkdir(parents=True,exist_ok=True)
    doc=json.loads(places.read_bytes())
    goals=doc['places']+[doc['campus']]
    anchors=doc['origins']
    scheduled={(r['index'],s['index']):(r,s)for r in anchors for s in goals}
    nav={};endpoints={}
    for line in read_log(logs/(label+'-all.log')).splitlines():
        if 'VISITOR_NAV ' not in line:continue
        row=fields(line.split('VISITOR_NAV ')[1]);start,goal=int(row['from']),int(row['route'])
        key=anchors[start]['index'],int(row['index'])
        if key in nav or scheduled[key][1]['number']!=goal:raise ValueError('Unexpected route preview')
        nav[key]=row
        path=source/f'Visitor-{start:02}-{goal:02}.csv'
        with path.open()as f:
            pts=list(csv.DictReader(f))
        if len(pts)!=int(row['points'])or abs(float(pts[-1]['distance'])-float(row['metres']))>.002:
            raise ValueError((path.name,len(pts),row))
        endpoints[key]=(float(pts[-1]['east']),float(pts[-1]['south']),digest(path))
    if sorted(nav)!=sorted(scheduled):raise ValueError('Check every origin')
    trips={};hashes={}
    prev={}
    if previous:
        for dest in goals:
            text=read_log(logs/f"{previous}drive-{dest['index']}.log")
            for a,b,status in re.findall(r'PILOT_TRIP_END (\d+) (\d+) (\w+)',text):prev[int(a),int(b)]=status
        if sorted(prev)!=sorted(nav):raise ValueError('Incomplete earlier set')
    for dest in goals:
        gid=dest['index']
        path=logs/f'{label}drive-{gid}.log'
        text=read_log(path)
        hashes[path.name]=digest(path)
        order=check=driver=None
        for line in text.splitlines():
            if 'PILOT_PATH 'in line:
                if driver is not None:raise ValueError('Path not completed')
                driver,order,hops=map(int,line.split('PILOT_PATH ')[-1].split())
            if 'PILOT_CHECKS 'in line:
                if check is not None:raise ValueError('Unassigned checks')
                check=fields(line.split('PILOT_CHECKS ')[1])
            if 'PILOT_TRIP_END ' not in line:continue
            raw=line.split('PILOT_TRIP_END ')[-1]
            a,b,status,detail=raw.split(' ',3)
            key=(int(a),int(b))
            start,item=scheduled[key]
            if key in trips or key!=(driver,gid)or status!='arrived' or not check:raise ValueError((path.name,raw))
            stats=fields(detail)
            expected=nav[key];x,y,sha=endpoints[key]
            guards={v:int(check[v])for v in ('static_guard','vehicle_guard','walker_guard','red')}
            planned=float(expected['metres']);drive=float(stats['drive'])
            delta=math.hypot(x-float(stats['x']),y-float(stats['y']))
            if (order!=int(expected['hash']) or abs(float(stats['planned'])-planned)>.02
                    or delta>=3 or any(guards.values()) or drive<planned*.95-12.):
                raise ValueError((raw,driver,order,expected,guards,delta))
            trips[key]=dict(from_no=start['number'],to_no=item['number'],origin=start['location'],district=start['district'],
               destination=item['label'],before=prev.get(key,''),status=status,hash=str(order),edges=hops,planned_m=planned,
               driven_m=drive,endpoint_m=round(delta,3),approach_to_pin_m=float(expected['pin']),simulation_s=float(stats['time']),
               signals=int(stats['signals']),yields=int(stats['yields']),bars=int(check['bars']),**guards,trace_sha256=sha)
            driver=order=check=None
    if set(trips)!=set(scheduled):raise ValueError('Missing trips')
    rows=sorted(trips.values(),key=lambda x:(x['from_no'],x['to_no']))
    report=dict(version=digest(app/'Contents/MacOS/Seoul'),origins=len(anchors),destinations=len(goals),
                districts=len({r['district']for r in anchors}),arrived=len(rows),previous=dict(Counter(prev.values())),
                longest_m=max(r['planned_m']for r in rows),max_approach_to_pin_m=max(r['approach_to_pin_m']for r in rows),
                max_to_endpoint_m=max(r['endpoint_m']for r in rows),totals={k:round(sum(r[k]for r in rows),2)for k in [
                   'driven_m','planned_m','signals','yields','bars','static_guard','vehicle_guard','walker_guard','red']},
                source=digest(places),logs=hashes,note='Traffic is simulated. Distances include repeated shared segments. The destination is the planned car approach, not the building centre.')
    print({k:v for k,v in report.items()if k not in ('source','logs')})
    write(output/'Replays.csv',rows)
    (output/'Replays.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ('logs','places','source','output','app'):p.add_argument('--'+arg,type=Path,required=True)
    p.add_argument('--label',required=True)
    p.add_argument('--previous')
    validate(**vars(p.parse_args()))

