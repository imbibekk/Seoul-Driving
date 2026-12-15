"""Check individual workbook coordinates and runtime eye positions against geometry."""
from pathlib import Path
import math,sys,json,hashlib,collections
import numpy as np
import shapely as sh
from PIL import Image
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
from breeze import breeze,dolly
scene=json.loads((root/'Reference/scene.json').read_text())
data=json.loads((root/'Reference/trees.json').read_text())
raw=np.memmap(root/'Reference/Hongdae.bin',mode='r',dtype='<f4').reshape(-1,3,5)
assert data['sheet']=='마포구'
rows={row:(road,k,lon,lat) for row,road,k,lon,lat in data['trees']}
assert len(rows)==len(data['trees'])==534
ids=set();found=set();points=[];indices=[];dist=[];heights=[];marks=[]
species=collections.Counter()
for rec in scene['plantings']:
 slot=rec['slot'];city=rec['source']=='Seoul'
 if city:
  row=rec['row']
  assert row in rows and row not in ids
  ids.add(row)
  road,k,lon,lat=rows[row]
 if slot is None:
  assert city and rec['reason'] in {'clearance','species'}
  continue
 model,x,y,z,yaw=scene['objects'][slot]
 assert slot not in found and model.startswith('Tree')
 found.add(slot)
 points.append((x,y));indices.append(slot);heights.append(z)
 if not city:
  assert rec['source'] in ('market layout','Exit 9 photo estimate')
  continue
 marks.append(len(points)-1)
 species[k]+=1
 assert model.startswith('Tree'+{'느티나무':'Zelkova','은행나무':'Ginkgo','양버즘나무':'Plane','이팝나무':'Broadleaf','벚나무류':'Broadleaf'}[k])
 # Independently invert the rotated map and compare in local metres.
 dx,dy=np.linalg.solve([[.730,-.683],[.683,.730]],[x,y])
 delta=math.hypot(dx-51.09-(lon-126.9235)*88355,dy-59.90-(37.5555-lat)*110990)
 assert delta<1.651,(row,delta)
 dist.append(delta)
assert found=={i for i,(m,*_) in enumerate(scene['objects']) if m.startswith('Tree')}
assert ids==set(rows) and len(found)==435 and len(marks)==417
print('Workbook trees',dict(species),'at source position',sum(e<.001 for e in dist),'maximum rounded shift',round(max(dist),2))
xy=np.asarray(points);d=np.linalg.norm(xy[:,None,:]-xy[None,:,:],axis=2)
assert np.min(d+1000*np.eye(len(xy)))>2.619
floor=np.concatenate([raw[o//60:o//60+n,:,:3] for name,parts in scene['groups'].items() if name.startswith('Ground_') for m,o,n in parts if m in ('Pavers','RedRoad')]).astype(float)
lookup=sh.STRtree(sh.polygons(floor[:,:,:2]))
def surface(pts):
 i,j=lookup.query(sh.points(pts),predicate='intersects')
 assert len(np.unique(i))==len(pts),(len(pts),np.setdiff1d(np.arange(len(pts)),i))
 p,q,r=floor[j].transpose(1,0,2);normal=np.cross(q-p,r-p)
 ground=p[:,2]-np.sum(normal[:,:2]*(pts[i]-p[:,:2]),axis=1)/normal[:,2]
 answer=np.zeros(len(pts));answer[i]=ground
 return answer
dz=surface(xy[marks])-np.array(heights)[marks]
assert max(abs(dz))<.09,max(abs(dz))
print('Mapped root and pavement height differences in metres',dz.min(),dz.max())
def get(name,materials):
 return np.concatenate([raw[o//60:o//60+n].reshape(-1,5) for m,o,n in scene['groups'][name] if m in materials])
for model in {scene['objects'][i][0] for i in found}:
 sprays=get(model,['Bud','Shade','Sun'])
 frames=get(model,['Bark','CastIron'])
 assert frames[:,2].min()<0 and sprays[:,2].min()>2.25
 uv=sprays[:,3:];pos=sprays[:,:3].astype(float)
 assert uv.min()>0 and uv.max()<1
 # Each quad has three vertices at the tip and three at its branch attachment.
 bases=(uv[:,1]*4)%1>.5
 assert np.mean(bases)==.5
 motion=scene['materials']['Bud']['breeze']
 phase=np.stack([breeze(pos,uv,k/24,motion) for k in range(25)])
 extent=np.linalg.norm(phase,axis=-1)
 assert extent[:,bases].max()<.000001 and .015<extent.max()<.042
 assert np.linalg.norm(np.diff(phase,axis=0),axis=-1).max()<.007
assert 'breeze' not in scene['materials']['Bark']
for name in ['Bud','Shade','Sun']:
 desc=scene['materials'][name]
 assert desc['breeze']==motion and desc['cutout']=='Canopy_Masks.png'
mask=np.asarray(Image.open(root/'Content/Seoul/Data/Canopy_Masks.png'))[:,:,0]
for tile in mask.reshape(4,512,4,512).transpose(0,2,1,3).reshape(-1,512,512):
 assert .06<np.mean(tile>127)<.75 and tile[:2].max()==tile[-2:].max()==0
for m,md5 in [('Diffuse','b6d5dcde10b7cd1b36d70cd33a34724a'),('Rough','b7a1aa42ecf0b30aba7f587769d13910'),('nor_gl','8ae9907be7ce562c11aab619615d30d4')]:
 assert hashlib.md5((root/('Content/Seoul/Data/Bark_'+m+'.jpg')).read_bytes()).hexdigest()==md5
print('Three bark maps, 16 cutouts, UV attachment and wind limits checked on every canopy')
eyes=np.loadtxt(sys.argv[1])
assert eyes.shape==(3,4)
cameras=scene['cameras']
for key,(x,y,yaw,pitch) in zip(['ginkgo','zelkova','grove'],eyes):
 name,eye,target,_=cameras[key]
 a,b,c=np.subtract(target,eye)
 assert math.dist([x,y],eye[:2])<1e-6 and abs(yaw-math.atan2(b,a))<1e-6
 assert abs(pitch-math.degrees(math.atan2(c,math.hypot(a,b))))<1.e-5
assert np.all(np.linalg.norm(eyes[:,None,:2]-xy,axis=2)>.94)
path=np.array([dolly(cameras,k)[0] for k in range(144)])
allpoints=np.vstack([eyes[:,:2],path[:,:2]])
assert np.linalg.norm(allpoints[:,None,:]-xy,axis=2).min()>1.08
ground=surface(allpoints)
assert np.all((1.48<path[:,2]-ground[3:])&(path[:,2]-ground[3:]<1.95))
print('Three playable starts match shared view directions. Both dolly paths stay on pavement.')
