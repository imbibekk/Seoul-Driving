"""Seamless, deterministic street material data. One tile spans 19.2 metres.
R scales roughness, G controls the tangent-space normal, B attenuates albedo.
The same three channels are sampled in UE and the offline review renderer.
"""
import numpy as np
from PIL import Image

def generate(folder):
 size=1536
 seed=np.random.default_rng(921218)
 def noise(nx,ny):
  a=seed.standard_normal((ny,nx),dtype=np.float32)
  def sample(n):
   x=(np.arange(size,dtype=np.float32)+.5)*(n/size)
   i=x.astype(np.int32);s=x-i.astype(np.float32)
   return i,(i+1)%n,s*s*(3.-2.*s)
  i,j,u=sample(nx);k,l,v=sample(ny)
  rows=a[:,i]*(1.-u)+a[:,j]*u
  return rows[k]*(1.-v[:,None])+rows[l]*v[:,None]
 def smooth(x):
  x=np.clip(x,0.,1.)
  return x*x*(3.-2.*x)
 # Low patches collect water. Narrow runnels and a fine grain break up the edges.
 h=sum(noise(x,y)*w for x,y,w in [(7,9,.57),(17,15,.42),(31,38,.32),(69,59,.185),(154,125,.14),(332,286,.095),(784,497,.055),(1091,1292,.034)])
 h+=.105*noise(38,263)
 damp=smooth((h+.62)/1.15)
 pool=smooth((h-.46)/.416)
 rough=.995-.293*damp-.477*pool
 normal=.993-.31*damp-.614*pool
 albedo=.98-.21*damp-.084*pool
 pixels=np.stack([rough,normal,albedo],axis=-1)
 Image.fromarray(np.rint(pixels*255).astype('uint8')).save(folder/'Pavement_Masks.png',compress_level=4)
