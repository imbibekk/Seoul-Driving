"""Match the 127 street checks to native Unreal routes and verify published traffic runs.

Build Tests/route_geometry.cpp with -I Source/Seoul/Public -std=c++20 -O2 -lz.
Use plan with this executable, then run pilot_traffic.py on the sorted case files.
The vehicle start may be partway along the first link. The association records
a link on a route, without claiming the vehicle crossed the original overlap.
"""
from pathlib import Path
import argparse
import csv
import json
import subprocess
from collections import defaultdict, Counter
from pilot_client import DATA, ROOT
from pilot_survey import sha, signature
from pilot_traffic import assessment, package_id


def rows(path):
    with path.open(encoding='utf-8-sig',newline='') as f:
        return list(csv.DictReader(f))


def write(path,items):
    path.parent.mkdir(exist_ok=True,parents=True)
    with path.open('w',encoding='utf-8-sig',newline='') as f:
        dest=csv.DictWriter(f,list(items[0]))
        dest.writeheader()
        dest.writerows(items)


def safe(s):
    return "'"+s if s.startswith(('=','+','-','@')) else s


def load(file):
    return json.loads(file.read_bytes())


def plan(destination,probe,workers):
    destination.mkdir(exist_ok=True,parents=True)
    sites=rows(DATA/'YonseiReviewQueue.csv')
    starts=rows(DATA/'Starts.csv')
    origins=rows(DATA/'Origins.csv')
    indices={r['id']:i for i,r in enumerate(origins)}
    direct={indices[s['origin_id']] for s in sites}
    links=defaultdict(set)
    for n,s in enumerate(sites,1):
        for k in s['matched_edges'].split('|'):
            links[int(k)].add(n)
    by_site=defaultdict(set)
    by_origin=defaultdict(set)
    lines=set()
    with (destination/'NativePaths.txt').open('wb') as f:
        subprocess.run([probe.resolve()],input=(' '.join(map(str,sorted(links)))+'\n').encode(),
                       stdout=f,check=True,cwd=ROOT)
    with (destination/'NativePaths.txt').open() as f:
        for s in f:
            v=s.split()
            if v[0]=='L':lines.add(int(v[1]))
            if v[0]!='R':continue
            i=int(v[1])
            assert starts[i]['path_hash']==v[2] and starts[i]['id']==origins[i]['id']
            assert i not in by_origin
            for link in map(int,v[3:]):
                for n in links[link]:
                    by_site[n].add(i)
                    by_origin[i].add(n)
    assert lines==set(links) and len(by_origin)==234 and len(direct)==97
    for n,s in enumerate(sites,1):
        assert len(by_site[n])==int(s['matching_starts']) and indices[s['origin_id']] in by_site[n]
    assert len(sites)==127 and len({s['district'] for s in sites})==25
    controls={indices['start-palace']}|{indices['landmark-'+str(j)] for j in range(25)}
    assert len(controls)==26 and not controls.intersection(by_origin)
    selected=sorted(set(by_origin)|controls)
    checks=[]
    for i in selected:
        point=origins[i]
        checks.append(dict(index=i,id=point['id'],name=safe(point['name']),district=point['district'],
                      kind=point['type'],reason='selected' if i in direct else 'control' if i in controls else 'shared link',
                      street_checks='|'.join(map(str,sorted(by_origin[i]))),path_hash=starts[i]['path_hash'],
                      path_links=starts[i]['links'],route_m=starts[i]['route_m']))
    write(destination/'Departures.csv',checks)
    assert 1<=workers<=12
    # Balance by planned length, retaining a stable, sorted order in each worker.
    distances=[0.]*workers
    groups=[[] for _ in distances]
    for i in sorted(selected,key=lambda i:-float(starts[i]['route_m'])):
        m=distances.index(min(distances))
        groups[m].append(i)
        distances[m]+=float(starts[i]['route_m'])
    for j,group in enumerate(groups):
        (destination/f'Cases{j}.txt').write_text(' '.join(map(str,sorted(group)))+'\n')
    print('Verified',len(links),'directed links for',len(sites),'checks and',len(selected),
          'starts with',len({c['path_hash'] for c in checks}),'distinct link sequences.')
    print('Cases',list(map(len,groups)),'km',[round(t/1000) for t in distances])


