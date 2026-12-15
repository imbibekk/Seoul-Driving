"""Build a compact, indexed walk cycle from the textured CC0 rest meshes.
All dimensions are in metres. One period includes both footfalls.
"""
from pathlib import Path
import math,struct
import numpy as np
from math import pi,sin,cos,atan2,acos
COUNT=32
TYPES=(0,1,3,4,5)
def smooth(x,lo,hi):
 u=np.clip((x-lo)/(hi-lo),0,1)
 return u*u*(3-2*u)
def blend(a,b,t):return a+(b-a)*t[:,None]
def rotate(p,point,angle,offset=(0.,0.)):
 x,z=point
 out=p.copy();u=p[:,0]-x;v=p[:,2]-z
 out[:,0]=x+u*cos(angle)-v*sin(angle)+offset[0]
 out[:,2]=z+u*sin(angle)+v*cos(angle)+offset[1]
 return out
def spine(p,H,t):
 x,y,z=p.T
 # Counter-rotation from shoulders to pelvis and a short vertical rise
 # as the planted leg goes under the body.
 phase=2*pi*t
 bounce=-H*(.021+.013*cos(2*phase-.52))
 sway=.021*sin(phase-.3)
 yaw=.086*cos(phase-.29)
 upper=smooth(z,H*.531,H*.805)
 # Stabilize the gaze above the neck as the shoulders turn.
 theta=yaw*(1-2.1*upper+.82*smooth(z,H*.849,H*.895))
 body=p.copy()
 body[:,0]=x*np.cos(theta)-y*np.sin(theta)+.012*upper
 body[:,1]=y*np.cos(theta)+x*np.sin(theta)+sway
 body[:,2]=z+bounce
 return body,bounce,sway,yaw
def frame(p,i,t,stride):
 H=p[:,2].max()
 ax={0:-.042,1:-.041,3:.003,4:-.026,5:-.03}[i]
 az=H*.053
 hip=H*.529
 hx={0:-.008,1:-.023,3:.001,4:0,5:.005}[i]
 x,y,z=p.T
 r=np.abs(y)
 body,bounce,sway,yaw=spine(p,H,t)
 # Keep the hoodie's elbows connected to the pockets 
 # while allowing the torso and pelvis to counter-rotate.
 arm=smooth(r,.163,.215)*(1-smooth(z,H*.717,H*.86))*smooth(z,.51,.65)
 
 if i==5:arm*=smooth(z,.65,.84)
 if i in (3,4):arm*=0.
 if i==1:arm*=1-.94*((y<0)&(z<1.12))*smooth(.206-r,0,.085)
 out=body.copy()
 for side in (-1,1):
  ph=(t+(.5 if side<0 else 0))%1.
  # Travel backwards at exactly ground speed in support, then use a
  # C1 swing trajectory that arrives at the next heel strike.
  swing=float(smooth(ph,.578,1.))
  dx=stride*(.254-ph+swing)
  angle=float(.143*(1-smooth(ph,.0,.10))-.56*smooth(ph,.414,.657)+.703*smooth(ph,.66,.953))
  lift=.051*sin(pi*max(0.,(ph-.555)/.445))**2
  pivot=.169 if angle<0 else -.068
  fx=ax+dx+pivot*(1-cos(angle))+az*sin(angle)
  fz=az*cos(angle)-pivot*sin(angle)+lift
  # Solve the sagittal two-link chain from the hip to the ankle.
  bend=.502*(hip-az)
  base=hx-side*.097*yaw
  dz=hip+bounce-fz
  alpha=atan2(fx-base,dz)
  delta=acos(min(1.,math.hypot(fx-base,dz)/(2*bend)))
  kneeX=base+bend*sin(alpha+delta)
  kneeZ=hip+bounce-bend*cos(alpha+delta)
  kx=ax+.016;kz=az+.497*(hip-az)
  a=alpha+delta-atan2(kx-hx,hip-kz)
  b=atan2(fx-kneeX,kneeZ-fz)-atan2(ax-kx,kz-az)
  thigh=rotate(p,(hx,hip),a,(base-hx,bounce))
  calf=rotate(p,(ax,az),b,(fx-ax,fz-az))
  foot=rotate(p,(ax,az),angle,(fx-ax,fz-az))
  lower=blend(foot,calf,smooth(z,az-.024,az+.086))
  leg=blend(lower,thigh,smooth(z,kz-.079,kz+.079))
  leg[:,1]+=sway*smooth(z,.11,hip)-side*.018*(1-smooth(z,.06,hip))
  # The long coat stays closed above the knees.
  join=smooth(z,.384,.53) if i==5 else smooth(z,hip-.178,hip+.062)
  join=np.maximum(join,smooth(z,hip-.392,hip-.283)*(1-smooth(r,.002,.073)))
  part=blend(leg,body,join)
  swingArm=-(.078 if i==5 else .235)*cos(ph*2*pi-.16)
  armPos=rotate(body,(hx+.014,H*.79+bounce),swingArm)
  armPos[:,1]+=side*.018*(1-smooth(z,H*.48,H*.8))
  part=blend(part,armPos,arm)
  out[y*side>0]=part[y*side>0]
 return out
def build(raw,i,anchors):
 verts,ids=np.unique(np.frombuffer(raw,'<f4').reshape(-1,5),axis=0,return_inverse=True)
 ids=ids.reshape(-1,3)
 p=verts[:,:3].astype(float)
 a,b,c=p[ids].transpose(1,0,2)
 ids=ids[np.linalg.norm(np.cross(b-a,c-a),axis=1)>1e-7]
 _,common=np.unique(p,axis=0,return_inverse=True)
 stride={0:1.29,1:1.15,3:1.15,4:1.34,5:.925}[i]
 poses=[];normals=[];base=[]
 for k in range(COUNT+1):
  v=frame(p,i,k/COUNT,stride) if k<COUNT else p.copy()
  # Bounding the lowest sole fixes the slight variation in shoe thickness.
  base.append(-v[:,2].min())
  v[:,2]+=base[-1]
  a,b,c=v[ids].transpose(1,0,2)
  n=np.cross(b-a,c-a)
  ix=common[ids.ravel()]
  ns=np.column_stack([np.bincount(ix,weights=np.repeat(n[:,j],3)) for j in range(3)])[common]
  ns/=np.maximum(np.linalg.norm(ns,axis=1,keepdims=True),1e-12)
  poses.append(v);normals.append(ns)
 anchors[i]=(p[:,2].max(),stride,base)
 return verts,ids,stride,np.array(poses),np.array(normals)
def encode(clip):
 v,f,stride,p,n=clip
 assert abs(p).max()<2.65
 return b''.join([struct.pack('<IIIf',len(v),len(f),len(p),stride),v[:,3:].astype('<f4').tobytes(),
  f.astype('<u2').tobytes(),np.rint(p*12000).astype('<i2').tobytes(),np.rint(n*127).astype('i1').tobytes()])
