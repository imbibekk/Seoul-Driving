"""Choose a single non-overlapping layout, with a playable bay in each district."""
from pathlib import Path
import json,struct,hashlib,sys,math
from collections import defaultdict,Counter
import shapely as g
import numpy as np
root=Path(__file__).resolve().parents[1];ref=root/'Reference/Metro';db=root/'Content/Metro'
eligible,spots=json.loads(Path(sys.argv[1]).read_bytes())
manifest=json.loads((Path(sys.argv[2])/'public/data/seoul/manifest.json').read_bytes())
districts={d['name']:g.Polygon(d['ring']) for d in manifest['districts']}
stops=[s.split('|') for s in (db/'index.txt').read_text().splitlines()]
pts=g.points([r[:2] for r in eligible])
layout=defaultdict(list);blocked=defaultdict(list);stations=[];objects=[]
def segment(r,d=2.5):
 x,y,u,v=r[:4];return g.LineString([(x-u*d,y-v*d),(x+u*d,y+v*d)])
def bins(x,y):
 for a in range(math.floor((x-18)/20),math.floor((x+18)/20)+1):
  for b in range(math.floor((y-18)/20),math.floor((y+18)/20)+1):yield a,b
def near(r,d=2.68):
 x,y,u,v=r[:4];q=segment(r)
 for a,b,shape in blocked[math.floor(x/20),math.floor(y/20)]:
  if (x-a)**2+(y-b)**2<19**2 and q.distance(shape)<d:return True
 return False
def protect(x,y,line):
 for key in bins(x,y):blocked[key].append((x,y,line))
def cell(x,y):return math.floor(x/1000),math.floor(y/1000)
def put(r,kind,shift=0,style=None):
 x,y,u,v,w,space,seed,_,_=r
 x+=u*shift;y+=v*shift
 k=cell(x,y);style=[0,0,0,1,1,2,3,3,4,5,6,7][(seed//103)%12] if style is None else style
 if kind==0 and seed%3==1:u,v=-u,-v
 record=[x,y,u,v,style,seed%19,kind]
 objects.append(record);layout[k].append(record)
for label,x,y,angle in stops:protect(float(x),float(y),g.Point(float(x),float(y)).buffer(4.))
for item in json.loads((ref/'AlleyViews.json').read_text()):
 x,y=item['at'];protect(x,y,g.Point(x,y).buffer(4.))
for i,(name,x,y,heading) in enumerate(stops[:25]):
 district=districts[name];rows=[eligible[k] for k in np.flatnonzero(g.covers(district,pts))]
 def rank(r):
  a,b,u,v,w,space,seed,_,label=r
  return 9*bool(label)+.000000002*seed-.0006*math.hypot(a-float(x),b-float(y))-.45*abs(w-5.76)
 for r in sorted(rows,key=rank,reverse=True):
  a,b,u,v,w,space,seed,rid,label=r
  if min(a%1000,1000-a%1000,b%1000,1000-b%1000)<28:continue
  if near(r,12):continue
  if district.boundary.distance(g.Point(a,b))<18:continue
  protect(a,b,segment(r,13).buffer(4.4))
  put(r,1,-8.65,i%8);put(r,2,8.65,(i+3)%7)
  stations.append(dict(district=name,road=label,source_id=rid,x=round(a,5),y=round(b,5),dx=u,dy=v,width=w));break
 else:raise ValueError(name)
# Give priority to the lane closer to the road. Keep adjacent open spaces irregular.
used=set()
for r in spots:
 x,y,u,v,w,space,seed,rid,label=r
 if (seed,rid) in used or near(r) or max(abs(x),abs(y))<400 or (seed//179)%100>66:continue
 if min(x%1000,1000-x%1000,y%1000,1000-y%1000)<.01:continue
 used.add((seed,rid));put(r,0);protect(x,y,segment(r))
dst=db/'Kerb';dst.mkdir(exist_ok=True)
digest=hashlib.sha256()
for f in sorted(db.glob('*[0-9]_*[0-9].bin')):
 k=tuple(map(int,f.stem.split('_')));batch=layout.pop(k,[])
 data=struct.pack('<ii',0x4b524231,len(batch))+b''.join(struct.pack('<4f3i',*a) for a in batch)
 digest.update(data);(dst/f.name).write_bytes(data)
assert not layout or sum(map(len,layout.values()))==0
places=struct.pack('<ii',0x504b5231,len(stations))+b''.join(struct.pack('<4f',q['x'],q['y'],q['dx'],q['dy']) for q in stations)
(db/'kerb.bin').write_bytes(places);digest.update(places)
coords=g.points([o[:2] for o in objects])
counts={n:int(g.covers(region,coords).sum()) for n,region in districts.items()}
report=dict(source='seoul-drive/public/data/seoul',tiles_sha256=json.loads((ref/'Alleys.json').read_bytes())['tiles_sha256'],data_sha256=digest.hexdigest(),scope='Fictional parking geometry fitted to the street snapshot. No real parking permissions or registered vehicle data.',cars=len(objects),colours=Counter(a[4] for a in objects),per_district=counts,sites=stations)
(ref/'Kerb.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
print(len(objects),counts,flush=True)
print([r['road'] for r in stations])

names=[s['road'] or 'Local access' for s in stations]
(root/'Source/Seoul/Private/MetroParkingNames.inl').write_text(''.join('  TEXT('+json.dumps(n,ensure_ascii=False)+'),\n' for n in names))
