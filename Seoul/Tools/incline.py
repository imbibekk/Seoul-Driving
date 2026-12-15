"""Additional up and down poses on the courier topology. Run after runner.py.
Align the planted foot with the grade and solve the bent knee from the new
ankle, retaining the original phase, arm swing and bag anchors.
"""
from pathlib import Path
import numpy as np,math,struct
from gait import rotate,blend,smooth,encode
from runner import body,torso,garment_constraints
root=Path(__file__).resolve().parents[1]/'Content/StreetData'
raw=(root/'courier.bin').read_bytes()
def climb(p,t,stride,run,grade):
 v=body(p,t,stride,run)
 upper,turn,bob,sway=torso(p,t,run,False)
 x,y,z=p.T
 hip=.942;hx=-.008;ax=-.042;az=.094;leglen=hip-az
 for side in (-1,1):
  ph=(t+(.5 if side<0 else 0))%1.
  contact=.29 if run else .557
  dx=stride*(contact*.5-ph+smooth(ph,contact,1.))
  lift=math.sin(math.pi*max(0.,ph-contact)/(1-contact))**2
  lift*=.291+.142*math.sin((ph-contact)/(1-contact)*2*math.pi) if run else .092
  pitch=.14*(1-smooth(ph,0,.114))-(1.05 if run else .56)*(smooth(ph,contact-.104,contact+.151)-smooth(ph,contact+.212,.954))+.14*smooth(ph,.876,1.)
  pivot=.154 if pitch<0 else -.071
  angle=math.atan(grade)
  toe=ax+dx+pivot
  fx=toe-pivot*math.cos(pitch+angle)-az*math.sin(pitch+angle)
  fz=toe*grade+az*math.cos(pitch+angle)-pivot*math.sin(pitch+angle)+lift
  base=hx-side*.097*turn
  dz=hip+bob-.079-fz;theta=math.atan2(fx-base,dz)
  beta=math.acos(min(1.,math.hypot(fx-base,dz)/leglen))
  kx=ax+.016;kz=az+.497*leglen
  kneeX=base+.5*leglen*math.sin(theta+beta)
  kneeZ=hip+bob-.079-.5*leglen*math.cos(theta+beta)
  thigh=rotate(p,(hx,hip),theta+beta-math.atan2(kx-hx,hip-kz),(base-hx,bob-.079))
  shin=rotate(p,(ax,az),math.atan2(fx-kneeX,kneeZ-fz)-math.atan2(ax-kx,kz-az),(fx-ax,fz-az))
  shoe=rotate(p,(ax,az),pitch+angle,(fx-ax,fz-az))
  legs=blend(blend(shoe,shin,smooth(z,.080,.182)),thigh,smooth(z,kz-.084,kz+.084))
  legs[:,1]+=sway*smooth(z,.10,hip)-side*.011*(1-smooth(z,.06,hip))
  legs[:,2]+=.079
  # Preserve the relaxed sleeves and the central seams of the trousers.
  upperWeight=np.maximum(smooth(z,.69,.89),smooth(z,.58,.72)*(1-smooth(abs(y),.012,.104)))
  upperWeight=np.maximum(upperWeight,smooth(abs(y),.16,.21)*smooth(z,.53,.73))
  joined=blend(legs,v,upperWeight)
  v[y*side>0]=joined[y*side>0]
 v[:,2]-=.079
 return v
def build(name,grade):
 out=bytearray(b'HDP1');ptr=4
 for idx in range(4):
  bag,n,nt,frames,stride=struct.unpack_from('<4if',raw,ptr);ptr+=20
  uv=np.frombuffer(raw,'<f4',n*2,ptr).reshape(n,2);ptr+=n*8
  f=np.frombuffer(raw,'<u2',nt*3,ptr).reshape(nt,3);ptr+=nt*6
  ref=np.frombuffer(raw,'<i2',n*3,ptr+32*n*6).reshape(n,3)/12000.
  ptr+=n*frames*9
  xyz,groups=np.unique(ref,axis=0,return_inverse=True);ix=groups[f.ravel()]
  relax=garment_constraints(ref,groups,f) if not bag else None
  poses=[];normals=[]
  for k in range(33):
   t=k/32;run=bool(idx%2)
   if k==32:
    pose=ref.copy()
    pose[:,2]+=pose[:,0]*grade*(1-smooth(ref[:,2],.09,.51))
   elif bag:
    pose=torso(ref,t,run,True)[0];pose[:,2]-=.079
   else:pose=relax(climb(ref,t,stride,run,grade))
   if k<32:pose=blend(pose,rotate(pose,(-.008,.872),-grade*.23),smooth(ref[:,2],.79,1.24))
   a,b,c=pose[f].transpose(1,0,2);fn=np.cross(b-a,c-a)
   ns=np.column_stack([np.bincount(ix,weights=np.repeat(fn[:,j],3),minlength=len(xyz)) for j in range(3)])[groups]
   ns/=np.maximum(np.linalg.norm(ns,axis=1,keepdims=True),1e-12)
   poses.append(pose);normals.append(ns)
  out+=struct.pack('<I',bag)+encode((np.column_stack((ref,uv)),f,stride,np.array(poses),np.array(normals)))
 assert len(out)==len(raw)==ptr
 (root/(name+'.bin')).write_bytes(out)
 print(name,len(out))
build('ascent',.39)
build('descent',-.39)
