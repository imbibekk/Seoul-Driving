"""Check the district sample, game-only traffic runs and reviewed start positions."""
from pathlib import Path
import csv, json, sys
from collections import defaultdict
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools'))
from pilot_client import DATA, Places
from pilot_traffic import assessment
from pilot_survey import sha, signature
from pilot_reference import reference

def records(path):
    with path.open(encoding='utf-8-sig',newline='') as stream:
        return list(csv.DictReader(stream))

def verify(output, folders):
    p=Places()
    evidence=signature()
    starts={s['id']:s for s in p.starts}
    area={v['id']:v['district'] or 'Outside' for v in p.items}
    table=records(output/'Districts.csv')
    tested=defaultdict(set)
    runs=[]
    for folder in folders:
        report=json.loads((folder/'Run.json').read_bytes())
        assert report['inputs']==evidence and report['sha256']==sha(folder/'Traffic.csv')
        for r in records(folder/'Traffic.csv'):
            k=r['id']
            hour=report['hour']
            assert r['path_hash']==starts[k]['path_hash'] and int(r['path_match'])==1
            assert hour not in tested[k] and assessment(r)=='clean'
            tested[k].add(hour)
            runs.append(dict(district=area[k],id=k,simulation_hour=hour-3048,game_result=r['result'],
                             driven_m=r['drive'],end_gap_m=r['gap'],game_path_hash=r['path_hash'],
                             traffic_check=assessment(r)))
    assert all(h=={3056,3066} for h in tested.values())
    reviewed={r.split()[0] for r in (DATA/'ReviewedDepartures.txt').read_text().splitlines()}
    assert reviewed<=tested.keys()
    assert len({area[k] for k in tested if area[k]!='Outside'})==25
    assert len(tested)==162 and len(reviewed)==8
    assert sum(int(r['spot_checks']) for r in table)==30
    assert sum(int(r['candidate_changes']) for r in table)==143
    assert sum(int(r['drives']) for r in table)==len(starts)-1
    for r in table:
        group=[k for k in tested if area[k]==r['district']]
        r.update(game_traffic_starts=len(group),game_traffic_passes=2*len(group),
                 revised_departures=sum(k in reviewed for k in group))
    for name,rows in [('Districts.csv',table),('Traffic checks.csv',runs)]:
        with (output/name).open('w',encoding='utf-8-sig',newline='') as f:
            writer=csv.DictWriter(f,list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
    print(len(tested),'origins',len(runs),'clean runs',len(reviewed),'reviewed departures')
    for k in sorted(reviewed):
        i=p.index[k]
        assert reference(p,i)['status']=='pending'
        print(k,area[k],p.items[i]['name'],starts[k]['route_m'])
if __name__=='__main__':
    verify(Path(sys.argv[1]),list(map(Path,sys.argv[2:])))
