"""Check all grid cells, retained survey points, generated street starts and pine geometry."""
from pathlib import Path
import struct,math,hashlib,json
from collections import Counter
r=Path(__file__).resolve().parents[1]
p=r/'Reference/Seasons'
doc=lambda name:json.loads((p/(name+'.json')).read_bytes())
guide=doc('SeasonGuide');v=doc('Avenues')
assert len(guide['visits'])==8 and len(guide['grid'])==24 and guide['substitutions']==[[0,1]]
packed=(r/'Content/Metro/depth.bin').read_bytes()
assert hashlib.sha256(packed).hexdigest()==guide['packed_sha256']
assert hashlib.sha256((p/'SnowDepth.json').read_bytes()).hexdigest()==guide['raw_sha256']
samples=doc('SnowDepth')
assert len(packed)==8+8784*48
assert all(x is None for x in samples[0]['hourly']['snow_depth'])
for i,row in enumerate(struct.iter_unpack('<24H',packed[8:])):
 for j,a in enumerate(row):
  assert abs(samples[j or 1]['hourly']['snow_depth'][i]*1000-a)<1e-5
source=(r/'Source/Seoul/Private/MetroVisits.inl').read_text().splitlines()
for row,line in zip(guide['visits'],source,strict=True):
 assert row['time']==samples[1]['hourly']['time'][row['index']]
 assert row['english'] in line and row['district'] in line
 assert all(f'{z:.3f}' in line for z in row['point'])
 assert sum(row['hits'])>=6
allpoints,kept=Counter(),Counter()
for x,y,tag in struct.iter_unpack('<HHB',(p/'TreeMap.bin').read_bytes()):
 assert x<60000 and y<60000 and tag&15<=10
 allpoints[tag&15]+=1
 if tag<16:kept[tag]+=1
assert [allpoints[i] for i in range(11)]==v['survey']
assert [kept[i] for i in range(11)]==v['screened']
assert sum(allpoints.values())==287635 and sum(kept.values())==236659
m=(p/'Hongdae.bin').read_bytes()
offset=0
for name,at,count in doc('Engine')['groups']['RedPine']:
 assert offset==at and count>0
 offset+=count*60
 for tri in struct.iter_unpack('<15f',m[at:offset]):
  assert all(math.isfinite(x) for x in tri)
  a,b,c=(tri[i:i+3] for i in (0,5,10))
  assert min(math.dist(a,b),math.dist(b,c),math.dist(c,a))>.0001
assert offset==len(m)
print('24 depth cells, 8 routes, 287,635 surveyed trees, 236,659 retained records and',offset//60,'pine triangles passed')
