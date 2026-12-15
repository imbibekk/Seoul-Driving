"""Apply the C++ head and torso transforms to sampled motion in Blender."""
import numpy as np
import struct
def apply_pose(pts,rest,a):
 # The motion stream uses Unreal's right axis. Reflect it before and after
 # the head transform for Blender. Gait interpolation has already run.
 px,py,pz,low,high,cy,sy,cp,sp,lean,shift,rise=a
 def ease(v):
  v=v.clip(0,1)
  return v*v*(3-2*v)
 region=rest>low
 offset=np.array([px,-py,pz])
 delta=pts[region]-offset
 rotation=np.array([[cy*cp,sy,-cy*sp],[-sy*cp,cy,sy*sp],[sp,0,cp]])
 pts[region]+=((delta@rotation.T)-delta)*ease((rest[region,None]-low)/(high-low))
 pts+=ease((rest[:,None]-.47)/.89)*[lean,-shift,rise]
 return pts
def read_clip(fp):
  model,nv,nt,nkeys,stride=struct.unpack('<IIIIf',fp.read(20))
  uv=np.fromfile(fp,'<f4',2*nv).reshape(-1,2)
  uv[:,1]=1-uv[:,1]
  index=np.fromfile(fp,'<u2',3*nt).reshape(-1,3)[:,[0,2,1]].astype(np.int32).ravel()
  pos=np.fromfile(fp,'<i2',nv*3*nkeys).reshape(nkeys,nv,3).astype('f4')/12000
  pos[:,:,1]*=-1
  fp.seek(nv*3*nkeys,1)
  return model,(uv,index,pos)

def weld_motion(index,*motions):
 # A UV discontinuity needs separate loops, but shared normals. Combine only
 # positions that coincide throughout the full walk (and run, if present).
 # Keep the UV for each original triangle corner outside the welded indices.
 key=np.concatenate([p.transpose(1,0,2).reshape(p.shape[1],-1) for p in motions],axis=1)
 _,first,remap=np.unique(key,axis=0,return_index=True,return_inverse=True)
 return remap.ravel()[index].astype(np.int32),first
