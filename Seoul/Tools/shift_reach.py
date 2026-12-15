"""Solve the handoff on the existing courier topology and recompute smooth normals."""
from pathlib import Path
import numpy as np,struct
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
x,y,z=p.T
# Keep cloth triangles across the underarm and side seam together when the arm flexes.
sleeve=smooth(y,.155,.205)*smooth(z,.624,.765)*(1-smooth(z,1.29,1.455))
spine=smooth(z,.65,1.)
pose=[];normals=[]
for t in np.linspace(0,1,17):
 forearm=blend(p,rotate(p,(.007,1.112),1.14*t),1.-smooth(z,1.053,1.173))
 arm=rotate(forearm,(.015,1.407),.855*t)
 arm[:,1]-=t*.075
 v=blend(p,arm,sleeve)
 v=blend(v,rotate(v,(0,.87),-.32*t),spine)
 if t>0:
  for _ in range(3):v=relax(v)
 a,b,c=v[tri].transpose(1,0,2)
 fn=np.cross(b-a,c-a)
 ns=np.column_stack([np.bincount(ix,weights=np.repeat(fn[:,j],3),minlength=len(xyz)) for j in range(3)])[groups]
 ns/=np.maximum(np.linalg.norm(ns,axis=1,keepdims=True),1.e-12)
 pose.append(v);normals.append(ns)
 if t==1:
  print(n,m,v[v[:,0]>.36].mean(0),v[:,0].max(),v[:,2].min())
# The sample range is 0..16. The rest key occupies the last slot.
keys=list(range(17))+list(range(15,-1,-1))
encoded=encode((np.column_stack((p,uv)),tri,1.47,np.array(pose)[keys],np.array(normals)[keys]))
(base/'handoff.bin').write_bytes(struct.pack('<i',0)+encoded)
