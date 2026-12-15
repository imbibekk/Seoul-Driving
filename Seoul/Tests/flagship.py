"""Test 151 collision and rendering constraints against the shipped mesh stream."""
from pathlib import Path
import sys,json,math
import numpy as np
import shapely as sh
from PIL import Image
root=Path(__file__).resolve().parents[1]
d=json.loads((root/'Reference/scene.json').read_text())
mesh=np.memmap(root/'Reference/Hongdae.bin',dtype='<f4',mode='r').reshape(-1,3,5)
osm=json.loads((root/'Reference/hongdae.json').read_text())
def local(q):
 x=q[0]+51.09;y=q[1]+59.9
 return .73*x-.683*y,.683*x+.73*y
outline=sh.Polygon([local(q) for q in next(p for p,l,i,k in osm['buildings'] if i==691173601)])
def section(group,material=None):
 return np.concatenate([mesh[o//60:o//60+n] for m,o,n in d['groups'][group] if not material or material==m])
for group in ['FlagFloor','FlagCourt','FlagSalon','FlagEditions']:
 v=section(group)[:,:,:3].reshape(-1,3)
 assert outline.covers(sh.box(*v[:,:2].min(0),*v[:,:2].max(0))),group
for label in ['Zine151','Panel151','Print151']:
 with Image.open(root/'Content/Seoul/Data'/d['materials'][label]['tex']) as im:
  assert im.width==im.height>=1024
 samples=np.concatenate([section(g,label) for g,rows in d['groups'].items() if any(k==label for k,o,n in rows)])
 uv=samples[:,:,3:]
 assert uv.min()>=0 and uv.max()<=1
 if label=='Print151':
  xyz=samples[:,:,:3].reshape(-1,3)
  assert np.allclose(np.ptp(xyz,axis=0),[16.012,0,12.754],atol=.002)
  assert xyz[:,2].max()<section('Vega151')[:,:,2].min()
assert all('Hide151_'+str(i) in {m for m,o,c in d['groups']['FlagSalon']} for i in range(8))
assert d['materials']['ShopGlass']['opacity']<.25
# Clip to the sidewalk, shop and court. Instance meshes use a separate coordinate frame.
fixed=[];floors=[];slabs=[]
instanced={n for n,*_ in d['objects']}|set(d['wear'].values())
for group,parts in d['groups'].items():
 if group in instanced or group.startswith(('Local','Stroll','Car','Bus','Tree','Wear')):continue
 for m,o,n in parts:
  p=mesh[o//60:o//60+n,:,:3]
  lo=p.min(1);hi=p.max(1)
  region=((hi>[-27.7,-51.3,-2.186])&(lo<[-12.03,-37.61,.58])).all(1)
  if not region.any():continue
  p=p[region].astype(float)
  fixed.append(p)
  a,b,c=p.transpose(1,0,2)
  up=(np.cross(b-a,c-a)[:,2]>1.e-7)&(p[:,:,2].max(1)<-.90)
  if up.any():floors.append(p[up])
  if group=='FlagFloor' or group.startswith('Ground_'):slabs.append(p[up])
floors=np.concatenate(floors)
solid=np.concatenate(fixed)
index=sh.STRtree(sh.polygons(floors[:,:,:2]))
barriers=sh.STRtree(sh.polygons(solid[:,:,:2]))
# The display truss and the edge of the base rail intentionally enter the opening.
slab_index=sh.STRtree(sh.polygons(np.concatenate(slabs)[:,:,:2]))
assert len(slab_index.query(sh.box(-19.134,-49.032,-14.133,-44.043),predicate='intersects'))==0
def surface(xy):
 p,t=index.query(sh.points(xy),predicate='intersects')
 a,b,c=floors[t].transpose(1,0,2)
 n=np.cross(b-a,c-a)
 h=a[:,2]-np.sum(n[:,:2]*(xy[p]-a[:,:2]),axis=1)/n[:,2]
 high=np.full(len(xy),-100.)
 np.maximum.at(high,p,h)
 assert np.all((high>-2.19)&(high<-1.637)),(xy[high.argmax()],high.max(),xy[high.argmin()],high.min())
 return high
route=np.loadtxt(sys.argv[1])
assert set(route[:,0])=={10,15,24,30,60,144}
for rate in sorted(set(route[:,0])):
 steps=route[route[:,0]==rate]
 xy=steps[:,1:3]
 line=sh.LineString(xy)
 for n,x,y,z,yaw in d['objects']:
  if n.startswith(('Local','Tree')):assert line.distance(sh.Point(x,y))>.65,(n,x,y)
 pts=sh.get_coordinates(sh.line_interpolate_point(line,np.arange(0,line.length,.022)))
 high=surface(pts)
 delta=np.diff(high)
 assert abs(delta).max()<.243 and (delta>.09).sum()==2 and (delta<-.09).sum()==2
 assert np.max(abs(high[pts[:,1]<-42.2]+1.68))<.01
 # A 26 cm half-width player box sweeps each substep. Include its corners,
 # step distance and tolerance while preserving the 39 cm riser clearance.
 p,t=barriers.query(sh.points(pts),predicate='dwithin',distance=.398)
 h=solid[t,:,2]-high[p,None]
 blocked=(h.max(1)>.389)&(h.min(1)<1.82)
 if blocked.any():
  idx=blocked.argmax()
  raise AssertionError((rate,pts[p[idx]],high[p[idx]],solid[t[idx]]))
 assert len(steps[steps[:,5]>0])==2
 for j,key in enumerate(['leather','atrium'],1):
  x,y,yaw,pitch=steps[steps[:,5]==j,1:5][0]
  _,(u,v,h),(a,b,c),_=d['cameras'][key]
  assert math.hypot(x-u,y-v)<.111 and abs(surface(np.array([[x,y]]))[0]+1.65-h)<.008
  assert abs(math.remainder(yaw-math.atan2(b-y,a-x),2*math.pi))<.008
  assert abs(pitch-math.degrees(math.atan2(c-h,math.hypot(a-x,b-y))))<.36
 print('151 swept path',int(rate),'Hz',round(line.length,2),'m, max step',round(abs(delta).max(),3))
print('151 checks passed for shop footprint, wrap, textures, court opening, two doorside steps and both interior stops')