def verified(folders, hour, roster, inputs=None, bundle=None):
    verified={}
    for d in folders:
        report=load(d/'Run.json')
        traffic=d/'Traffic.csv'
        assert report['sha256']==sha(traffic) and report['hour']==hour
        if inputs is not None:assert report['inputs']==inputs,('Source or city data changed',d)
        if bundle is not None:assert report['package']==bundle,('Game binary or city data changed',d)
        results=rows(traffic)
        assert len(results)==report['count'] and [int(r['index']) for r in results]==load(d/'Cases.json')
        for r in results:
            j=int(r['index'])
            assert j in roster and j not in verified
            assert all(roster[j][s]==r[s] for s in ('id','path_hash','path_links'))
            assert r['path_match']=='1' and assessment(r)=='clean',(d,j,assessment(r))
            assert float(r['gap'])<3.61 and int(r['samples'])>0 and float(r['max_wait'])<225.
            verified[j]=r
    assert set(verified)==set(roster),(len(verified),len(roster))
    return verified


def report(source,destination,app,baseline):
    roster={int(r['index']):r for r in rows(source/'Departures.csv')}
    assert len(roster)==260
    chosen={j:r for j,r in roster.items() if r['reason']=='selected'}
    assert len(chosen)==97
    inputs=signature()
    package=package_id(app) if app else None
    result=dict(mode='Packaged Unreal' if package else 'Unreal Editor game',package=package,
                geometry=sha(DATA/'StreetFits.json'),evidence=sha(DATA/'StreetEvidence.json'),
                departures=sha(source/'Departures.csv'),sessions=[])
    if baseline:
        previous=verified(sorted(baseline.glob('Before[01]')),3056,chosen)
        write(destination/'Selected before.csv',[previous[i] for i in sorted(previous)])
    for hour in (3056,3066):
        folders=sorted(source.glob(str(hour)+'-*'))
        drives=verified(folders,hour,roster,inputs,package)
        name=f'{hour%24:02d}00'
        output=destination/('Drives '+name+'.csv')
        write(output,[drives[i] for i in sorted(drives)])
        stats=dict(hour=hour,starts=len(drives),link_sequences=len({r['path_hash'] for r in drives.values()}),
                   selected=len(chosen),districts=len({r['district'] for r in roster.values() if r['reason']=='control'}),
                   distance_km=round(sum(float(r['drive']) for r in drives.values())/1000,2),
                   max_wait_s=max(float(r['max_wait']) for r in drives.values()),
                   max_distance_to_target_m=max(float(r['gap']) for r in drives.values()),
                   max_deviation_m=max(float(r['peak']) for r in drives.values()),
                   hash=sha(output),counts={key:sum(int(r[key]) for r in drives.values())
                         for key in ('static_guard','vehicle_guard','walker_guard','red','bars','grade_samples','bus_seen')})
        result['sessions'].append(stats)
        assert stats['districts']==25
        if hour==3056:
            write(destination/'UnrealDrives.csv',[drives[j] for j in sorted(drives) if roster[j]['reason']=='control'])
        print(name,stats)
    write(destination/'Departures.csv',list(roster.values()))
    (destination/'Drive verification.json').write_text(json.dumps(result,indent=2)+'\n')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    modes=parser.add_subparsers(dest='mode',required=True)
    p=modes.add_parser('plan')
    p.add_argument('destination',type=Path)
    p.add_argument('probe',type=Path)
    p.add_argument('--workers',type=int,default=3)
    r=modes.add_parser('report')
    r.add_argument('source',type=Path)
    r.add_argument('destination',type=Path)
    r.add_argument('--app',type=Path)
    r.add_argument('--baseline',type=Path)
    a=vars(parser.parse_args())
    (plan if a.pop('mode')=='plan' else report)(**a)
