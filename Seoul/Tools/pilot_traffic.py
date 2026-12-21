"""Rehearse a group of individual Yonsei drives with moving simulated traffic in Unreal.

Uses a built SeoulEditor target or a packaged development app with --app. Null rendering skips visuals, retains collision,
the vehicle controller, time of day, crossing phases, bus service and motor traffic.
"""
from __future__ import annotations

import argparse
from collections import Counter
import csv
import json
import math
from pathlib import Path
import subprocess
import time

from pilot_client import DEFAULT_APP, Places, ROOT, game_args, safe_environment
from pilot_survey import signature, sha


COLUMNS = ('index id result drive time gap peak planned signals yields wall edge x y '
           'path_hash path_links path_match samples max_motors max_people min_gap').split()
CHECKS = 'max_wait speed static_guard vehicle_guard walker_guard bars red grade_samples bus_seen'.split()
COLUMNS.extend(CHECKS)


def assessment(row):
    """Preserve travel completion separately from road safety review."""
    if row['result'] != 'arrived':
        return row['result']
    # Bars, grade samples and buses are exposure counts. Positive numbers
    # mean the drive encountered those features. Require every counter.
    events = ('red','vehicle_guard','walker_guard','static_guard')
    for key in CHECKS:
        v = row.get(key)
        try:
            n = float(v)
        except (ValueError,TypeError):
            raise ValueError(f'Missing safety measurement {key}') from None
        if not math.isfinite(n) or n < 0. or (key not in ('max_wait','speed') and not str(v).isascii()) or (
                key not in ('max_wait','speed') and not str(v).isdigit()):
            raise ValueError(f'Invalid safety measurement {key}')
    reasons = [key for key in events if int(row[key])]
    return '+'.join(reasons) if reasons else 'clean'


def read_series(path, places, cases, hour=None):
    result = {}
    actual_hour = None
    active = -1
    finished = -1
    with path.open(errors='replace') as stream:
        for line in stream:
            if 'PULSE_KST ' in line:
                actual_hour = int(line.split('PULSE_KST ',1)[1].split()[0])
            if 'PILOT_PATH ' in line:
                if hour is not None and actual_hour != hour:
                    raise ValueError(f'Game hour {actual_hour} differs from the requested {hour}')
                n, key, count = line.split('PILOT_PATH ', 1)[1].split()
                if active >= 0:
                    raise ValueError('Started a second route before finishing the first')
                active = int(n)
                plan = places.starts[active]
                path_matches = key==plan['path_hash'] and count==plan['links']
                item = dict(path_hash=key,path_links=count,path_match=int(path_matches),
                            samples=0,max_motors=0,max_people=0,min_gap=1.e6)
            elif 'PILOT_TRAVEL ' in line:
                if active < 0:
                    raise ValueError('Observation without a route')
                record = line.split('PILOT_TRAVEL ', 1)[1].split()
                if len(record) != 12 or not all(math.isfinite(float(r)) for i,r in enumerate(record) if i!=1):
                    raise ValueError('Malformed observation')
                item['samples'] += 1
                item['min_gap'] = min(item['min_gap'],float(record[6]))
                item['max_motors'] = max(item['max_motors'],int(record[-2]))
                item['max_people'] = max(item['max_people'],int(record[-1]))
            elif 'PILOT_CHECKS ' in line:
                if active < 0 or 'bars' in item:
                    raise ValueError('Unmatched safety observations')
                checks = dict(v.split('=',1) for v in line.split('PILOT_CHECKS ',1)[1].split())
                if set(checks) != set(CHECKS) or any(not math.isfinite(float(v)) or float(v)<0. for v in checks.values()):
                    raise ValueError('Malformed safety observations')
                item.update(checks)
            elif 'PILOT_TRIP_END ' in line or 'PILOT_TRIP_FAILED ' in line:
                if 'PILOT_TRIP_END ' in line:
                    n,goal,status,*values = line.split('PILOT_TRIP_END ', 1)[1].split()
                    j = int(n)
                    if goal != '1' or active != j or 'bars' not in item:
                        raise ValueError('Unmatched trip result')
                    data = dict(v.split('=',1) for v in values)
                    if set(data) != set('drive time gap peak planned signals yields wall edge x y'.split()):
                        raise ValueError('Incomplete trip result')
                    if any(not math.isfinite(float(v)) for v in data.values()):
                        raise ValueError('Non-finite trip measurement')
                    item.update(data)
                    if status == 'arrived':
                        if not item['path_match'] or float(data['gap']) > 3.61 or (
                                float(data['drive'])+4.01 < float(data['planned'])*.95):
                            raise ValueError(f'Unverified arrival at {j}')
                else:
                    j = int(line.split('PILOT_TRIP_FAILED ',1)[1].strip())
                    status = 'setup_failed'
                    item = dict(path_match=0)
                if j in result or j!=cases[len(result)]:
                    raise ValueError('Duplicate or out-of-order trip')
                item.update(index=j,id=places.items[j]['id'],result=status)
                result[j] = item
                active = -1
            elif 'PILOT_FLEET_END ' in line:
                finished = int(line.split('PILOT_FLEET_END ', 1)[1].strip())
    if active >= 0 or list(result) != cases or (finished != len(cases) and
            result[cases[-1]]['result'] != 'setup_failed'):
        raise ValueError(f'Unfinished batch in {path}')
    return list(result.values())


