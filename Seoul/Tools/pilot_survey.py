"""Drive a half-open range of catalog origins in Unreal, preserving evidence for each attempt."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import time
import struct

from pilot_client import ROOT, DATA, Places, DEFAULT_APP, game_args, safe_environment

FIELDS = 'index result edge previous way x y z heading progress planned driven peak_error end_gap peak_rise seams seconds tiles'.split()


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1024*1024),b''):
            h.update(chunk)
    return h.hexdigest()


def signature():
    files = [ROOT/'Content/Metro'/file for file in ['lanes.bin', 'Connections.bin', 'PilotLinks.bin', 'PilotSurfaces.bin', 'PilotRamps.bin', 'PilotWidths.bin', 'PilotCrossings.bin', 'GradedRoads.bin', 'Survey/Corrections.bin', 'world.bin', 'PilotSpeeds.bin', 'PilotStarts.bin', 'PilotRules.bin', 'PilotTraffic.bin', 'PilotFootprints.bin', 'PilotBoundary.bin', 'PilotPlatforms.bin', 'PilotAccess.bin', 'PilotMemorial.bin', 'PilotBore.bin', 'PilotDecks.bin', 'PilotLayers.bin', 'PilotOpenings.bin', 'PilotGrades.bin', 'PilotPassages.bin', 'PilotLanes.bin', 'PilotAlignment.bin', 'PilotMeasured.bin', 'PilotArrows.bin', 'PilotApproaches.bin', 'PilotForks.bin', 'PilotStripes.bin']]
    # Road evidence revision 2. Mixed copies are not valid proofs:
    # a runtime overlay must always travel with its source ledger.
    files.extend(ROOT/'Content/Metro'/f for f in ('PilotBars.bin','PilotCrossbars.bin','PilotPockets.bin','PilotSpans.bin',
                 'PilotCoaches.bin','PilotCurbs.bin','PilotStops.bin','PilotSplits.bin','PilotCurves.bin','PilotUicheon.bin',
                 'PilotShared.bin','PilotBanks.bin','PilotVaults.bin','PilotJoins.bin','PilotJoinTiles.bin'))
    files.extend(DATA/f for f in ('Channels.json','BridgePairs.json','NarrowStreets.json','Restriping.json',
                 'StreetAlignment.json','Measured.json','Curves.json','MarginVeto.json','LeftTurns.json','LaneEnds.json','Turnbacks.json',
                 'TurnComparison.csv','BarMethods.csv','StopLines.csv','StopLines.json','BarCheck.csv','LaneSplits.json',
                 'Decks.csv','DeckDirections.csv','NationalBridges.json','CurrentLines.csv','ContinuityVeto.json','Tangents.json','Clearance.json'))
    files.extend((DATA/'CrosswalkHolds.json',DATA/'WalkClocks.json',DATA/'CoveredAccess.json',DATA/'Canopies.json',
                  DATA/'SharedPassages.json',DATA/'RoofCrossings.json',DATA/'RampJoins.json',DATA/'ReviewedDepartures.txt',ROOT/'Content/Metro/PilotWalkSites.bin',
                  ROOT/'Content/Metro/PilotWalkLinks.bin',
                  DATA.parent/'Footways/CrossingAssignments.csv',DATA.parent/'Footways/CrossingDecisions.csv'))
    missing=[str(f.relative_to(ROOT)) for f in files if not f.is_file()]
    if missing:
        raise ValueError('Incomplete Seoul road evidence revision 2. Missing '+', '.join(missing))
    files += [DATA/'Origins.csv', DATA/'Starts.csv'] + sorted((ROOT/'Source/Seoul').glob('**/*.*'))
    inputs = {str(p.relative_to(ROOT)):sha(p) for p in files if p.is_file() and not p.name.startswith('.')}
    # Include the collision tiles, furniture, bridge geometry, traffic demand
    # and all other runtime layers. Do not rely on file mtimes or per-run paths.
    packed = hashlib.sha256()
    for f in sorted((ROOT/'Content/Metro').rglob('*')):
        if f.name.startswith('.') or not f.is_file():
            continue
        key = str(f.relative_to(ROOT))
        packed.update(key.encode('utf-8')+b'\0')
        packed.update(bytes.fromhex(inputs[key] if key in inputs else sha(f)))
    inputs['Content/Metro (all runtime layers)'] = packed.hexdigest()
    return inputs


def read_log(log):
    attempts = {}
    tracks, routes, interventions = {}, {}, {}
    done = None
    with log.open(encoding='utf-8', errors='replace') as f:
        for line in f:
            if 'PILOT_ROW ' in line:
                values = line.split('PILOT_ROW ', 1)[1].split()
                if len(values) != len(FIELDS):
                    raise ValueError(f'Incomplete row in {log}')
                data = dict(zip(FIELDS, values))
                j = int(data['index'])
                if j in attempts:
                    raise ValueError(f'Duplicate drive {j}')
                attempts[j] = data
                data['contacts'] = []
            elif 'PILOT_INTERVENTION ' in line:
                values=line.split('PILOT_INTERVENTION ',1)[1].split()
                if len(values)!=11:
                    raise ValueError('Malformed collision observation')
                interventions.setdefault(int(values[0]),[]).append(values[1:])
            elif 'PILOT_INTERVENTIONS ' in line:
                index,count=map(int,line.split('PILOT_INTERVENTIONS ',1)[1].split())
                if index not in attempts or count<0 or 'interventions' in attempts[index]:
                    raise ValueError('Unmatched guard count')
                attempts[index]['interventions']=count
            elif 'PILOT_PATH ' in line:
                index, signature, size = line.split('PILOT_PATH ', 1)[1].split()
                if int(index) in routes:
                    raise ValueError(f'Duplicate path {index}')
                routes[int(index)] = (signature, size)
            elif 'PILOT_DRIFT ' in line:
                values = line.split('PILOT_DRIFT ', 1)[1].split()
                if len(values) != 6 or int(values[0]) not in attempts:
                    raise ValueError('Incomplete or unmatched drift event')
                attempts[int(values[0])]['drift'] = values[1:]
            elif 'PILOT_CONTACT ' in line:
                values = line.split('PILOT_CONTACT ', 1)[1].split()
                attempts[int(values[0])]['contacts'].append(values[1:])
            elif 'PILOT_POINT ' in line:
                values = line.split('PILOT_POINT ', 1)[1].split()
                tracks.setdefault(int(values[0]), []).append(values[1:])
            elif 'PILOT_END ' in line:
                done = int(line.split('PILOT_END ', 1)[1].split()[0])
    if done != len(attempts):
        raise ValueError(f'Incomplete survey {log}')
    if set(interventions)-attempts.keys():
        raise ValueError('Unexpected collision observation')
    for j,rec in attempts.items():
        hits=interventions.get(j,[])
        if ('interventions' not in rec or rec['interventions']<len(hits)
                or bool(rec['interventions'])!=bool(hits)):
            raise ValueError(f'Incomplete collision checks at {j}')
        rec['guard_sites']=hits
    for j, (key, size) in routes.items():
        attempts[j].update(path_hash=key, path_links=size)
    return attempts, tracks


def cause(r):
    if r['result'] not in ('blocked', 'spawn'):
        return r['result']
    hits = r['contacts']
    if len(hits) != 3:
        return 'unknown'
    if abs(float(r['z'])-float(hits[1][3])) > .85:
        return 'grade'
    if any('bbox=0' in h and 'why=boundary' in h for h in hits):
        return 'boundary'
    if any('pier=1' in h for h in hits):
        return 'rack_or_post'
    if 'island=1' in hits[1]:
        return 'island'
    for h in hits:
        if 'clear=0' in h:
            return next((v[4:] for v in h if v.startswith('why=')), 'unknown')
    return 'unknown'


def run(start, end, output, app, editor, trace=False, stride=1, timeout=10800, cases=None, samples=False):
    places = Places()
    if not (0 <= start < end <= len(places.items) and 1 <= stride <= len(places.items)):
        raise ValueError('Invalid survey range')
    args = game_args(app, editor, 'null' if editor else 'offscreen', True)
    args += ['-PilotAudit', f'-PilotFrom={start}', f'-PilotTo={end}', f'-PilotStride={stride}']
    expected = range(start, end, stride)
    if cases is not None:
        if (stride != 1 or not cases or sorted(set(cases)) != cases or
                any(type(v) is not int or v not in expected for v in cases)):
            raise ValueError("Cases must be increasing, unique and within the survey interval")
        expected = cases
        args += ['-PilotCases=' + '+'.join(map(str, cases))]
    if trace:
        args += ['-PilotTrace']
    if samples:
        args += ['-PilotSamples']
    args.append(f'-abslog={output.resolve()}/Engine.log')
    # Leave room for editor flags and normalized paths in Unreal's 16K buffer.
    if sum(len(a.encode('utf-8')) + 3 for a in args) >= 15500:
        raise ValueError('Split explicit case lists into smaller groups or use --first/--end')
    output.mkdir(mode=0o700, exist_ok=True, parents=True)
    from pilot_covered import proof
    proof()
    from pilot_canopies import proof as canopy_proof
    canopy_proof()
    from pilot_shared_passages import proof as shared_proof
    shared_proof()
    from pilot_rooftops import proof as roof_proof
    roof_proof()
    saved = signature()
    log = output/'Unreal.log'
    t = time.monotonic()
    with log.open('xb') as f:
        subprocess.run(args, cwd=ROOT, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT,
                       env=safe_environment(), check=True, timeout=timeout)
    attempts, tracks = read_log(log)
    if set(attempts) != set(expected):
        raise RuntimeError('Missing or unexpected drive indices')
    if signature() != saved:
        raise RuntimeError('Inputs changed during the survey. Run this range again.')
    plans = list(csv.DictReader((DATA/'Starts.csv').open()))
    outcomes = {}
    divergent = []
    review = 0
    with (output/'Attempts.csv').open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=['id', *FIELDS, 'cause', 'lane_review', 'interventions', 'path_hash', 'path_links', 'path_match'], extrasaction='ignore', lineterminator='\n')
        writer.writeheader()
        for j, r in attempts.items():
            r.update(id=places.items[j]['id'], cause=cause(r))
            r['lane_review'] = int(float(r['peak_error']) > 2.0)
            if r['id'] != plans[j]['id']:
                raise ValueError(f'Unexpected origin ID at {j}')
            r['path_match'] = int(r.get('path_hash') == plans[j]['path_hash'] and
                                  r.get('path_links') == plans[j]['links'])
            if not r['path_match'] and r['result'] != 'spawn':
                divergent.append(j)
            review += r['lane_review']
            outcomes[r['result']] = outcomes.get(r['result'], 0)+1
            if r['result'] == 'arrived' and (float(r['end_gap']) > 3.61 or float(r['driven'])+4.01 < .95*float(r['planned'])):
                raise RuntimeError(f'Inconsistent arrival {j}')
            writer.writerow(r)
    with (output/'Contacts.json').open('w') as f:
        json.dump({k: v['contacts'] for k, v in attempts.items() if v['contacts']}, f)
    with (output/'Drift.json').open('w') as f:
        json.dump({k: v['drift'] for k, v in attempts.items() if 'drift' in v}, f)
    if trace:
        with (output/'Tracks.csv').open('w', newline='') as f:
            writer = csv.writer(f, lineterminator='\n')
            writer.writerow('index metres east south height mps edge error'.split())
            for j, rows in tracks.items():
                writer.writerows([j, *r] for r in rows)
    sites={k:v['guard_sites'] for k,v in attempts.items() if v['guard_sites']}
    (output/'Interventions.json').write_text(json.dumps(sites,indent=1)+'\n')
    report = dict(guard_origins=len(sites),guard_frames=sum(r['interventions'] for r in attempts.values()),
                  guard_sha256=sha(output/'Interventions.json'),path_mismatches=divergent, start=start, cases=cases, end=end, stride=stride, seconds=round(time.monotonic()-t, 2), count=len(attempts),
                  results=outcomes, lane_review=review, inputs=saved, mode='UE static world, continuous car, no moving traffic',
                  editor=editor, trace=trace, attempts_sha256=sha(output/'Attempts.csv'))
    if samples:
        path = output/'Vehicle.bin'
        with path.open('rb') as f:
            if f.read(8) != struct.pack('<II',0x31435053,24):
                raise ValueError('Unknown position record')
        marker = [line.split('PILOT_SAMPLES ')[-1].split() for line in log.open(errors='replace') if 'PILOT_SAMPLES ' in line]
        if len(marker)!=1 or marker[0][0]!='1' or path.stat().st_size!=8+24*int(marker[0][1]):
            raise ValueError('Incomplete position log')
        report.update(samples=int(marker[0][1]),samples_sha256=sha(path))
    (output/'Run.json').write_text(json.dumps(report, indent=2)+'\n')
    print(f"{len(attempts)} tests in {report['seconds']}s", outcomes, flush=True)
    if divergent:
        print('Routes to reconcile', len(divergent), divergent[:12])
    if sites:
        print('Drives with a guard intervention',len(sites),list(sites)[:12])
    return not divergent and not sites and not any(k not in ('local', 'arrived') for k in outcomes)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--app', type=Path, default=DEFAULT_APP)
    p.add_argument('--editor', action='store_true')
    p.add_argument('--first', type=int, default=0)
    p.add_argument('--end', type=int)
    p.add_argument('--stride', type=int, default=1)
    p.add_argument('--trace', action='store_true')
    p.add_argument('--samples',action='store_true',help='Save 4 m vehicle poses to Vehicle.bin')
    p.add_argument('--cases', type=Path, help='File of zero-based indices separated by whitespace')
    args = p.parse_args()
    end = len(Places().items) if args.end is None else args.end
    cases = list(map(int, args.cases.read_text().split())) if args.cases else None
    if not run(args.first, end, args.output.resolve(), args.app.resolve(), args.editor, args.trace, args.stride, cases=cases, samples=args.samples):
        raise SystemExit(1)


if __name__ == '__main__':
    main()
