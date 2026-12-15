"""Numerical counterpart of the canopy material. XYZ in metres, UV in source space."""
import numpy as np
def breeze(xyz,uv,seconds,waves):
 offset=np.zeros_like(xyz,dtype=np.float64)
 for rate,direction,axis in waves:
  phase=seconds*rate+(xyz*100.)@np.asarray(direction)
  offset+=np.sin(2*np.pi*phase)[:,None]*np.asarray(axis)*.01
 gain=(1.-np.mod(uv[:,1]*4.,1.))**2
 return gain[:,None]*offset

def dolly(cameras,frame):
 key='ginkgo' if frame<72 else 'zelkova'
 _,eye,focus,mm=cameras[key];u=(frame%72)/71
 x,y,z=eye
 if key=='ginkgo':
  x+=4.64*u;y+=.13*u;z+=.081*u
  target=(focus[0]+u*1.75,focus[1]+u*1.2,focus[2]-.46*u)
 else:
  x+=4.39*u;y+=.44*u;z+=.012*u
  target=(focus[0]+3.1*u,focus[1]+.93*u,focus[2]+.36*u)
 return (x,y,z),target,mm
