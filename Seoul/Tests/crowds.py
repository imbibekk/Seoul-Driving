"""Walk every encoded route. Check seams, lengths, bends and all map shortcut candidates."""
from pathlib import Path
import json,struct,numpy as np,shapely as g
root=Path(__file__).resolve().parents[1]
reference=root/'Reference/Walks'
stats=json.loads((reference/'Network.json').read_bytes())
choices=json.loads((reference/'Starts.json').read_bytes())
areas=json.loads((root/'Reference/Cafes/Districts.json').read_bytes())['districts']
assert len(choices)==len(areas)==25
check={}
for district,record in zip(areas,choices):
 assert district['name']==record['name'] and len(record['corners'])==12
 for c in record['corners']:
  assert g.contains_xy(g.Polygon(district['ring']),*c['at']) and 55<c['turn']<120
  check.setdefault(c['id'],[]).append(c)
total=longest=closed=nodes=joins=0
with open(root/'Content/Metro/walknet.bin','rb') as db:
 magic,count=struct.unpack('<ii',db.read(8))
 assert magic==0x534c5731 and count==stats['routes']
 for i in range(count):
  n=struct.unpack('<i',db.read(4))[0];loop=n<0;closed+=int(loop)
  n=abs(n);nodes+=n
  p=np.frombuffer(db.read(n*8),dtype='<f4').reshape(-1,2).astype(float)
  if loop:assert np.all(p[0]==p[-1])
  assert (n-(1 if loop else 2))%11==0
  joins+=(n-(1 if loop else 2))//11
  dp=np.diff(p,axis=0);ds=np.sqrt((dp**2).sum(1))
  assert ds.min()>.05 and ds.max()<1100 and ds.sum()>7
  if n>2:
   u=dp/ds[:,None]
   assert (u[:1]*u[-1:]).sum()>.85 or not loop
   assert (u[1:]*u[:-1]).sum(1).min()>.90
  total+=ds.sum();longest=max(longest,ds.sum())
  for c in check.pop(i,[]):
   s=np.r_[0,ds.cumsum()]
   assert np.linalg.norm(np.array([np.interp((c['enter']+c['leave'])/2,s,f) for f in p.T])-c['at'])<.6
   assert c['enter']>10 and c['leave']<s[-1]-10
 assert db.read()==b''
assert not check and stats['links']==joins and closed==stats['loops'] and stats['retained']==count+joins-closed
assert round(total/1000,2)==stats['km'] and round(longest,2)==stats['longest_m']
print(count,'walks,',nodes,'vertices,',joins,'joins,',closed,'closed loops, 300 starts verified')
