"""Compare map heights against the generated roof triangles and replay the tour."""
from pathlib import Path
import json,math,sys
import numpy as np
import shapely as sh

root=Path(__file__).resolve().parents[1]
ref=root/'Reference'
scene=json.loads((ref/'scene.json').read_text())
osm=json.loads((ref/'hongdae.json').read_text())
inventory=json.loads((ref/'heights.json').read_text())
assert inventory['sha256']==osm['sha256']
assert set(inventory['metres'])==set(scene['tower_heights'])
assert len(inventory['metres'])==36
a=np.memmap(ref/'Hongdae.bin',dtype='<f4',mode='r').reshape(-1,3,5)
groups=scene['groups']
def faces(names,items=None):
 return np.concatenate([a[o//60:o//60+n] for group in names for m,o,n in groups[group] if items is None or m in items])
def loc(q):
 x,y=q[0]+51.09,q[1]+59.9
 return .730*x-.683*y,.683*x+.730*y
foot={str(i):sh.Polygon(list(map(loc,p))).simplify(.12).buffer(0) for p,l,i,k in osm['buildings'] if str(i) in inventory['metres'] or i==842095635}
blocks=[k for k in groups if k.startswith('Block_')]
default=faces(blocks,['Stone'])[:,:,:3]
planes=default[np.ptp(default[:,:,2],axis=1)<.0001]
towers={'842095637':'MercurePodium','612473483':'LotteSuites','298530915':'CubeCrown'}
for i,tag in inventory['metres'].items():
 base,height=scene['tower_heights'][i];assert height==tag
 data=planes if i not in towers else faces([towers[i]])[:,:,:3]
 at=data[np.max(abs(data[:,:,2]-(base+tag)),axis=1)<.0001]
 assert len(at),i
 roof=sh.union_all(sh.polygons(at[:,:,:2]))
 assert sh.intersection(foot[i],roof).area>.3*foot[i].area,(i,roof.area,foot[i].area)
# The outer way is the podium, so its common elevation must not be generated
# by a second random-height facade generator.
for i in [*towers,'842095635']:
 inside=sh.contains_xy(foot[i].buffer(-.45),planes[:,:,0].mean(1),planes[:,:,1].mean(1))
 assert not inside.any(),i
assert foot['842095635'].intersection(foot['842095637']).area>990
z=scene['tower_heights']['842095637'][0]
v=faces(['MercurePodium'],['Satin'])[:,:,:3]
low=v[np.max(abs(v[:,:,2]-z-17.4),axis=1)<.0001]
assert abs(sh.union_all(sh.polygons(low[:,:,:2])).area-foot['842095635'].area)<.02
for name in ('MercureFolds','LotteSuites','CubeRetail','MercurePodium'):
 pieces={m for m,o,n in groups[name]}
 assert 'ShopGlass' in pieces and ('HotelType' in pieces or 'Drapery' in pieces)
panels=faces(['MercureFolds'],['SunScreen'])
assert len(panels)>2500 and np.ptp(panels[:,:,1])>1.
print('36 roof heights and the two levels of the Mercure footprint agree with the scene')
# Verify per-frame lens and safe distance to both asphalt and the sidewalk.
track=np.loadtxt(sys.argv[1])
assert track.shape==(193,7) and np.isfinite(track).all()
for frame,key in zip([0,48,96,144],['hongik','lotte','ambassador','arcade']):
 _,eye,look,mm=scene['cameras'][key]
 np.testing.assert_allclose(track[frame],eye+look+[mm],atol=1.e-6)
 limit=.28 if frame==0 else .065
 assert np.max(np.linalg.norm(np.diff(track[frame:frame+48,:3],axis=0),axis=1))<limit
floor=faces([k for k in groups if k.startswith('Ground_')],['Pavers','Asphalt'])[:,:,:3].astype('f8')
tree=sh.STRtree(sh.polygons(floor[:,:,:2]))
i,j=tree.query(sh.points(track[:,:2]),predicate='intersects')
assert len(set(i))==len(track)
p,q,r=floor[j].transpose(1,0,2)
n=np.cross(q-p,r-p)
height=p[:,2]-np.sum(n[:,:2]*(track[i,:2]-p[:,:2]),axis=1)/n[:,2]
gap=track[i,2]-height
assert gap.min()>1.52 and gap.max()<2.19,(gap.min(),gap.max())
last=gap[i==192]
assert np.max(abs(last-1.65))<.015,last
spots=np.array([[x,y] for name,x,y,*_ in scene['objects'] if name.startswith('Tree')])
nearest=np.min(np.linalg.norm(track[:,None,:2]-spots,axis=2))
assert nearest>.95,nearest
fleet=np.loadtxt(sys.argv[2]).reshape(240,100,7)[:192,80:]
assert np.all(fleet[:,:,0]==-1)
vehicles=[name for name,*_ in scene['objects'] if name.startswith(('Car','Bus'))]
length=np.array([5.38 if k=='Bus' else 2.35 for k in vehicles])
width=np.array([1.31 if k=='Bus' else 1.03 for k in vehicles])
xy=track[:192,None,:2]
margin=np.maximum(abs(fleet[:,:,1]-xy[:,:,0])-length,abs(fleet[:,:,2]-xy[:,:,1])-width)
assert margin.min()>.5,margin.min()
print('All 192 sampled camera poses clear traffic and trunks. Final eye height in metres',round(float(last[0]),4))
