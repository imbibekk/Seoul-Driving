"""Exercise the portable event table without opening a game or a network connection."""
import csv
from pathlib import Path
import tempfile
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from pilot_events import extract,check_archive,FIELDS
from pilot_records import sha

def save(path,records,keys):
    with path.open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=keys)
        writer.writeheader()
        writer.writerows(records)

def rejected(fn):
    try:
        fn()
    except ValueError:
        return
    raise AssertionError('invalid event archive accepted')

def test():
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)
        folders=[path/'Dawn',path/'Rush',path/'Repeat']
        trip=dict(id='test',index='42',hour='3',result='arrived',time='50',edge='30',
                  x='-1',y='3',red='0',static_guard='0',walker_guard='0',vehicle_guard='0')
        tests=[trip,dict(trip,hour='8',red='1',vehicle_guard='2',result='queue_timeout'),trip]
        logs=['', '''LOG PILOT_RED index=42 edge=2 signal=10 phase=0 s=10.5 t=0.60 speed=1.00
LOG PILOT_GUARD index=42 reason=motor edge=3 speed=0.00 at=10.234,-100.133 t=2.01
LOG PILOT_GUARD_WALK at=1.1,1.5 speed=1.2
LOG PILOT_GUARD index=42 reason=motor edge=3 speed=0.00 at=10.234,-100.133 t=2.08
''','']
        for d,r,s in zip(folders,tests,logs):
            d.mkdir()
            (d/'Unreal.log').write_text(s)
            save(d/'Traffic.csv',[r],list(trip))
        events=extract(folders,tests)
        assert [e['kind'] for e in events]==['red','guard','guard','stop']
        assert {e['trial'] for e in events}=={2}
        assert 'east_m' not in events[0] and events[1]['south_m']=='-100.133'
        assert events[3]['reason']=='queue_timeout' and events[3]['time']=='50'
        target=path/'Events.csv'
        save(path/'Traffic.csv',tests,list(trip))
        save(target,events,FIELDS)
        report=dict(sha256={'Events.csv':sha(target)})
        assert len(check_archive(path,report))==4
        save(target,events[:-1],FIELDS)
        rejected(lambda:check_archive(path,report))
        for wrong in (events[1:],events+[events[2]],events[::-1],[dict(events[0],trial=3),*events[1:]],
                      [dict(events[0],time='nan'),*events[1:]],[dict(events[0],east_m='0'),*events[1:]]):
            save(target,wrong,FIELDS)
            rejected(lambda:check_archive(path,dict(sha256={'Events.csv':sha(target)})))
        (folders[1]/'Unreal.log').write_text('')
        rejected(lambda:extract(folders,tests))
        print('Verified repeated origins, event ticks, signal references, queue stops and incomplete logs.')

if __name__=='__main__':
    test()
