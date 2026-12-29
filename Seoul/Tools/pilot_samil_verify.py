"""Replay any subset or the full Yonsei origin table with normal Unreal traffic.

With --summary only the periodic position trace is suppressed. Paths, queue
failures, guard contacts and stop-line checks are still emitted. Bind saved
logs to the exact UE executable, input table, batch size and launcher.
"""
from pathlib import Path
import os, re, subprocess as sp, csv, hashlib, json, time, argparse
from concurrent.futures import ThreadPoolExecutor
from pilot_visitor_verify import fields,read_log
from pilot_visitor_lanes import digest,write

def late_shutdown(s, count):
    """One known UE shutdown failure. Only retry after a complete fleet."""
    end=s.rfind('PILOT_FLEET_END '+str(count))
    done=s.rfind('LogExit: Exiting.')
    err=s.find('Assertion failed: GetNumUsed() == 0')
    return (0<=end<done<err and 'LockFreeFixedSizeAllocator.h' in s[err:] and
            'Assertion failed:' not in s[:err] and
            not re.search(r'CITY_DATA_ERROR|_FAIL|Fatal error:|LogTemp: Error:|Unhandled Exception:|Ensure condition failed:',s))

def replay(u,trial,args,batch):
    k,rows=batch
    label=f'{args.label}-y{k:03d}'
    f=u/f'{label}.log'
    original=f.read_text() if f.exists() else ''
    if not args.verify and ('PILOT_FLEET_END' not in original or late_shutdown(original,len(rows))):
        call=['bash',str(args.runner),label,'-nullrhi','-PilotTraffic','-PilotFleet','-VisitorCases','-PilotGoal=1',
              '-PilotCases=' + '+'.join(r['start']for r in rows)]
        if args.summary:
            call.append('-PilotSummary')
        for attempt in range(2):
            if f.exists():
                previous=f.with_suffix('.interrupted-'+str(time.time_ns())+'.txt')
                print('Preserving interrupted session',previous.name,flush=True)
                f.rename(previous)
            result=sp.run(call,env=dict(os.environ,U=str(u),trial=str(trial)),stdout=sp.PIPE,stderr=sp.STDOUT,text=True)
            restart=f.exists() and late_shutdown(f.read_text(),len(rows))
            if attempt==0 and restart:
                print('Retrying post-exit allocator failure',label,flush=True)
                continue
            if result.returncode or restart:raise RuntimeError(f'{label} exit {result.returncode} {result.stdout[-220:]}')
            break
    log=read_log(f)
    last=None
    start=route=check=None
    out=[]
    match={int(r['start']):r for r in rows}
    for l in log.splitlines():
        if 'PILOT_PATH ' in l:
            if start is not None:raise ValueError((label,l))
            start,route,hops=map(int,l.split('PILOT_PATH ')[-1].split())
        if 'PILOT_CHECKS 'in l:
            if check is not None:raise ValueError((label,l))
            check=fields(l.split('PILOT_CHECKS ')[1])
        if 'PILOT_TRIP_END 'not in l:continue
        a,b,status,detail=l.split('PILOT_TRIP_END ')[1].split(' ',3)
        rec=match.pop(int(a))
        if int(a)!=start or b!='1' or not check:raise ValueError((label,l))
        stats=fields(detail)
        guards={v:int(check[v]) for v in ('static_guard','vehicle_guard','walker_guard','red')}
        length=float(stats['planned'])
        drive=float(stats['drive'])
        if route!=int(rec['hash_after']) or hops!=int(rec['links']) or abs(length-float(rec['length_m']))>.061:raise ValueError((label,l,route,hops,rec))
        passed=status=='arrived' and drive>=length*.95-12 and float(stats['gap'])<3 and not any(guards.values())
        out.append(dict(**rec,log=label,planned_m=length,driven_m=drive,status=status,passed=int(passed),gap_m=stats['gap'],time_s=stats['time'],
                        **guards,stop_edge=stats['edge'],end_east=stats['x'],end_south=stats['y'],bars=check['bars'],grade_samples=check['grade_samples']))
        if not passed:print('Check',label,l,guards,flush=True)
        start=route=check=None
    if match or f'PILOT_FLEET_END {len(rows)}' not in log:raise ValueError((label,len(match)))
    print('Verified',label,len(rows),sum(r['passed'] for r in out),flush=True)
    return (out,label,digest(f))

