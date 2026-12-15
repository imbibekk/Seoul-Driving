"""Cross-check the Blender motion math against the native C++ vertex sampler."""
from pathlib import Path
import sys,json,struct
import numpy as np
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
from head_motion import read_clip,apply_pose,weld_motion
# Decode the same local-coordinate clips that the preview consumes.
animation={}
with (root/'Content/StreetData/walk.bin').open('rb') as f:
 f.seek(12)
 for _ in range(5):
  model,clip=read_clip(f)
  animation[model]=clip[2]
  uv,indices,pos=clip
  merged,first=weld_motion(indices,pos)
  assert len(first)<len(uv) and merged.shape==indices.shape
  for frame in pos:assert np.array_equal(frame[first][merged],frame[indices])
with (root/'Content/StreetData/gear.bin').open('rb') as f:
 f.seek(8)
 gear=[read_clip(f)[1][2] for _ in range(9)]
 f.seek(4,1)
 assignment=list(f.read())+[0]
scene=json.loads((root/'Reference/scene.json').read_text())
assert scene['objects'][7][:3]==['Local0',-4.83,1.33]
assert scene['wear']['7']=='Wear0_32' and scene['outfits']['7']=='Local0_4'
samples=np.loadtxt(sys.argv[1]).reshape(240,100,7)
poses=np.loadtxt(sys.argv[1]+'.poses').reshape(240,81,12)
assert np.isfinite(poses).all()
assert np.max(abs(poses[0,:,[6,8,9,10,11]]))==0
assert poses[36,6,8]<-.3 and poses[37,1,6]<-.35
assert poses[56,80,6]<-.08 and poses[94,80,6]>.20
# Positions are in metres with Y reflected and each vertex stored as float32.
def compare(data):
 model,_,_,_,_,phase,weight=samples[frame,owner] if owner<80 else [0,0,0,0,0,0,0]
 pos=gear[assignment[owner]] if section else animation[int(model)]
 pos=pos[:,data[:,3].astype(int)]
 n=len(pos)-1;key=phase*n;t=key%1
 pts=pos[int(key)%n]*(1.-t)+pos[(int(key)+1)%n]*t
 if weight<1.:pts=pts*weight+pos[-1]*(1-weight)
 apply_pose(pts,pos[-1,:,2],poses[frame,owner])
 return np.max(np.abs(pts.astype('f4')*[1,-1,1]-data[:,4:]))
data=np.loadtxt(sys.argv[2])
starts=np.where(np.any(np.diff(data[:,:3],axis=0)!=0,axis=1))[0]+1
errors=[]
for part in np.split(data,starts):
 frame,owner,section=part[0,:3].astype(int)
 errors.append(compare(part))
assert len(errors)==14*126 and max(errors)<.00001
print('Compared %d C++ and Blender vertex samples, maximum difference %.3f mm'%(len(data),1000*max(errors)))
