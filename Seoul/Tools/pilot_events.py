"""Attach traffic interventions to the exact trial in Traffic.csv, offline and in order.

A guard is a contact prevented by a collision check. Multiple ticks may form a
single incident. Preserve them all. Red entries supply the controller's road id
and distance along the path, but the game does not log a measured XY for them.
"""
from __future__ import annotations

from collections import Counter
import csv
import math

FIELDS = 'trial index id hour kind edge time east_m south_m reason velocity_mps signal phase route_m'.split()
GUARDS = ('vehicle_guard','walker_guard','static_guard')


def rows(path):
    with path.open(encoding='utf-8-sig',newline='') as stream:
        yield from csv.DictReader(stream)


def records(folder, trials, start):
    """trials is a single ordered part. start is zero-based in the joined table."""
    table = {t['index']:(start+j+1,t) for j,t in enumerate(trials)}
    if len(table)!=len(trials):
        raise ValueError('An origin appears twice in a single traffic part')
    with (folder/'Unreal.log').open(errors='replace') as stream:
        for line in stream:
            if 'PILOT_GUARD ' in line:
                kind = 'guard'
            elif 'PILOT_RED ' in line:
                kind = 'red'
            else:
                continue
            data = dict(x.split('=',1) for x in line.split('PILOT_'+kind.upper()+' ',1)[1].split())
            trial,t = table[data['index']]
            event = dict(trial=trial,index=t['index'],id=t['id'],hour=t['hour'],kind=kind,
                         edge=data['edge'],time=data['t'],velocity_mps=data['speed'])
            if kind=='guard':
                x,y = data['at'].split(',')
                event.update(east_m=x,south_m=y,reason=data['reason'])
            else:
                event.update(signal=data['signal'],phase=data['phase'],route_m=data['s'])
            yield event
    for number,t in table.values():
        if t['result']!='arrived':
            yield dict(trial=number,index=t['index'],id=t['id'],hour=t['hour'],kind='stop',
                       edge=t['edge'],time=t['time'],east_m=t['x'],south_m=t['y'],reason=t['result'])


def extract(folders, tests):
    events = []
    offset = 0
    for folder in folders:
        n = sum(1 for _ in rows(folder/'Traffic.csv'))
        events.extend(records(folder,tests[offset:offset+n],offset))
        offset += n
    if offset!=len(tests):
        raise ValueError('Incomplete traffic parts')
    events.sort(key=lambda r:(int(r['trial']),float(r['time'] or 0),r['kind']=='stop'))
    verify(tests,events)
    return events


def verify(tests, events):
    seen = Counter()
    last = (0,0.)
    for r in events:
        i = int(r['trial'])
        if not 1<=i<=len(tests):
            raise ValueError('Unknown traffic attempt')
        t = tests[i-1]
        if any(t[name]!=r[name] for name in ('id','index','hour')):
            raise ValueError('Event assigned to the wrong trip')
        kind = r['kind']
        seen[i,kind]+=1
        if kind not in ('guard','red','stop'):
            raise ValueError('Unknown event type')
        for k in ('time','east_m','south_m','velocity_mps','route_m'):
            if r.get(k) and not math.isfinite(float(r[k])):
                raise ValueError('Non-finite event measurement')
        stamp = float(r['time'] or 0)
        if (i,stamp)<last or not 0<=stamp<=float(t['time'] or 0)+.01:
            raise ValueError('Event time outside its trial')
        last=(i,stamp)
        if kind=='stop':
            if (t['result']!=r['reason'] or any(r[k]!=t[v] for k,v in
                    (('time','time'),('edge','edge'),('east_m','x'),('south_m','y')))):
                raise ValueError('Stop location differs from the recorded end of the trial')
        elif kind=='guard':
            if not (r['east_m'] and r['south_m'] and r['reason']):
                raise ValueError('Missing guard location')
        elif r.get('east_m') or r.get('south_m') or not (r['signal'] and r['phase'] and r['route_m']):
            raise ValueError('A red entry must be identified by signal and route distance')
    for i,t in enumerate(tests,1):
        expected = (sum(int(t[k] or 0) for k in GUARDS),int(t['red'] or 0),int(t['result']!='arrived'))
        if tuple(seen[i,k] for k in ('guard','red','stop'))!=expected:
            raise ValueError(f'Missing or duplicate events in traffic trial {i}')


def check_archive(folder, report, tests=None):
    from pilot_records import sha
    if sha(folder/'Events.csv')!=report['sha256']['Events.csv']:
        raise ValueError('Changed traffic events')
    if tests is None:
        tests = list(rows(folder/'Traffic.csv'))
    events = list(rows(folder/'Events.csv'))
    verify(tests,events)
    return events
