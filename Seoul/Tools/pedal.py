"""Two-link IK for a 334 mm crank circle. Use the courier's original topology and texture coordinates."""
from pathlib import Path
import numpy as np,struct
from math import sin,cos,hypot,pi,atan2,acos
from gait import smooth,blend,rotate,encode
from runner import garment_constraints
base=Path(__file__).resolve().parents[1]/'Content/StreetData'
raw=(base/'courier.bin').read_bytes()
n,m=struct.unpack_from('<ii',raw,8)
idx=24
uv=np.frombuffer(raw,'<f4',n*2,idx).reshape(n,2);idx+=8*n
tri=np.frombuffer(raw,'<u2',m*3,idx).reshape(m,3);idx+=6*m
p=np.frombuffer(raw,'<i2',n*3,idx+32*6*n).reshape(n,3)/12000.
xyz,groups=np.unique(p,axis=0,return_inverse=True);ix=groups[tri.ravel()]
relax=garment_constraints(p,groups,tri)
x,y,z=p.T;r=np.abs(y)
def ik(start,end,sign,l1,l2):
 a,b=start;dx,dz=end[0]-a,end[1]-b;d=hypot(dx,dz)
 assert abs(l1-l2)<d<l1+l2,(start,end,d)
 angle=atan2(dz,dx)+sign*acos((l1*l1+d*d-l2*l2)/(2*l1*d))
 return a+l1*cos(angle),b+l1*sin(angle)
def move(a,b,c,d):
 angle=atan2(d[1]-c[1],d[0]-c[0])-atan2(b[1]-a[1],b[0]-a[0])
 return rotate(p,a,angle,(c[0]-a[0],c[1]-a[1]))
def solve(idle):
 hip=(-.232,1.006-.073*idle)
 basePose=rotate(p,(-.008,.942),-.424,(hip[0]+.008,hip[1]-.942))
 upper=blend(basePose,rotate(basePose,(.008,1.531),.341),smooth(z,1.41,1.627))
 shoulder=(-.056,1.443);grip=(.362,1.069)
 elbow=ik(shoulder,grip,-1,.297,.287)
 arm=move((-.044,1.403),(-.021,1.106),shoulder,elbow)
 forearm=move((-.021,1.106),(.057,.830),elbow,grip)
 arm=blend(arm,forearm,1.-smooth(z,1.045,1.168))
 arm[:,1]+=np.sign(y)*.039*(1.-smooth(z,.84,1.413))
 sleeve=smooth(r,.151,.206)*smooth(z,.647,.766)*(1.-smooth(z,1.317,1.481))
 pose=[];normals=[]
 for step in range(32):
  t=step*2*pi/32
  v=upper.copy()
  for side in (-1,1):
   ankle=(-.124+side*.167*sin(t)-.089,.304+side*.167*cos(t)+.102)
   if idle and side<0:ankle=(-.217,.094)
   knee=ik(hip,ankle,1,.426,.424)
   thigh=move((-.008,.942),(-.026,.516),hip,knee)
   calf=move((-.026,.516),(-.042,.094),knee,ankle)
   shoe=rotate(p,(-.042,.094),0. if idle and side<0 else -.045-.073*side*sin(t),(ankle[0]+.042,ankle[1]-.094))
   leg=blend(blend(shoe,calf,smooth(z,.085,.185)),thigh,smooth(z,.422,.61))
   leg[:,1]+=side*(.025+.021*smooth(z,.11,.49))*(1.-smooth(z,.56,.94))
   if idle and side<0:leg[:,1]-=.108*(1.-smooth(z,.11,.84))
   join=np.maximum(smooth(z,.759,.986),smooth(z,.61,.78)*(1.-smooth(r,.009,.058)))
   joined=blend(leg,upper,join)
   v[side*y>0]=joined[side*y>0]
  v=blend(v,arm,sleeve)
  v[:,2]+=.008*idle*smooth(z,1.428,1.6)
  v[:,1]+=.011*sin(t)*smooth(z,.95,1.5)*(1-sleeve)
  for j in range(3):v=relax(v)
  a,b,c=v[tri].transpose(1,0,2)
  fn=np.cross(b-a,c-a)
  ns=np.column_stack([np.bincount(ix,weights=np.repeat(fn[:,j],3),minlength=len(xyz)) for j in range(3)])[groups]
  ns/=np.maximum(np.linalg.norm(ns,axis=1,keepdims=True),1.e-12)
  pose.append(v);normals.append(ns)
  if not step:
   print('Head',v[z>1.657].mean(0),v.max(0),'Hand',v[(y>.196)&(z>.79)&(z<.855)].mean(0))
 keys=list(range(32))+[0]
 encoded=encode((np.column_stack((p,uv)),tri,1.47,np.array(pose)[keys],np.array(normals)[keys]))
 (base/('balance.bin' if idle else 'pedal.bin')).write_bytes(struct.pack('<i',0)+encoded)
if __name__=='__main__':
 solve(0)
 solve(1)
