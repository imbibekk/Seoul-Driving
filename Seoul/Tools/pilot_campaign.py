"""Run independent moving-traffic tests from the Seoul catalogue to Yonsei.

Use a fresh output directory per time of day or model revision. --resume validates
the manifest, completed parts and game inputs, and preserves interrupted folders.
A queue timeout is a recorded outcome, never an excuse to reroll the same part.
All parts can be passed directly to pilot_results.py --traffic.
"""
from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
import csv
import json
from pathlib import Path
import sys
import time

from pilot_client import Places
from pilot_survey import signature, sha
import pilot_traffic


def plan(places, indices, chunk, hour):
    if not 0 <= hour < 8760 or not 1 <= chunk <= 1200:
        raise ValueError('Check hour (0–8759) and part size (1–1200)')
    if len(indices)!=len(set(indices)) or not indices or min(indices)<0 or max(indices)>=len(places.items):
        raise ValueError('Invalid, duplicate or missing origin indices')
    cases = [i for i in indices if places.items[i]['id']!='start-yonsei']
    if not cases:
        raise ValueError('No journeys left after excluding the destination itself')
    # Distribute the long trips across all workers, while retaining sorted
    # case lists inside each instance (checked in both Python and Unreal).
    order = sorted(cases,key=lambda i:(-float(places.starts[i]['route_m']),i))
    n = (len(cases)+chunk-1)//chunk
    return [sorted(order[j::n]) for j in range(n)]


def read(path):
    return json.loads(path.read_text())


def validate(folder, cases, inputs, hour):
    info = read(folder/'Run.json')
    file = folder/'Traffic.csv'
    if (info['inputs']!=inputs or info['hour']!=hour or info['count']!=len(cases) or
        read(folder/'Cases.json')!=cases or sha(file)!=info['sha256']):
        raise ValueError(f'Part metadata changed in {folder}')
    with file.open(encoding='utf-8-sig',newline='') as stream:
        records = list(csv.DictReader(stream))
    if [int(r['index']) for r in records]!=cases or Counter(r['result'] for r in records)!=info['results']:
        raise ValueError(f'Cases do not match the manifest in {folder}')
    verdicts = Counter(pilot_traffic.assessment(row) for row in records)
    if 'assessments' in info and verdicts != info['assessments']:
        raise ValueError(f'Assessment mismatch in {folder}')
    return records


def collect(root, manifest, require_complete=False):
    tests, pending = [], []
    for j, cases in enumerate(manifest['parts']):
        part = root/f'Part{j:04d}'
        if (part/'Run.json').exists():
            tests.extend(validate(part,cases,manifest['inputs'],manifest['hour']))
        else:
            pending.extend(cases)
    if require_complete and pending:
        raise ValueError(f'{len(pending)} omitted cases')
    fails = sorted(int(r['index']) for r in tests if pilot_traffic.assessment(r)!='clean')
    print(f"{root.name}  hour {manifest['hour']}  complete {len(tests)}  pending {len(pending)}",
          dict(Counter(pilot_traffic.assessment(r) for r in tests)),
          'red',sum(int(r['red'] or 0) for r in tests),
          'static guards',sum(int(r['static_guard'] or 0) for r in tests),flush=True)
    return fails


def campaign(args):
    root = args.folder.resolve()
    if args.status:
        collect(root,read(root/'Campaign.json'))
        return 0
    places = Places()
    if args.cases:
        indices = list(map(int,args.cases.read_text().split()))
    else:
        indices = [i for i,r in enumerate(places.items) if not args.group or r['type'] in args.group]
    parts = plan(places,indices,args.chunk,args.hour)
    if not 1 <= args.jobs <= 8:
        raise ValueError('Choose 1–8 local Unreal processes')
    inputs = signature()
    manifest = dict(inputs=inputs,hour=args.hour,parts=parts,profile=args.profile)
    file = root/'Campaign.json'
    if args.resume:
        if read(file)!=manifest:
            raise ValueError('Model, cases or inputs changed. Use a separate output directory.')
    else:
        root.mkdir(mode=0o700,parents=True,exist_ok=False)
        file.write_text(json.dumps(manifest,indent=2)+'\n')

    pending = []
    for j,cases in enumerate(parts):
        part = root/f'Part{j:04d}'
        if part.exists():
            if (part/'Run.json').exists():
                validate(part,cases,inputs,args.hour)
                continue
            # Preserve every raw log. Do not overwrite a partial process.
            if not args.resume:
                raise ValueError(f'Unexpected output folder {part}')
            part.rename(root/f'interrupted_{j:04d}_{time.time_ns()}')
        pending.append((part,cases))
    failed = []
    start = time.monotonic()
    print(f'Starting {len(pending)} of {len(parts)} parts with {args.jobs} local processes',flush=True)

    def execute(part,cases):
        pilot_traffic.run(part,cases,args.timeout,args.hour,args.profile)
        return validate(part,cases,inputs,args.hour)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = {pool.submit(execute,*p):p[0] for p in pending}
        completed = 0
        for future in as_completed(futures):
            folder = futures[future]
            try:
                result = future.result()
                completed += len(result)
                print(folder.name,'complete',completed,'new trips in',round(time.monotonic()-start),'s',flush=True)
            except Exception as e:
                failed.append(folder.name)
                print(folder.name,'incomplete',type(e).__name__,str(e)[:180],file=sys.stderr,flush=True)
                if isinstance(e,ValueError) and signature()!=inputs:
                    for f in futures:
                        f.cancel()
                    raise ValueError('Inputs changed while running the campaign') from e
    if failed:
        raise RuntimeError(f'Incomplete parts {failed}. Check the logs and resume with identical inputs.')
    if signature()!=inputs:
        raise ValueError('Tested inputs changed')
    misses = collect(root,manifest,True)
    (root/'Review.txt').write_text(''.join(f'{i}\n' for i in misses))
    return int(bool(misses))


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    group = p.add_mutually_exclusive_group()
    group.add_argument('--cases',type=Path)
    group.add_argument('--group',nargs='+')
    p.add_argument('--hour',type=int,default=3056,help='Hour of 2025 KST, starting at 0')
    p.add_argument('--profile',action='store_true')
    p.add_argument('--jobs',type=int,default=3)
    p.add_argument('--chunk',type=int,default=240)
    p.add_argument('--timeout',type=int,default=86400,help='Per-part timeout in seconds')
    p.add_argument('--resume',action='store_true')
    p.add_argument('--status',action='store_true')
    raise SystemExit(campaign(p.parse_args()))
