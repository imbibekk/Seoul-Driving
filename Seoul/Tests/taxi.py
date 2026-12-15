from pathlib import Path
import hashlib,json,math,re
root=Path(__file__).resolve().parents[1]
data=json.loads((root/'Reference/Metro/Taxi.json').read_bytes())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
for name,digest in data['sources'].items():assert sha(root/'Content/Metro'/name)==digest
lines=(root/'Content/Metro/services.txt').read_text().splitlines()
pairs=re.findall(r'{(\d+),(\d+)}',(root/'Source/Seoul/Private/MetroTaxiList.inl').read_text())
rs=data['routes'];assert len(pairs)==len(rs)==75
assert len(set(r['district'] for r in rs))==25
for i,(r,pair) in enumerate(zip(rs,pairs)):
 a,b=map(int,pair);legs=[lines[j].split('|') for j in range(a,b+1)]
 assert list(range(a,b+1))==r['legs'] and not set(r['legs'])&set(data['excluded'])
 assert r['origin']!=r['destination'] and r['id']==i and r['trip']==i%3
 assert int(legs[0][9])==i//3 and legs[0][7]==r['origin'] and legs[-1][8]==r['destination']
 assert legs[0][5]==r['from_code'] and legs[-1][6]==r['to_code']
 for u,v in zip(legs,legs[1:]):assert u[0]==v[0] and u[4]==v[3] and int(u[2])+1==int(v[2])
 path=r['path'];d=sum(math.dist(u,v) for u,v in zip(path,path[1:]))
 assert abs(d-r['distance'])<1.0,(i,d,r['distance'])
print('75 linked rides',round(sum(r['distance'] for r in rs)/1000,2),'km combined',len(set(r['from_stop'] for r in rs)),'pickup landmarks')
