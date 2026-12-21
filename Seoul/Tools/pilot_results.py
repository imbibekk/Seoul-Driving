"""Join complete Unreal drive records to their exact routes. Reject partial, stale or mixed runs.

Use --survey for a final partition of all static drives and --traffic for independent
traffic exercises in chronological order. Repeated traffic attempts remain distinct.
Use --verify on the portable copy. No game, third-party modules or network required.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
import statistics
import pilot_events
from pilot_controls import check_parts, validate_summary, verify_markings

from pilot_client import DATA, Places
from pilot_records import lane_rows, verify_lanes, verify_samples
from pilot_survey import FIELDS, sha, signature
from pilot_traffic import CHECKS, COLUMNS, assessment


def fail(msg):
    raise ValueError(msg)


def rows(path):
    with path.open(encoding='utf-8-sig', newline='') as f:
        yield from csv.DictReader(f)


def save(path, records, keys=None):
    with path.open('w', encoding='utf-8-sig', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=keys or list(records[0]), lineterminator='\n')
        writer.writeheader()
        writer.writerows(records)


def load(path):
    return json.loads(path.read_bytes())


def load_runs(dirs, inputs, traffic=False):
    for p in dirs:
        info = load(p/'Run.json')
        if info['inputs'] != inputs:
            diff = [k for k in set(inputs) | set(info['inputs']) if inputs.get(k) != info['inputs'].get(k)]
            fail(f'{p} was recorded on different build inputs {diff[:4]}')
        file = p/('Traffic.csv' if traffic else 'Attempts.csv')
        if sha(file) != info['sha256' if traffic else 'attempts_sha256']:
            fail(f'Changed trip data in {p}')
        actual = list(rows(file))
        expected = (load(p/'Cases.json') if traffic else
                    info['cases'] or list(range(info['start'], info['end'], info['stride'])))
        if (len(actual) != info['count'] or [int(r['index']) for r in actual] != expected
                or dict(Counter(r['result'] for r in actual)) != info['results']):
            fail(f'Missing, reordered or unreported attempts in {p}')
        if not traffic and info['path_mismatches']:
            fail(f'Unexpected road sequence in {p}')
        if not traffic:
            observations=p/'Interventions.json'
            hits=load(observations)
            counts={r['index']:int(r['interventions']) for r in actual if int(r['interventions'])}
            if (sha(observations)!=info.get('guard_sha256') or set(hits)!=counts.keys()
                    or any(not 0<len(v)<=counts[k] for k,v in hits.items())
                    or len(hits)!=info['guard_origins'] or sum(counts.values())!=info['guard_frames']):
                fail(f'Incomplete collision coverage in {p}')
        for r in actual:
            if traffic:
                r['hour'] = str(info['hour'])
            yield r


def digest_routes(places):
    # Replay the directed sequence from the independent, human-readable export.
    # Each edge points to its next directed edge, all the way to the main gate.
    meta = load(DATA/'Comparison.json')
    if sha(DATA/'Evidence.csv') != meta['sha256']:
        fail('Changed evidence')
    from pilot_measured_records import verified
    fitted=verified(DATA)
    revised={int(k):v for k,v in load(DATA/'Alignment.json').get('measured',{}).items()}
    if any(k not in fitted or not 2.5<gap<=14.2 for k,gap in revised.items()):
        fail('Unverified measured road')
    successor, use, matched, lengths, ways = {}, {}, set(), {}, {}
    for e in rows(DATA/'Evidence.csv'):
        k = int(e['edge'])
        if k in revised:
            a=[float(e['start_x']),float(e['start_y'])]
            b=[float(e['end_x']),float(e['end_y'])]
            if (not abs(float(e['osm_max_m'])-revised[k])<.001 or
                    any(int(e['osm_way']) not in p['ways'] or min(math.dist(a,p['after']),math.dist(b,p['after']))>.008
                        for p in fitted[k])):
                fail('Changed surveyed road endpoints')
        if k in successor or not 0 <= float(e['osm_max_m']) <= (14.2 if k in revised else 2.501):
            fail(f'Invalid map record {k}')
        successor[k], use[k], ways[k] = int(e['next']), int(e['uses']), e['osm_way']
        lengths[k] = math.hypot(float(e['start_x'])-float(e['end_x']), float(e['start_y'])-float(e['end_y']))
        if e['its_link']:
            matched.add(k)
    if len(successor) != meta['edges'] or len(matched) != meta['its_edges']:
        fail('Incomplete map comparison')
    destination = int(places.starts[1]['edge'])
    if successor[destination] != -1 or {k for k,v in successor.items() if v<0} != {destination}:
        fail('Unverified destination')
    counts, reach, official = {}, {}, {}
    for k in successor:
        path = []
        while k >= 0 and k not in counts:
            path.append(k)
            k = successor[k]
            if len(path) > 30000:
                fail('Cycle in road sequence')
        n, length, verified = counts.get(k,0), reach.get(k,0.), official.get(k,0.)
        for e in reversed(path):
            n += 1
            length += lengths[e]
            if e in matched:
                verified += lengths[e]
            counts[e], reach[e], official[e] = n, length, verified
    arrivals = defaultdict(int)
    for a in places.starts:
        k = int(a['edge'])
        if a['way'] != ways[k] or int(a['links']) != counts[k]:
            fail(f'Stale start anchor at {a["id"]}')
        arrivals[k] += 1
    for k in sorted(counts, key=counts.get, reverse=True):
        if arrivals[k] != use[k]:
            fail(f'Route use count mismatch at {k}')
        arrivals[successor[k]] += arrivals[k]
    # The game's FNV-1a variant takes one directed edge ID per step.
    for k, expected in {(int(a['edge']), int(a['path_hash'])) for a in places.starts}:
        edge = k
        code = 14695981039346656037
        while edge >= 0:
            code = ((code ^ edge)*1099511628211) & 0xffffffffffffffff
            edge = successor[edge]
        if code != expected:
            fail(f'Ordered route digest mismatch at {k}')
    return {k: round(100*official[k]/max(.01, reach[k]),1) for k in counts}


def finite(r, names, index):
    for k in names:
        if not math.isfinite(float(r[k])):
            fail(f'Invalid {k} at {index}')


def identify(r, places):
    i = int(r['index'])
    if not 0 <= i < len(places.items):
        fail(f'Bad start {i}')
    pin, plan = places.items[i], places.starts[i]
    if r['id'] != pin['id'] or r['id'] != plan['id']:
        fail(f'Bad ID for {i}')
    if r['result'] != 'setup_failed' and (
            r['path_match'] != '1' or r['path_hash'] != plan['path_hash'] or r['path_links'] != plan['links']):
        fail(f'Different road sequence at {i}')
    return i, pin, plan


def summarize(places, static, moving, coverage):
    bytype, bydistrict = defaultdict(list), defaultdict(list)
    exercised = defaultdict(list)
    gate = places.starts[1]
    for r in moving:
        i, pin, plan = identify(r, places)
        if not 0<=int(r['hour'])<8760:
            fail(f'Unknown time for {i}')
        if r['result'] != 'setup_failed':
            finite(r, [k for k in COLUMNS if k not in ('id','result')], i)
            if int(r['red']) > int(r['bars']) or int(r['samples']) < 1:
                fail(f'Incomplete traffic samples at {i}')
        if r['result'] == 'arrived':
            finish = math.hypot(float(r['x'])-float(gate['x']),float(r['y'])-float(gate['y']))
            if finish > 3.61 or abs(finish-float(r['gap']))>.02 or float(r['drive'])+4.01<float(r['planned'])*.95:
                fail(f'Traffic arrival inconsistent at {i}')
        if r.get('assessment',assessment(r))!=assessment(r):
            fail(f'Unexpected verdict at {i}')
        r['assessment']=assessment(r)
        exercised[i].append(r)
    def aggregate(group):
        gaps = [float(r['start_gap_m']) for r in group]
        return dict(total=len(group),arrived=sum(r['result']=='arrived' for r in group),
                    already_here=sum(r['result']=='local' for r in group),
                    proxies=sum(int(r['outside']) for r in group),
                    starts_over_150m=sum(v>150. for v in gaps),
                    start_median_m=round(statistics.median(gaps),2),
                    start_p95_m=sorted(gaps)[math.ceil(len(gaps)*.95)-1],
                    start_max_m=max(gaps),driven_km=round(sum(float(r['driven']) for r in group)/1000.,3),
                    max_lane_error_m=max(float(r['peak_error']) for r in group),
                    max_end_error_m=max(float(r['end_gap']) for r in group),
                    guard_origins=sum(int(r['interventions'])>0 for r in group),
                    guard_frames=sum(int(r['interventions']) for r in group),
                    lane_review=sum(int(r['lane_review']) for r in group),
                    traffic_tested=sum(int(r['traffic_attempts'])>0 for r in group),
                    traffic_arrived=sum(int(r['traffic_arrived'])>0 for r in group),
                    traffic_clean=sum(int(r['traffic_clean'])>0 for r in group),
                    traffic_latest_clean=sum(r['latest_assessment']=='clean' for r in group),
                    traffic_latest_arrived=sum(r['traffic_latest']=='arrived' for r in group))
    result = []
    if len(places.items) != len(static):
        fail('Missing origins')
    for j, r in enumerate(static):
        i, pin, plan = identify(r, places)
        if i!=j:
            fail(f'Survey has a duplicate, gap or ordering problem at {j}')
        finite(r, [k for k in FIELDS if k!='result'],i)
        finish = math.hypot(float(r['x'])-float(gate['x']),float(r['y'])-float(gate['y']))
        approach = math.hypot(float(pin['x'])-float(plan['x']),float(pin['y'])-float(plan['y']))
        if abs(approach-float(plan['gap']))>.02:
            fail(f'Starting gap mismatch at {i}')
        if r['result'] == 'local':
            if pin['id'] != 'start-yonsei' or finish>.02 or float(r['driven'])!=0.:
                fail(f'Unexpected zero-length journey {i}')
        elif r['result'] == 'arrived':
            if (finish>3.61 or abs(finish-float(r['end_gap']))>.01
                    or float(r['driven'])+4.01 < .95*float(r['planned'])
                    or abs(float(r['progress'])-float(r['planned']))>2.51
                    or float(r['seconds'])<=0.):
                fail(f'Arrival without full travel at {i}')
        else:
            fail(f'Unresolved drive at {i}')
        if int(r['interventions'])<0:
            fail(f'Invalid collision count at {i}')
        if int(r['lane_review'])!=int(float(r['peak_error'])>2.):
            fail(f'Incomplete drift report at {i}')
        active = exercised.get(i,[])
        base = dict(id=pin['id'],index=r['index'],type=pin['type'],name=pin['name'],line=pin['line'],district=pin['district'],
                    outside=pin['outside'],lat=pin['lat'],lon=pin['lon'],start_edge=plan['edge'],start_way=plan['way'],
                    start_gap_m=plan['gap'],start_x=plan['x'],start_y=plan['y'],
                    its_edge_length_pct=coverage[int(plan['edge'])])
        base.update({k:r[k] for k in (*FIELDS[1:],'cause','lane_review','interventions','path_hash','path_links','path_match')})
        base.update(traffic_attempts=len(active),traffic_arrived=sum(t['result']=='arrived' for t in active),
                    traffic_clean=sum(t['assessment']=='clean' for t in active),
                    latest_assessment=active[-1]['assessment'] if active else '',
                    traffic_latest=active[-1]['result'] if active else '')
        result.append(base)
        bytype[pin['type']].append(base)
        bydistrict[pin['district']].append(base)
    summary = dict(static_world=aggregate(result),by_type={k:aggregate(v) for k,v in bytype.items()},
                   by_district={k:aggregate(v) for k,v in bydistrict.items()},
                   traffic=dict(attempts=len(moving),unique=len(exercised),
                                results=dict(Counter(r['result'] for r in moving)),
                                assessments=dict(Counter(r['assessment'] for r in moving)),
                                by_hour={str(h):dict(Counter(r['assessment'] for r in moving if int(r['hour'])==h))
                                         for h in sorted({int(r['hour']) for r in moving})},
                                kilometres=round(sum(float(r['drive'] or 0) for r in moving)/1000.,3),
                                stops=sum(int(r['signals'] or 0) for r in moving),
                                yields=sum(int(r['yields'] or 0) for r in moving),
                                checks={k:sum(int(r[k] or 0) for r in moving)
                                        for k in ('bars','red','static_guard','vehicle_guard','walker_guard','bus_seen')}),
                   sources=load(DATA/'Comparison.json'))
    return result, summary


def build(out, surveys, traffic, verify):
    places = Places()
    current = signature()
    if verify:
        report = load(out/'Report.json')
        if report['inputs'] != current:
            fail('Local data or code differs from the tested version')
        for file in ('Drives.csv','Traffic.csv'):
            if sha(out/file)!=report['sha256'][file]:
                fail(f'Changed {file}')
        runs = list(rows(out/'Drives.csv'))
        tests = list(rows(out/'Traffic.csv'))
        pilot_events.check_archive(out,report,tests)
    else:
        if not surveys:
            fail('Provide final Unreal survey folders')
        runs = sorted(load_runs(surveys,current),key=lambda r:int(r['index']))
        tests = list(load_runs(traffic,current,True))
    coverage = digest_routes(places)
    records, summary = summarize(places,runs,tests,coverage)
    if (DATA/'Turnbacks.json').exists():
        from pilot_turn_records import comparisons
        _,summary['turnarounds']=comparisons(DATA,places.starts,current)
    if verify:
        for r,s in zip(runs,records):
            if r!={k:str(v) for k,v in s.items()}:
                fail(f'Values inconsistent in {r["id"]}')
        from pilot_span_records import verify_spans
        verify_spans(DATA,current)
        from pilot_lot_records import verified as verify_footprints
        verify_footprints(DATA,current)
        if (DATA/'LaneEnds.json').exists():
            from pilot_gate_records import verify_gates,bar_methods
            bar_methods(DATA,current)
            from pilot_walk_clocks import verify as check_walk_clocks
            check_walk_clocks(DATA,current)
            verify_gates(DATA,DATA.parents[1]/'Content/Metro')
        from pilot_pocket_records import verify as check_pockets
        check_pockets(DATA,current)
        if 'Content/Metro/PilotSplits.bin' in current:
            from pilot_split_records import verify as check_splits
            check_splits(DATA,current)
        if 'Content/Metro/PilotCurbs.bin' in current or (DATA/'CurbProfiles.json').exists():
            from pilot_curb_records import verify as check_curbs
            from pilot_stop_records import verify as check_stops
            if not check_curbs(DATA,current) or not check_stops(DATA,current):
                raise ValueError('Missing measured lanes or stop profiles')
        if 'Content/Metro/PilotCoaches.bin' in current or (DATA/'BusAlignment.json').exists():
            from pilot_bus_records import verify as check_departures
            check_departures(DATA,current)
        lanes=verify_lanes(DATA,summary['sources'],current)
        if sum(1 for _ in lane_rows(DATA,lanes))!=lanes['segments']:
            fail('Lane coverage mismatch')
        if (out/'Positions.json').exists() or (out/'Levels.json').exists() or out.resolve()==DATA.resolve():
            positions,_=verify_samples(DATA,out,report,summary['sources'],deep=True)
            if (DATA/'Spans.json').exists():
                from pilot_span_records import verify_passes
                verify_passes(DATA,out,positions)
            from pilot_layer_records import verify as verify_layers
            from pilot_deck_records import matches,route_geometry
            from pilot_surface_records import verify as verify_surface
            crossings=list(matches(DATA,verify_layers(DATA,current),route_geometry(DATA)))
            verify_surface(DATA,out,crossings,positions,report)
            if (out/'Movements.json').exists() or out.resolve()==DATA.resolve():
                check_parts(out,validate_summary(DATA,out,positions),places.starts)
                verify_markings(DATA,current,DATA.parents[1]/'Content/Metro/PilotArrows.bin')
                if (out/'StreetChecks.json').exists() or out.resolve()==DATA.resolve():
                    from pilot_street_records import Checks
                    Checks(DATA,out,places.starts,current,full=True)
        if report['summary']!=summary:
            fail('Summary mismatch')
    else:
        out.mkdir(parents=True,exist_ok=True)
        save(out/'Drives.csv',records)
        save(out/'Traffic.csv',tests,['hour',*COLUMNS,'assessment'])
        save(out/'Events.csv',pilot_events.extract(traffic,tests),pilot_events.FIELDS)
        report = dict(inputs=current,summary=summary,sha256={n:sha(out/n) for n in ('Drives.csv','Traffic.csv','Events.csv')})
        if (out/'Positions.json').exists():
            from pilot_surface_records import INDEX
            report['sha256'][INDEX]=sha(out/INDEX)
        (out/'Report.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
    print(json.dumps(summary['static_world']))
    print(json.dumps(summary['traffic']))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,default=DATA)
    p.add_argument('--survey',nargs='+',type=Path,default=[])
    p.add_argument('--traffic',nargs='+',type=Path,default=[])
    p.add_argument('--verify',action='store_true')
    a=p.parse_args()
    build(a.out,a.survey,a.traffic,a.verify)
