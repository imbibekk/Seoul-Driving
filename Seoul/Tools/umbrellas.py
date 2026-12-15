"""Build matching rain gait clips and a metric panelled umbrella from the supplied reference."""
from pathlib import Path
import numpy as np,struct,math,json
from collections import defaultdict
from math import pi,sin,cos
root=Path(__file__).resolve().parents[1]
dest=root/'Reference/Weather'
b=(root/'Content/StreetData/walk.bin').read_bytes()
o=12
data=bytearray(struct.pack('<II',0x554d4231,3))
for i in range(5):
 start=o;k,m,n,g,stride=struct.unpack_from('<4if',b,o);o+=20+8*m
 tri=np.frombuffer(b,'<u2',count=n*3,offset=o).reshape(-1,3);o+=6*n
 body=np.frombuffer(b,'<i2',count=m*3*g,offset=o).reshape(g,m,3)/12000.
 o+=9*m*g
 if k not in (0,1,5):continue
 p=body[-1];x,y,z=p.T;H=z.max()
 _,ids=np.unique(p,axis=0,return_inverse=True);tris=ids[tri]
 a=tris.ravel();c=tris[:,[1,2,0]].ravel();u,v=np.r_[a,c],np.r_[c,a]
 w=np.zeros(ids.max()+1);count=np.maximum(1,np.bincount(u,minlength=len(w)))
 lo,hi=.642,H*.818
 fixed=ids[(z<lo)|(z>hi)|(y<.129)|((y<.185)&(z<.812))]
 sleeve=ids[((y>.239)&(z<1.195)&(z>.69))|((z>.676)&(z<.802)&(y>.205))]
 for _ in range(170):
  w[sleeve]=1;w[fixed]=0
  w=np.bincount(u,weights=w[v],minlength=len(w))/count
 W=np.clip((w[ids]-.151)/.591,0,1)[:,None]
 # Follow the same section of the right palm each frame.
 hand=[.047,.221,.795] if k==0 else [.009,.225,.737] if k==1 else [.035,.23,.801]
 palm=np.argsort(np.linalg.norm(p-hand,axis=1))[:36]
 assert W[palm].mean()>.93
 elbow=1.076 if k==0 else 1.034 if k==1 else 1.043
 pivot=np.array([-.024,0,elbow]);shoulder=np.array([-.033,0,H*.80])
 def bend(q,centre,angle):
  c,s=cos(angle),sin(angle)
  return (q-centre)@np.array([[c,0,s],[0,1,0],[-s,0,c]])+centre
 pts=[];norm=[];grip=[]
 t=np.clip((elbow+.071-z)/.144,0,1);t=(t*t*(3-2*t))[:,None]
 for j,q in enumerate(body):
  r=(t*bend(p,pivot,1.655)+(1-t)*p)
  r=bend(r,shoulder,.268)
  r[:,1]-=.041*t[:,0]
  # Rigid shoulder carriage with a small opposing forearm swing.
  if j<32:
   phase=j*pi/16
   upper=(z>H*.75)&(z<H*.81)&(y>.1)&(y<.178)
   shift=(q[upper]-p[upper]).mean(0)
   r=bend(r,shoulder,-.045*cos(phase)) + shift
  a=q*(1-W)+r*W
  grip.append(a[palm].mean(0));pts.append(a)
  e,f,l=a[tri].transpose(1,0,2)
  normals=np.cross(f-e,l-e)
  accum=np.column_stack([np.bincount(tris.ravel(),weights=np.repeat(normals[:,axis],3),minlength=len(w)) for axis in range(3)])[ids]
  norm.append(accum/np.maximum(1.e-9,np.linalg.norm(accum,axis=1))[:,None])
 reach=np.array(grip)
 shaft=H+.299-reach[-1,2]
 print('Model',k,'right hand',np.round(reach[-1],3),'shaft rise',round(shaft,3),'max step',np.linalg.norm(np.diff(reach[:32],axis=0),axis=1).max())
 assert np.all(np.abs(pts)<2.72) and shaft>.59
 data+=b[start:o-9*m*g]+np.rint(np.array(pts)*12000).astype('<i2').tobytes()+np.rint(np.array(norm)*127).astype('i1').tobytes()+reach.astype('<f4').tobytes()
(root/'Content/Metro/rainwalk.bin').write_bytes(data)
parts=defaultdict(bytearray)
def tri(m,a,b,c):
 parts[m]+=struct.pack('<15f',*a,0,0,*b,1,0,*c,0,1)
def quad(m,a,b,c,d):
 tri(m,a,b,c);tri(m,a,c,d)
def tube(m,a,b,r,n=6):
 a,b=np.array(a),np.array(b);u=b-a;u/=np.linalg.norm(u)
 j=np.cross(u,[1,0,0] if abs(u[0])<.85 else [0,1,0]);j/=np.linalg.norm(j);k=np.cross(u,j)
 def point(t):return r*(j*cos(t*2*pi/n)+k*sin(t*2*pi/n))
 for i in range(n):quad(m,a+point(i),a+point(i+1),b+point(i+1),b+point(i))
def panel(i,r,t):
 a=i*pi/4;b=a+pi/4
 spread=.545*r*(1.+.043*sin(pi*t))
 return np.array([spread*((1-t)*cos(a)+t*cos(b)),spread*((1-t)*sin(a)+t*sin(b)),1.-.261*r**1.82+.024*sin(pi*t)*r])
for i in range(8):
 for j in range(5):
  r=j/5;s=(j+1)/5
  for k in range(6):
   a,b=panel(i,r,k/6),panel(i,r,(k+1)/6)
   c,d=panel(i,s,(k+1)/6),panel(i,s,k/6)
   tri('Canopy',a,d,c)
   if j:tri('Canopy',a,c,b)
   if j==4:tube('FleetSteel',d,c,.0024,4)
  tube('FleetSteel',panel(i,r,0),panel(i,s,0),.0034)
 tube('FleetAlloy',(0.,0.,.696),panel(i,.57,0),.0031)
 tube('FleetSteel',panel(i,1,0),panel(i,1.03,0),.0056)
tube('FleetAlloy',(0.,0.,-.02),(0.,0.,1.016),.0065,10)
tube('FleetTyre',(0.,0.,-.096),(0.,0.,.084),.0175,10)
tube('FleetSteel',(0.,0.,.64),(0.,0.,.707),.012)
tube('FleetTyre',(0.,0.,.995),(0.,0.,1.047),.0135,8)
for i in range(12):
 def hook(q):return (.047*(1-cos(pi*q/12)),0.,-.096-.047*sin(pi*q/12))
 tube('FleetTyre',hook(i),hook(i+1),.0135)
raw=bytearray();rows=[]
for mat,v in parts.items():rows.append([mat,len(raw),len(v)//60]);raw+=v
(dest/'Engine.json').write_text(json.dumps(dict(groups=dict(Umbrella=rows)),indent=2)+'\n')
(dest/'Hongdae.bin').write_bytes(raw)
