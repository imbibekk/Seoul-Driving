"""Read the accessory and crowd streams independently of the mesh generator."""
from pathlib import Path
import json,struct
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parents[1]
data=root/'Content/StreetData'
scene=json.loads((root/'Reference/scene.json').read_text())
mesh=np.memmap(root/'Reference/Hongdae.bin',mode='r',dtype='<f4').reshape(-1,3,5)
def decode(fp):
 i,n,m,frames,stride=struct.unpack('<IIIIf',fp.read(20))
 assert frames==33 and n<65536 and m>100
 uv=np.fromfile(fp,'<f4',2*n).reshape(-1,2)
 ids=np.fromfile(fp,'<u2',3*m).reshape(-1,3)
 xyz=np.fromfile(fp,'<i2',frames*n*3).reshape(frames,n,3)/12000.
 normals=np.fromfile(fp,'i1',frames*n*3).reshape(frames,n,3)/127.
 assert ids.max()<n and np.percentile(np.linalg.norm(normals[:,np.unique(ids)],axis=2),1)>.96
 return i,stride,uv,ids,xyz
bodies={}
with (data/'walk.bin').open('rb') as f:
 f.seek(12)
 for j in range(5):
  model,stride,uv,ids,body=decode(f)
  bodies[model]=stride,body
with (data/'gear.bin').open('rb') as f:
 magic,count=struct.unpack('<4sI',f.read(8))
 assert magic==b'HDG1' and count==9
 styles=[decode(f) for _ in range(count)]
 assert struct.unpack('<I',f.read(4))[0]==80
 assignment=list(f.read())
 assert len(assignment)==80
seen=set();k=0
for slot,(key,*_) in enumerate(scene['objects']):
 name=scene['wear'].get(str(slot))
 if key.startswith('Stroll'):
  j=assignment[k];k+=1
  assert (name is None)==(j==255)
  if name:assert name=='Wear%d_%s'%(j,key.split('_')[1])
 elif name:assert key.startswith('Local') and name.endswith('_32')
 if name is None:continue
 j,phase=map(int,name[4:].split('_'))
 model,stride,uv,ids,xyz=styles[j]
 assert scene['outfits'][str(slot)].split('_')[0]=='Local%d'%model
 if name in seen:continue
 seen.add(name)
 (material,offset,n),=scene['groups'][name]
 assert material=='Carry' and n==len(ids)
 a=mesh[offset//60:offset//60+n]
 assert np.max(abs(xyz[phase,ids]-a[:,:,:3]))<.00005
 assert np.array_equal(uv[ids],a[:,:,3:])
assert k==80 and len(seen)==25 and len(scene['wear'])==103
assert seen=={key for key in scene['groups'] if key.startswith('Wear')}
for model,stride,uv,ids,xyz in styles:
 pace,body=bodies[model]
 assert pace==stride and 0<uv.min()<uv.max()<1
 assert np.max(np.linalg.norm(xyz[:-1]-np.roll(xyz[:-1],1,axis=0),axis=2))<.034
 # The upper head and headset follow the same rigid turn. Test the
 # change in distance between a body and gear vertex over a full stride.
 h=body[-1,:,2].max()
 top=np.argmax(body[-1,:,2])
 pick=np.flatnonzero(xyz[-1,:,2]>h*.897)
 assert len(pick)>20
 delta=xyz[:,pick]-body[:,top,None]
 assert np.ptp(np.linalg.norm(delta,axis=2),axis=0).max()<.00027
print('All 103 accessories match their owners. 25 static meshes match the runtime data across nine sets.')
# Verify both metric faces, their upright orientation and the numbered
# exit positions in the final texture after its resize for the GPU.
(key,off,count),=[i for i in scene['groups']['Exit9'] if i[0]=='StreetGuide']
a=mesh[off//60:off//60+count].reshape(2,6,5)
for face in a:
 assert abs(np.ptp(face[:,2])-1.549)<.0001
 assert abs(np.linalg.norm(face[0,:2]-face[1,:2])-1.01)<.0005
 assert np.allclose(face[:,4],(2.531-face[:,2])/1.549,atol=.0001)
with Image.open(root/'Content/Seoul/Data/District.png') as image:
 art=np.asarray(image)
 assert image.size==(1024,2048)
exits=set()
for x,y,num in json.loads((root/'Reference/hongdae.json').read_text())['exits']:
 u=round((768+(x-53)*1.66)*1024/1536);v=round((1104+(y+4)*1.66)*2048/2356)
 if not (18<u<1006 and 228<v<1630):continue
 patch=art[v-15:v+16,u-12:u+13]
 assert (patch.mean(2)<70).sum()>180 and ((patch[:,:,0]>185)&(patch[:,:,2]<120)).sum()>29,num
 exits.add(num)
assert exits==set(range(1,10))
print('The guide has two 1.01 by 1.549 metre faces and nine markers registered to the mapped exits.')

# Replay the C++ camera track and poses together. The player stays in
# the car and the moving camera needs clearance from other people.
import sys
if len(sys.argv)==3:
 track=np.loadtxt(sys.argv[1])
 walkers=np.loadtxt(sys.argv[2]).reshape(240,-1,7)[:96,:80,1:3]
 assert track.shape==(96,7)
 for start,key in ((0,'commute'),(48,'directory')):
  _,eye,look,lens=scene['cameras'][key]
  np.testing.assert_allclose(track[start],eye+look+[lens],atol=1.e-6)
  assert np.max(np.linalg.norm(np.diff(track[start:start+48,:3],axis=0),axis=1))<.05
 gap=np.linalg.norm(track[:,None,:2]-walkers,axis=2)
 stationary=np.array([[x,y] for name,x,y,z,angle in scene['objects'] if name.startswith(('Local','Tree'))])
 fixed=np.linalg.norm(track[:,None,:2]-stationary,axis=2)
 assert gap.min()>.62 and fixed.min()>.62,(gap.min(),fixed.min())
 print('96 Exit 9 camera samples, minimum moving and static centre distances',round(float(gap.min()),2),round(float(fixed.min()),2))
