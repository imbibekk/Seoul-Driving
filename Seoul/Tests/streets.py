"""Validate the decoded tables that are read on demand in MetroDriver."""
from pathlib import Path
import hashlib,math,struct,json,collections
base=Path(__file__).resolve().parents[1]
d=base/'Content/Metro'
shops=json.loads((base/'Reference/Metro/Shopfronts.json').read_text())
report=json.loads((base/'Reference/Metro/data.json').read_text())
glyphs=shops['glyphs']
totals=collections.Counter()
roads=set()
def get(fmt):
 global i
 t=struct.unpack_from('<'+fmt,buf,i)
 i+=struct.calcsize('<'+fmt)
 return t
def label(limit,allow=False):
 count=get('B')[0]
 assert (allow or count) and count<=limit
 return ''.join(glyphs[j] for j in get(f'{count}H'))
for x,y,n,r,t in report['tiles']:
 key=f'{x}_{y}.bin'
 buf=(d/'Styles'/key).read_bytes()
 assert len(buf)==4*n
 for floors,year,stype,seed in struct.iter_unpack('<4B',buf):
  assert floors<=150 and stype<=3 and seed<=10
  totals['floors_known']+=int(floors>0)
  totals['year_known']+=int(year>0)
  totals['structure_known']+=int(stype<3)
 buf=(d/'Frontages'/key).read_bytes()
 i=0
 count,stops=get('ii')
 assert 0<=count<50000 and 0<=stops<2000
 for j in range(count):
  block,a,b,u,v,w,level,category=get('i5fBB')
  assert 0<=block<n and abs(math.hypot(u,v)-1)<1e-5 and .6<w<10
  assert 1<=level<=7 and 0<=category<len(shops['categories'])
  totals['characters']+=len(label(14))
  totals['ground' if level==1 else 'upper']+=1
 for j in range(stops):
  a,b,covered=get('ffB')
  assert covered in (0,1)
  label(14,True)
  totals['stops']+=1;totals['shelters']+=covered
 assert i==len(buf)
 buf=(d/'Pavements'/key).read_bytes();i=0
 for j in range(get('i')[0]):
  a,b,c,e=get('4f')
  assert 8.9<math.hypot(a-c,b-e)<1500
  totals['pavements']+=1
 assert i==len(buf)
 buf=(d/'Names'/key).read_bytes();i=0
 for j in range(get('i')[0]):
  a,b,u,v,width=get('5f')
  assert abs(math.hypot(u,v)-1)<1e-5 and 5<=width<=36
  roads.add(label(15));totals['road_plates']+=1
 assert i==len(buf)
for k in ('ground','upper','characters','stops','shelters'):assert totals[k]==shops['stats'][k],k
assert totals['floors_known']==report['stats']['floors_known']
assert {'테헤란로','세종대로','양화로'}<=roads
totals['road_names']=len(roads)
buf=(d/'Landmarks.bin').read_bytes();i=0
for j in range(4):
 n=get('i')[0];assert 0<n<200000
 coords=[]
 for a in range(n):
  rgb,*v=get('I9f');assert all(math.isfinite(x) for x in v)
  coords.extend(v[2::3])
 assert abs(max(coords)-[22,555,237,252][j])<1.5,(j,max(coords))
 totals['landmark_triangles']+=n
assert i==len(buf)
print(json.dumps(totals,indent=1))
