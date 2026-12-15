"""Validate authored scene, binary boundaries, labels, materials, poses and gameplay clearances."""
import json,struct,math,collections
from pathlib import Path
import numpy as np
import shapely as sh
root=Path(__file__).resolve().parents[1];ref=root/'Reference'
d=json.loads((ref/'scene.json').read_text());osm=json.loads((ref/'hongdae.json').read_text())
assert json.loads((root/'Seoul.uproject').read_text())['Modules'][0]['Name']=='Seoul'
buf=np.fromfile(ref/'Hongdae.bin',dtype='<f4').reshape(-1,3,5)
assert np.isfinite(buf).all()
a=buf[:,:,:3]
n=np.cross(a[:,1]-a[:,0],a[:,2]-a[:,0])
assert np.min(np.linalg.norm(n,axis=1))>1.e-7
p=0;groups=d['groups'];used=set()
for name,parts in groups.items():
 assert len(parts)>0
 for mat,offset,count in parts:
  assert offset==60*p and count>0 and mat in d['materials'],(name,mat,p)
  if name.startswith('Ground_'):assert (n[p:p+count,2]>0).all()
  if mat in ('Wayboard','Wrap8','Mapo8','Soffit8','Board','Destination','Screen','Ribbon','Wayfinding','Metro','Letters','ShopSign','FlagSign','RoadMark','Price'):
   uv=buf[p:p+count,:,3:]
   assert uv.min()>=0 and uv.max()<=1,(name,mat,uv.min(),uv.max())
  used.add(mat);p+=count
assert p==len(buf)
assert len([g for g in groups if g.startswith('Frontage_')])==19
assert {'MarketRow','RedRoadFurniture','Exit9','Exit8','NightFrames','Street','CarWhite','CarPaint','CarTaxi','Bus'}<=set(groups)
for m in d['materials'].values():
 if m['tex']:assert (root/'Content/Seoul/Data'/m['tex']).is_file()
 if 'surface' in m:
  assert not m['pbr']
  for filename in m['surface'].values():assert (root/'Content/Seoul/Data'/filename).is_file()
 if m['pbr']:
  for suffix in ['_nor_gl.jpg','_Rough.jpg']:assert (root/'Content/Seoul/Data'/(m['pbr']+suffix)).is_file()
for obj,*params in d['objects']:assert obj in groups and all(math.isfinite(q) for q in params)
def local(q):
 x=q[0]+51.09;y=q[1]+59.90
 return (.730*x-.683*y,.683*x+.730*y)
n9=next(local(q) for q in osm['exits'] if q[2]==9 and abs(q[0]+51)<1)
n8=next(local(q) for q in osm['exits'] if q[2]==8 and abs(q[0]-55)<1)
assert math.dist(n9,(0,0))<.01 and math.dist(n8,(142,3.72))<.2
b=[sh.Polygon(list(map(local,p))) for p,l,i,k in osm['buildings']]
idx=sh.STRtree(b)
for x,y in [(-51,-6),(142,3.72),(-5.28,99.44),(62.49,88.45),(-198.82,355.21)]:
 pt=sh.Point(x,y);assert pt.distance(b[idx.nearest(pt)])>1.25
for road in [sh.LineString([(-152,278),(-152,-5.85)]),sh.LineString([(-152,-5.85),(132.37,-5.85)])]:
 assert road.distance(b[idx.nearest(road)])>3.
grade=np.fromfile(root/'Content/StreetData/grade.bin',dtype='<f4').reshape(501,601)
assert np.isfinite(grade).all() and abs(grade[250,300])<.001
assert len((root/'Content/StreetData/edges.csv').read_text().splitlines())>300
print('Checked',len(buf),'nondegenerate triangles,',len(groups),'mesh groups,',len(d['objects']),'instances,',len(d['lights']),'lights,',len(used),'used materials')
print('Exit 9 and 8 anchors, courier centerline clearance and three viewpoint building clearances passed')

assert {'Eland153','Paradise','Palais','Mirae166','HongdaePlatformEast','HongdaePlatformWest','BusLane','SinchonApproach'}<=set(groups)
def vertices(group):
 return np.concatenate([a[o//60:o//60+c].reshape(-1,3) for m,o,c in groups[group]])
bus=vertices('Bus')
half=max(abs(bus[bus[:,2]<2,1]))
mirrors=max(abs(bus[:,1]))
lanes=[]
for sx,sy,x0,x1,y,direction in d['platforms']:
 assert any(math.dist(local(q),(sx,sy))<.001 and '271' in q[3] and q[4] for q in osm['stops'])
 name='HongdaePlatform'+('East' if direction>0 else 'West')
 v=vertices(name)
 assert x0<sx<x1 and (v[:,0].max()<162.7 or v[:,0].min()>167.3)
 _,_,lane,speed,dock=next(r.split(',') for r in (root/'Content/StreetData/traffic.csv').read_text().splitlines() if r.startswith('Bus,') and float(r.split(',')[3])*direction>0)
 assert abs(float(dock)-sx)<.001
 lane=float(lane);lanes.append(lane)
 clearance=((v[:,1]-lane)*direction).min()
 assert clearance-half>.08 and clearance-mirrors>.01
 print(name,'body and mirror clearance in meters',round(float(clearance-half),3),round(float(clearance-mirrors),3))
assert abs(lanes[0]-lanes[1])-2*mirrors>.1
surfaces=[m['surface'] for m in d['materials'].values() if 'surface' in m]
assert len(surfaces)==43 and len(set(s['packed'] for s in surfaces))==len(set(s['normal'] for s in surfaces))==11
assert len(d['cameras'])==len(set(c[0] for c in d['cameras'].values()))==60
for name,(x,y,z),target,lens in d['cameras'].values():
 assert 1.5<z-grade[250+round(y*.5),300+round(x*.5)]<3 and 20<=lens<=50,name
 assert math.dist((x,y,z),target)>5
 for sx,sy,x0,x1,py,direction in d['platforms']:
  if name=='Platform271' and direction<0:
   assert x0+.5<x<x1-.5 and .62<y-py<1.01
   assert min(math.hypot(x-ox,y-oy) for who,ox,oy,*_ in d['objects'] if who.startswith('Local'))>.5
   continue
  assert not(x0<x<x1 and abs(y-py)<1.5),name
print('All sixty shared camera poses verified against ground and platform extents')
