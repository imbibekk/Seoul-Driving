"""Separate sleeves and hands at the welded seams of the model 1 rest mesh."""
from pathlib import Path
import numpy as np,struct
base=Path(__file__).resolve().parents[1]/'Content'
arr=(base/'StreetData/walk.bin').read_bytes()
o=12
for i in range(5):
 k,m,n,g,r=struct.unpack_from('<4if',arr,o);o+=20+8*m
 tri=np.frombuffer(arr,'<u2',count=n*3,offset=o).reshape(-1,3);o+=6*n
 p=np.frombuffer(arr,'<i2',count=m*3*g,offset=o).reshape(g,m,3)[-1]/12000.
 o+=9*m*g
 if k==1:break
x,y,z=p.T
bits=(abs(y)>.239)&(z<1.16)&(z>.61)
_,ids=np.unique(p,axis=0,return_inverse=True)
# Harmonic extension from the cuffs to the shoulder, with the torso pinned.
tri=ids[tri];a=tri.ravel();b=tri[:,[1,2,0]].ravel();i,j=np.r_[a,b],np.r_[b,a]
w=np.zeros(ids.max()+1);fixed=ids[(z<.642)|(z>1.337)|(abs(y)<.128)|((abs(y)<.18)&(z<.793))]
arm=ids[bits|((z>.66)&(z<.757)&(abs(y)>.202))]
s=np.maximum(1,np.bincount(i,minlength=len(w)))
for _ in range(105):
 w[arm]=1;w[fixed]=0
 w=np.bincount(i,weights=w[j],minlength=len(w))/s
w=np.clip((w[ids]-.18)/.58,0,1)
print('hands',sum(w>.5),m,p[w>.5].min(0),p[w>.5].max(0))
(base/'Metro/helm.bin').write_bytes(np.uint8(w*255).tobytes())