def main():
    p=argparse.ArgumentParser()
    for k in ('changes','logs','app','runner','output'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--label',required=True)
    p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--size',type=int,default=25)
    p.add_argument('--verify',action='store_true')
    p.add_argument('--summary',action='store_true')
    args=p.parse_args()
    if args.size<1 or args.jobs<1 or not re.fullmatch(r'[A-Za-z0-9_-]+',args.label):
        p.error('Use a simple label and positive batch size and job count')
    with args.changes.open()as f:rows=list(csv.DictReader(f))
    if not rows:raise ValueError('No driving starts in the selected table')
    provenance=dict(executable=digest(args.app/'Contents/MacOS/Seoul'),table=digest(args.changes),
                    runner=digest(args.runner),size=args.size,summary=args.summary)
    args.logs.mkdir(parents=True,exist_ok=True)
    marker=args.logs/(args.label+'-inputs.json')
    if marker.exists():
        if json.loads(marker.read_text())!=provenance:
            raise ValueError('A different build or input used this label. Choose a new label.')
    elif not args.verify:
        if any(args.logs.glob(args.label+'-y*.log')):
            raise ValueError('Unbound log files. Choose a new label to run the fleet.')
        with marker.open('x') as out:
            out.write(json.dumps(provenance,sort_keys=True,indent=2)+'\n')
    if len(set(r['start']for r in rows))!=len(rows):raise ValueError('Duplicate starts')
    groups=list(enumerate(rows[i:i+args.size] for i in range(0,len(rows),args.size)))
    batch=[]
    with ThreadPoolExecutor(args.jobs)as pool:
        tasks=[pool.submit(replay,args.logs,args.app,args,g)for g in groups]
        for t in tasks:
            try:batch.append(t.result())
            except Exception as ex:print('Failed',ex,flush=True)
    if len(batch)!=len(groups):raise ValueError('Some replays have incomplete logs')
    if digest(args.app/'Contents/MacOS/Seoul')!=provenance['executable'] or digest(args.changes)!=provenance['table']:
        raise ValueError('Build or input changed while running')
    checks=[r for part,key,sig in batch for r in part]
    passed=sum(r['passed']for r in checks)
    doc=dict(start_count=len(checks),passed=passed,arrived=sum(r['status']=='arrived'for r in checks),
             driven_km=round(sum(r['driven_m']for r in checks)*.001,3),max_gap_m=max(float(r['gap_m'])for r in checks),
             violations={k:sum(int(r[k])for r in checks)for k in ('static_guard','vehicle_guard','walker_guard','red')},
             executable=digest(args.app/'Contents/MacOS/Seoul'),before_after=digest(args.changes),logs={k:s for part,k,s in batch})
    print({k:v for k,v in doc.items()if k!='logs'},flush=True)
    args.output.mkdir(parents=True,exist_ok=True)
    with (args.output/'Yonsei replays.csv').open('w')as f:
        w=csv.DictWriter(f,fieldnames=checks[0].keys());w.writeheader();w.writerows(checks)
    (args.output/'Yonsei replays.json').write_text(json.dumps(doc,ensure_ascii=False,indent=2)+'\n')
    with (args.output/'Unresolved starts.csv').open('w') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys())
        w.writeheader()
        for record in checks:
            if not record['passed']:w.writerow({k:record[k] for k in rows[0]})
    if passed!=len(checks):raise ValueError('Check the reported stops')
if __name__=='__main__':main()

