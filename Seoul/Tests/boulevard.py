"""Compare every tile with the supplied seoul-drive checkout. No network access."""
from pathlib import Path
import sys,json,struct,zlib,math,hashlib
from collections import Counter
import numpy as np
import shapely as g
db=Path(__file__).resolve().parents[1]/'Content/Metro'
report=db.parents[1]/'Reference/Metro'
ref=Path(sys.argv[1])/'public/data/seoul'
expected=json.loads((report/'Boulevard.json').read_text())
signs=json.loads((report/'Guideboards.json').read_text())
s=Counter();digest=hashlib.sha256();total=0.;longest=0.;labels=set();count=0
for f in sorted(db.glob('*[0-9]_*[0-9].bin')):
 s['tiles']+=1
 data=(db/'Boulevard'/f.name).read_bytes();buf=(ref/(f.stem+'.json')).read_bytes()
 digest.update(buf)
 roads=[r for r in json.loads(buf)['roads'] if len(r['points'])>=2]
 assert struct.unpack_from('<ii',data)==(0x424c5631,len(roads))
 a=8
 for r in roads:
  length,phase,speed,n=struct.unpack_from('<ffii',data,a);a+=16
  if length<.001:
   assert n==0 and speed==0;continue
  s['motor_fragments']+=1
  assert 0<=phase<=180.0001
  prev=0.
  assert speed==int(r.get('maxspeed') or 0),(f,r['id'],speed)
  if speed:
   assert speed==float(r['maxspeed']);s['speed_from_source']+=1
  s['lanes_from_source']+=int(bool(r.get('lanes')))
  if n:
   assert r['width']>=5.49
   points=r['points']
   real=sum(math.dist(p,q) for p,q in zip(points,points[1:]))
   assert abs(length-real)<1.1,(f,r['id'],length,real)
  for j in range(n):
   x,y=struct.unpack_from('<ff',data,a);a+=8
   assert x>=prev-.002 and y<=length+.01 and x+3.24<y
   prev=y;total+=y-x
   s['paint_runs']+=1
 assert a==len(data)
 boards=(db/'Guideboards'/f.name).read_bytes()
 ground=np.frombuffer(zlib.decompress((db/'Ground'/f.name).read_bytes()[4:]),'u1').reshape(1024,1024,4)
 ix,iy=map(int,f.stem.split('_'));m=struct.unpack_from('<i',boards)[0]
 assert len(boards)==4+28*m
 for j in range(m):
  x,y,dx,dy,half,one,label=struct.unpack_from('<5fii',boards,4+28*j)
  assert abs(math.hypot(dx,dy)-1.)<.001
  name=signs['labels'][label][0];labels.add(name);count+=1
  fit=min(g.LineString(q['points']).distance(g.Point(x,y)) for q in roads if q['name']==name)
  assert fit<.012,(f,x,y,name,fit)
  longest=max(longest,fit)
  px=math.floor(x-dy*(half+1.37))-ix*1000+12
  py=math.floor(y+dx*(half+1.37))-iy*1000+12
  wall,wet,green,road=ground[py,px]
  assert wall>0 and wet==0 and road>0,(f,x,y,name,ground[py,px])
assert digest.hexdigest()==expected['tiles_sha256']
for key,value in s.items():assert value==expected['stats'][key]
assert abs(total/1000-expected['stats']['painted_km'])<.005
assert len(labels)==signs['distinct'] and count==signs['count']
print(dict(s),count,'boards,',len(labels),'names, maximum board origin to mapped road',round(longest,5),'m')
