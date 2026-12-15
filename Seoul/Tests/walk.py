"""Check the positions and walking mesh data in the archive, independent of the generator."""
from pathlib import Path
import math,struct,json
import numpy as np,shapely as sh
root=Path(__file__).resolve().parents[1]
d=json.loads((root/'Reference/scene.json').read_text())
mesh=np.fromfile(root/'Reference/Hongdae.bin','<f4').reshape(-1,3,5)
static=[sh.Point(x,y) for name,x,y,z,ang in d['objects'] if name.startswith('Local')]
persons=iter([(name,x,y,z,heading) for name,x,y,z,heading in d['objects'] if name.startswith('Stroll')])
trees=[sh.Point(x,y) for name,x,y,z,a in d['objects'] if name.startswith('Tree')]
routes=[];traces=[]
with (root/'Content/StreetData/walk.bin').open('rb') as f:
 magic,clips,npath=struct.unpack('<4sII',f.read(12))
 assert magic==b'HDW1' and clips==5 and npath==11
 for i in range(clips):
  model,nv,nf,nkeys,stride=struct.unpack('<IIIIf',f.read(20))
  u=np.fromfile(f,'<f4',2*nv).reshape(-1,2)
  idx=np.fromfile(f,'<u2',3*nf).reshape(-1,3)
  xyz=np.fromfile(f,'<i2',nv*3*nkeys).reshape(nkeys,nv,3)/12000
  normals=np.fromfile(f,'i1',nv*3*nkeys).reshape(nkeys,nv,3)/127
  assert np.isfinite(u).all() and idx.max()<nv and nkeys==33
  assert np.percentile(np.linalg.norm(normals,axis=2),1)>.97
  assert np.max(abs(xyz[:32,:,2].min(1)))<.001
  for phase in (3,19):
   part=d['groups']['Stroll%d_%d'%(model,phase)]
   mat,off,n=part[0]
   assert mat=='Local'+str(model) and n==nf
   assert np.max(abs(mesh[off//60:off//60+n,:,:3]-xyz[phase,idx]))<.00005
  # During mid-stance the sole should stay planted as the body moves.
  sole=(xyz[-1,:,2]<.04)&(xyz[-1,:,1]>.04)
  assert sole.sum()>10
  lock=xyz[4:13,sole,0]+np.arange(4,13)[:,None]*stride/32
  assert np.ptp(lock,axis=0).max()<.001
  assert np.max(np.linalg.norm(np.roll(xyz[:32],1,axis=0)-xyz[:32],axis=2))<.19
 for j in range(npath):
  count,n,length,pace=struct.unpack('<IIff',f.read(16))
  points=np.fromfile(f,'<f4',3*count).reshape(-1,3)
  route=sh.LineString(np.vstack([points,points[0]])[:,:2])
  assert route.is_simple and abs(route.length-length)<.1
  assert min(route.distance(ob) for ob in trees)>.85
  assert min(route.distance(ob) for ob in static)>.81
  for other in routes:assert route.distance(other)>.96
  routes.append(route);traces.append(points)
  for k in range(n):
   model,s,phase=struct.unpack('<Iff',f.read(12))
   name,x,y,z,heading=next(persons)
   assert name=='Stroll%d_%d'%(model,round(phase*32))
   f0=s*count/length;a=int(f0);t=f0-a
   p=points[a]*(1-t)+points[(a+1)%count]*t
   assert math.dist(p,(x,y,z))<.005
 assert next(persons,None) is None and not f.read()
print('Walk cycles verified against ten static pose meshes, five models and eleven paths')

# Test sampled sidewalk elevations against the actual triangulated pavement.
src=np.concatenate([mesh[o//60:o//60+n,:,:3] for name,parts in d['groups'].items() if name.startswith('Ground_') for m,o,n in parts if m in ('Pavers','RedRoad','R2')])
triangles=sh.polygons(src[:,:,:2])
index=sh.STRtree(triangles)
for j,trace in enumerate(traces):
 p,t=index.query(sh.points(trace[:,:2]),predicate='intersects')
 poly=src[t];a,b,c=poly[:,0],poly[:,1],poly[:,2]
 u=np.cross(b-a,c-a)
 h=trace[p,2]-a[:,2]+np.sum((trace[p,:2]-a[:,:2])*u[:,:2],axis=1)/u[:,2]
 assert len(set(p))==len(trace) and abs(h).max()<.04
for key in ['Topline148','Scarlet148','Sport148','Stage152','Nine152','CrossStreet','Ssaep25','DonggyoStores','ServicePoles','Bikes151','Flagship151','FlagFloor','Eland153','ElandPodium','Shoopen','ShoeDisplays','MallLink','Exit9','PalaceFront','PalaceEntry','PalaceShop','PalaceShelves','Palais','Mirae166','Street','Exit8','NightFrames','RedRoadFurniture','MarketRow']+[k for k in d['groups'] if k.startswith('Frontage_')]:
 src=np.concatenate([mesh[o//60:o//60+n,:,:3] for m,o,n in d['groups'][key] if m not in ('RoadMark','Yellow') or key!='RedRoadFurniture'])
 tree=sh.STRtree(sh.polygons(src[:,:,:2]))
 for j,trace in enumerate(traces):
  p,t=tree.query(sh.points(trace[:,:2]),predicate='dwithin',distance=.46)
  if len(p)==0:continue
  heights=src[t,:,2]-trace[p,2,None]
  overlaps=(heights.max(1)>.07)&(heights.min(1)<1.82)
  assert not any(overlaps),(key,j,trace[p[overlaps][0]],src[t[overlaps][0]])
print('All',sum(map(len,traces)),'walk samples lie over paving and clear the entry structures')
