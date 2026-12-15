"""Audit every packaged span, tile, service drop, and street album location."""
import json,struct,hashlib,math,sys
from pathlib import Path
from collections import Counter
import numpy as np
import shapely as g
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro/Alleys'
report=json.loads((root/'Reference/Metro/Alleys.json').read_bytes())
digest=hashlib.sha256();stats=Counter();posts={};spans=[];drops=[]
for file in sorted(db.glob('*.bin')):
 part=tuple(map(int,file.stem.split('_')))
 raw=file.read_bytes();digest.update(raw);n=0
 def take(fmt):
  global n
  out=struct.unpack_from('<'+fmt,raw,n);n+=struct.calcsize('<'+fmt);return out
 tag,num=take('ii')
 assert tag==0x414c5931 and 0<=num<=3000
 stats['tiles']+=1;stats['occupied_tiles']+=bool(num)
 for _ in range(num):
  pole=take('5f');x,y,nx,ny,h=pole
  assert part==(math.floor(x/1000),math.floor(y/1000)),(file,pole)
  assert 10.5<=h<=12 and abs(math.hypot(nx,ny)-1)<1e-5 and (x,y) not in posts
  posts[x,y]=pole
  seed,count,ends=take('iii')
  assert 0<=count<=2 and 0<=ends<=3 and 0<=seed<9973
  stats.update(poles=1,lights=int(seed%3!=0),transformers=int(seed%4==0))
  for _ in range(count):
   end=take('5f')
   assert 11.99<math.dist((x,y),end[:2])<42.01
   spans.append((pole,end))
  for _ in range(ends):
   X,Y,H=take('3f')
   assert 1.22<math.dist((x,y),(X,Y))<21. and 4.8<=H<=7.
   drops.append((X,Y))
 assert n==len(raw)
assert len(posts)==len(set(p for span in spans for p in span)) and all(posts[p[:2]]==p for pair in spans for p in pair)
stats.update(spans=len(spans),wall_drops=len(drops))
assert stats['tiles']==762 and digest.hexdigest()==report['data_sha256']
for k,v in stats.items():assert v==report['stats'][k],(k,v)
print(dict(stats),flush=True)
src=Path(sys.argv[1])/'public/data/seoul'
districts=json.loads((src/'manifest.json').read_bytes())['districts']
views=json.loads((root/'Reference/Metro/AlleyViews.json').read_bytes())
cloud=g.points(list(posts));assert len(views)==len(districts)==25
for boundary in districts:
 name=boundary['name'];shape=g.Polygon(boundary['ring'])
 assert int(g.covers(shape,cloud).sum())==report['districts'][name]>0
 site,=[v for v in views if v['district']==name]
 assert shape.covers(g.Point(site['at'])) and g.distance(cloud,g.Point(site['at'])).min()<16.
buildings=[];streets=[];width=[];source=hashlib.sha256();sites={v['road']:v for v in views};verified=set()
for file in sorted(db.glob('*.bin')):
 raw=(src/(file.stem+'.json')).read_bytes();source.update(raw);data=json.loads(raw)
 for a in data['buildings']:
  if len(a['ring'])>=3:buildings.append(g.Polygon(a['ring']))
 for road in data['roads']:
  if len(road['points'])<2:continue
  line=g.LineString([p[:2] for p in road['points']])
  streets.append(line);width.append(road['width']*.5)
  v=sites.get(road['id'])
  if v and line.distance(g.Point(v['at']))<.35 and road.get('name')==v['street']:verified.add(v['road'])
assert len(verified)==25 and source.hexdigest()==report['tiles_sha256']
bt=g.STRtree(buildings)
assert not bt.query(cloud,predicate='dwithin',distance=1.155).size
runs=g.linestrings([[a[:2],b[:2]] for a,b in spans])
assert not bt.query(runs,predicate='dwithin',distance=1.035).size
hits=bt.query(g.points(drops),predicate='dwithin',distance=.003)
assert len(np.unique(hits[0]))==len(drops)
rt=g.STRtree(streets);width=np.array(width)
margins=[]
for start in range(0,len(cloud),4000):
 p=cloud[start:start+4000];i,j=rt.query(p,predicate='dwithin',distance=max(width)+.5)
 margins.extend(g.distance(p[i],rt.geometries[j])-width[j])
print('Minimum edge margin',min(margins),'metres',flush=True)
assert min(margins)>.22
# Every column including its satellite prop must be clear of the full pedestrian path.
tree=g.STRtree(cloud);crossings=np.fromfile(root/'Content/Metro/crossings.bin','<f4',offset=8).reshape(-1,9)
for x,y,a,b,w,depth,left,right,tag in crossings:
 u=np.array([a,b]);v=np.array([-b,a]);p=np.array([x,y])
 for bank,walk in ((p-v*depth,left),(p+v*depth,right)):
  line=g.LineString([bank+u*min(-1.45,walk),bank+u*max(1.45,walk)])
  assert len(tree.query(line,predicate='dwithin',distance=1.5))==0
 for side in (-1,0,1):
  q=p+side*u
  assert len(tree.query(g.LineString([q-v*depth,q+v*depth]),predicate='dwithin',distance=1.5))==0
print(len(crossings),'pedestrian controls and both approaches verified.')
print('Verified all districts, named street coordinates, cable clearance, and wall endpoints.')
