"""Trace the C++ storefront route over the exported UE triangles in both directions."""
import numpy as np,json,shapely as sh,sys,math
from pathlib import Path
root=Path(__file__).resolve().parents[1]
doc=json.loads((root/'Reference/scene.json').read_text())
buf=np.fromfile(root/'Reference/Hongdae.bin','<f4').reshape(-1,3,5)
route=np.loadtxt(sys.argv[1]);take=np.loadtxt(sys.argv[2])
assert route.ndim==2 and set(route[:,0])=={10,15,24,30,60,144}
assert take.shape==(216,4)
assert np.allclose(take[:,:2],route[route[:,0]==24,:][0:216,1:3])
assert {'PalaceEntry','PalaceShop','PalaceShelves','PalaceFront'}<=doc['groups'].keys()
assert doc['materials']['ShopGlass']['opacity']<.2
obstacles=[];floors=[];instanced={o[0] for o in doc['objects']}
for group,parts in doc['groups'].items():
 if group in instanced:continue
 for key,offset,count in parts:
  src=buf[offset//60:offset//60+count,:,:3]
  lo=src.min(1);hi=src.max(1)
  region=(hi[:,0]>22.8)&(lo[:,0]<30.92)&(lo[:,1]<16.42)&(hi[:,1]>4.5)&(lo[:,2]<3.97)&(hi[:,2]>.51)
  if not np.any(region):continue
  xyz=src[region].astype(float)
  if group.startswith('Ground_'):
   a,b,c=xyz.transpose(1,0,2)
   normals=np.cross(b-a,c-a)
   assert np.max(np.linalg.norm(normals[:,:2],axis=1)/normals[:,2])<.14
   # Ground triangles are sampled at the feet. Across the swept footprint
   # the change in height is less than 6 cm on this piece of pavement.
  else:obstacles.append(xyz)
  if group.startswith('Ground_') or group in ('PalaceEntry','PalaceShop'):
   a,b,c=xyz.transpose(1,0,2)
   up=np.cross(b-a,c-a)[:,2]>1.e-7
   if np.any(up):floors.append(xyz[up])
  if key in ('RetailPrint','RetailLetter'):
   assert buf[offset//60:offset//60+count,:,3:].min()>=0 and buf[offset//60:offset//60+count,:,3:].max()<=1
def surface(src,xy):
 sel=sh.STRtree(sh.polygons(src[:,:,:2]))
 p,t=sel.query(sh.points(xy),predicate='intersects')
 a,b,c=src[t].transpose(1,0,2)
 n=np.cross(b-a,c-a)
 z=a[:,2]-np.sum((xy[p]-a[:,:2])*n[:,:2],axis=1)/n[:,2]
 high=np.full(len(xy),-1.e6)
 np.maximum.at(high,p,z)
 assert np.all((high>.5)&(high<1.85)),(xy[high.argmax()],high.max(),xy[high.argmin()],high.min())
 return high
floors=np.concatenate(floors)
src=np.concatenate(obstacles)
tree=sh.STRtree(sh.polygons(src[:,:,:2]))
for hz in np.unique(route[:,0]):
 xy=route[route[:,0]==hz,1:3]
 line=sh.LineString(xy)
 assert 33.<line.length<36.
 for name,x,y,*_ in doc['objects']:
  if name.startswith(('Tree','Local')):assert line.distance(sh.Point(x,y))>.68,(name,x,y)
 path=sh.get_coordinates(sh.line_interpolate_point(line,np.arange(0,line.length,.024)))
 high=surface(floors,path)
 delta=np.diff(high)
 assert abs(delta).max()<.212, (path[abs(delta).argmax()],abs(delta).max())
 assert (delta>.09).sum()==5 and (delta<-.09).sum()==5
 assert np.allclose(high[path[:,1]>10.44],1.84,atol=.0031)
 # Swept square halfwidth .26 m. Include corner and substep travel.
 p,t=tree.query(sh.points(path),predicate='dwithin',distance=.396)
 h=src[t,:,2]-high[p,None]
 blocked=(h.max(1)>.389)&(h.min(1)<1.82)
 if any(blocked):
  i=np.flatnonzero(blocked)[0];raise AssertionError((path[p[i]],high[p[i]],src[t[i]]))
print('Five treads up and down, 2.56 m doorway, clear player volume at six rates')
eye=surface(floors,take[:,:2])
if len(sys.argv)>3:np.savetxt(sys.argv[3],eye,fmt='%.8f')