def package_id(app):
    bundle = app/'Contents'
    paks = bundle/'UE/Seoul/Content/Paks'
    files = [bundle/'MacOS/Seoul'] + sorted(q for q in paks.iterdir()
                    if q.is_file() and q.suffix in ('.pak','.utoc','.ucas'))
    if len(files)<2:
        raise ValueError('Packaged city data missing')
    return {p.relative_to(bundle).as_posix():sha(p) for p in files}


def run(folder, cases, timeout, hour, profile=False, app=None, offscreen=False):
    places = Places()
    if not cases or sorted(set(cases)) != cases or cases[0] < 0 or cases[-1] >= len(places.items):
        raise ValueError('Provide a sorted list of distinct origin indices')
    if len(cases)>1200 or not 0<=hour<8760:
        raise ValueError('Batch exceeds 1,200 trips or hour is outside the game year')
    folder.mkdir(parents=True,mode=0o700,exist_ok=False)
    render = 'offscreen' if offscreen else 'null'
    args = [v for v in game_args(app or DEFAULT_APP,app is None,render,True,fleet=True)
            if not v.startswith('-SeoulHour=')]
    package = package_id(app) if app else None
    args.extend(['-PilotTraffic','-PilotFleet','-PilotGoal=1',f'-SeoulHour={hour}',
                 '-PilotCases='+'+'.join(map(str,cases)),f'-abslog={folder}/Engine.log'])
    if profile:
        args.append('-PilotCosts')
    inputs = signature()
    log = folder/'Unreal.log'
    (folder/'Cases.json').write_text(json.dumps(cases))
    start = time.monotonic()
    with log.open('xb') as f:
        subprocess.run(args,cwd=ROOT,stdin=subprocess.DEVNULL,env=safe_environment(),
                       stdout=f,stderr=subprocess.STDOUT,check=True,timeout=timeout)
    results = read_series(log,places,cases,hour)
    if signature() != inputs or (package and package_id(app) != package):
        raise ValueError('Source, app or data changed during the traffic tests')
    counts = dict(Counter(v['result'] for v in results))
    attempts = folder/'Traffic.csv'
    with attempts.open('w',newline='') as f:
        writer = csv.DictWriter(f,fieldnames=COLUMNS,lineterminator='\n')
        writer.writeheader()
        writer.writerows(results)
    outcomes = dict(Counter(assessment(row) for row in results))
    info = dict(count=len(results),inputs=inputs,results=counts,assessments=outcomes,seconds=round(time.monotonic()-start,2),
                mode='UE moving traffic, headless, 75 ms steps',hour=hour,sha256=sha(attempts))
    if offscreen:
        info['mode']='UE moving traffic, offscreen, 75 ms steps'
    if package:
        info['package']=package
    (folder/'Run.json').write_text(json.dumps(info,indent=2)+'\n')
    print(f"{len(cases)} traffic tests in {info['seconds']}s",outcomes,flush=True)
    return outcomes.get('clean',0)==len(cases)


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument('--group',help='Catalog category, e.g. rail, dong, district')
    group.add_argument('--cases',type=Path,help='Whitespace-separated origin indices')
    group.add_argument('--indices',nargs='+',type=int)
    p.add_argument('--hour',type=int,default=3056)
    p.add_argument('--app',type=Path,help='Test this packaged Seoul.app instead of the editor')
    p.add_argument('--offscreen',action='store_true',help='Use Metal with no visible window')
    p.add_argument('--profile',action='store_true',help='Measure per-phase CPU time in Unreal')
    p.add_argument('--timeout',type=int,default=86400)
    a = p.parse_args()
    selected = (list(map(int,a.cases.read_text().split())) if a.cases else a.indices if a.indices else
                [i for i,row in enumerate(Places().items) if row['type']==a.group])
    raise SystemExit(0 if run(a.folder.resolve(),selected,a.timeout,a.hour,a.profile,a.app.resolve() if a.app else None,a.offscreen) else 1)
