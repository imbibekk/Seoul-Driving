"""Check camera height, foreground clearance, sign orientation and mapped shop placement."""
from pathlib import Path
import json,math,sys,numpy as np,shapely as sh
root=Path(__file__).resolve().parents[1]
scene=json.loads((root/'Reference/scene.json').read_text())
osm=json.loads((root/'Reference/hongdae.json').read_text())
mesh=np.memmap(root/'Reference/Hongdae.bin',dtype='<f4',mode='r').reshape(-1,3,5)
track=np.loadtxt(sys.argv[1])
crowd=np.loadtxt(sys.argv[2]).reshape(240,100,7)
assert track.shape==(145,7)
for first,name in [(0,'alley'),(48,'passage')]:
 key,eye,aim,lens=scene['cameras'][name]
 assert np.allclose(track[first],[*eye,*aim,lens])
assert np.allclose(track[-1,:2],scene['cameras']['turn16'][1][:2])
assert np.allclose(track[-1,3:5],scene['cameras']['turn16'][2][:2])
for shot in (track[:48],track[48:96],track[96:]):
 assert np.linalg.norm(np.diff(shot[:,:3],axis=0),axis=1).max()<.153
 assert np.max(abs(np.diff(shot[:,6])))<.153
def local(q):
 x,y=q[0]+51.09,q[1]+59.9
 return .73*x-.683*y,.683*x+.73*y
roads={i:sh.LineString(list(map(local,p))) for p,w,n,one,i,k,t in osm['roads'] if i in (612473482,299404407,691178571)}
junction=roads[612473482].intersection(roads[299404407])
assert junction.distance(roads[691178571])<.001
assert roads[612473482].buffer(3.001).covers(sh.MultiPoint(track[:,:2]))
assert all(np.min(np.linalg.norm(crowd[:144,i,1:3]-track[:144,:2],axis=1))>1.1 for i in range(80))
def pieces(groups,materials=None):
 return np.concatenate([mesh[o//60:o//60+c] for g in groups for m,o,c in scene['groups'][g] if not materials or m in materials])
shop=sh.Polygon(next(list(map(local,p)) for p,h,i,k in osm['buildings'] if i==690857948))
assert shop.covers(sh.Point(-13.52,-79.69))
glass=pieces(['Ssaep25'],['ShopGlass'])
centres=glass.mean(axis=1)
assert np.max(sh.distance(shop.exterior,sh.points(centres[:,:2])))<.089
# UVs increase to the right in the local camera, and V increases downward.
for name in ('Ssaep25','DonggyoStores','ServicePoles','CrossStreet'):
 p=pieces([name],['Box25','ArcadeType','Lattice25'])
 assert p[:,:,3:].min()>=0 and p[:,:,3:].max()<=1
 a,b,c=p.transpose(1,0,2)
 d=b-a;e=c-a
 assert np.all(d[:,3]*e[:,4]-e[:,3]*d[:,4]>0),name
 assert np.allclose(d[:,2],0) or np.all(d[:,2]*d[:,4]<=0)
ground=pieces([k for k in scene['groups'] if k.startswith('Ground_')],['Asphalt'])[:,:,:3].astype(float)
def heights(xy):
 p,t=sh.STRtree(sh.polygons(ground[:,:,:2])).query(sh.points(xy),predicate='intersects')
 assert len(set(p))==len(xy)
 a,b,c=ground[t].transpose(1,0,2)
 n=np.cross(b-a,c-a)
 z=np.full(len(xy),-np.inf)
 np.maximum.at(z,p,a[:,2]-np.sum(n[:,:2]*(xy[p]-a[:,:2]),axis=1)/n[:,2])
 return z
level=heights(track[:,:2])
height=track[:,2]-level
print('Camera heights',height.min(),height.max(),'handoff offset',height[-1]-1.65)
assert 1.52<height.min()<=height.max()<1.92
assert abs(level[-1]+3.094517656774)<.001 and abs(height[-1]-1.65)<.034
yellow=pieces(['CrossStreet'],['LaneYellow'])[:,:,:3].reshape(-1,3)
assert abs(yellow[:,2]-heights(yellow[:,:2])-.0024).max()<.00014
solid=pieces(['Ssaep25','DonggyoStores','ServicePoles','CrossStreet','Flagship151','ElandPodium','Shoopen'])[:,:,:3]
p,t=sh.STRtree(sh.polygons(solid[:,:,:2])).query(sh.points(track[:,:2]),predicate='dwithin',distance=.51)
assert not np.any((solid[t,:,2].max(axis=1)-level[p]>.38)&(solid[t,:,2].min(axis=1)-level[p]<1.95))
print('Six seconds, 144 frames, open arrival, map junction, door plane, paint projection and outward reading direction passed')
# Each blade has two copies of the same art on opposite sides of a 23 cm case.
# Winding and UV orientation must both face the reader on that side.
nr=0
for key in ('Ssaep25','DonggyoStores'):
 quads=pieces([key],['Box25']).reshape(-1,2,3,5)
 centers=quads[:,:,:,:3].mean(axis=(1,2))
 for j in range(len(quads)):
  delta=centers[j]-centers
  for k in np.where(abs(np.linalg.norm(delta,axis=1)-.230)<.001)[0]:
   if k<=j or not np.array_equal(quads[k,:,:,3:],quads[j,:,:,3:]):continue
   for n,s in [(j,1),(k,-1)]:
    a,b,c=quads[n,0,:,:3]
    normal=np.cross(b-a,c-a)
    assert np.dot(normal,delta[k]*s)/np.linalg.norm(normal)>.2299
   nr+=1
assert nr==8,nr
print('Both sides of all eight projecting lightboxes face outward')
