"""Create the courier body and pack clips in the local Unreal actor basis."""
import json,math,struct
from pathlib import Path
from math import pi,cos,sin,atan2,hypot,acos
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from gait import rotate,blend,smooth,encode,COUNT
root=Path(__file__).resolve().parents[1]

def fabric(folder):
 # Original woven fabric and a stitched badge on a shared UV sheet.
 rng=np.random.default_rng(287)
 im=np.empty((1024,1024,3),'u1')
 y,x=np.indices((512,512))
 for k,color in enumerate([[29,44,59],[16,21,27],[214,84,35],[181,181,172]]):
  grain=rng.normal(0.,4.2,(512,512))+4*((x//2+y//2)%2)-2
  im[k//2*512:k//2*512+512,k%2*512:k%2*512+512]=np.clip(grain[:,:,None]+color,0,255)
 im=Image.fromarray(im);d=ImageDraw.Draw(im)
 d.rounded_rectangle((530,537,1005,769),14,fill='#18222d',outline='#b6a382',width=5)
 def label(msg,x,y,size,color):
  f=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',size,index=7)
  d.text((x,y),msg,font=f,anchor='mm',fill=color)
 label('마포 퀵',775,624,110,'#f2e6ce')
 label('MAPO   /   SEOUL',768,715,47,'#e59356')
 im.save(folder/'courier.png')
 return {'CourierKit':dict(color='ffffff',rough=.69,metal=0.,glow=0.,tex='courier.png',pbr=None)}

def pack():
 v=[];ids=[]
 def vert(p,col,u,w):
  if col==4:uv=((538+459*u)/1024,(541+225*w)/1024)
  else:uv=((col%2+.04+.92*u)*.5,(col//2+.60+.36*w)*.5)
  v.append((*p,*uv));return len(v)-1
 def patch(fn,col,nu=8,nv=8,reverse=False):
  rows=[[vert(fn(i/nu,j/nv),col,i/nu,j/nv) for i in range(nu+1)] for j in range(nv+1)]
  for a,b in zip(rows,rows[1:]):
   for k in range(nu):
    for tri in [(a[k],a[k+1],b[k+1]),(a[k],b[k+1],b[k])]:ids.append(tri[::-1] if reverse else tri)
 def curve(a,p):return math.copysign(abs(a)**p,a)
 def shell(c,d,m,p=.34):
  def loc(u,v):
   q=pi*2*u;r=(v-.5)*pi
   return (c[0]+d[0]*curve(cos(q)*cos(r),p),c[1]+d[1]*curve(sin(q)*cos(r),p),c[2]+d[2]*curve(sin(r),p))
  patch(loc,m,32 if max(d)>.09 else 12,16 if max(d)>.09 else 8)
 def band(points,r,m,thick=None):
  # Continuous, parallel sections for the rolled edges and shoulder straps.
  points=np.array(points,dtype=float)
  tangent=np.gradient(points,axis=0)
  tangent/=np.linalg.norm(tangent,axis=1)[:,None]
  up=[0,1,0] if thick else [1,0,0]
  axis=np.cross(tangent,up);axis/=np.linalg.norm(axis,axis=1)[:,None]
  across=np.cross(tangent,axis)
  def loc(u,t):
   j=round(u*(len(points)-1));q=2*pi*t
   return points[j]+axis[j]*(thick or r)*cos(q)+across[j]*r*sin(q)
  patch(loc,m,len(points)-1,8,True)
 def cord(px,py,pz,w,h,m,r):
  def pt(q):return (px,py+w*curve(cos(q),.31),pz+h*curve(sin(q),.31))
  band([pt(q) for q in np.linspace(0,2*pi,49)],r,m)
 shell((-.224,0,1.209),(.094,.19,.238),0)
 shell((-.239,0,1.414),(.098,.196,.062),1)
 shell((-.238,0,1.396),(.101,.201,.05),0)
 shell((-.231,0,1.001),(.096,.19,.042),1)
 cord(-.302,0,1.198,.178,.195,1,.005)
 shell((-.316,0,1.13),(.042,.166,.121),0)
 cord(-.348,0,1.125,.157,.112,1,.005)
 shell((-.354,0,1.195),(.009,.161,.017),2)
 shell((-.358,0,1.191),(.006,.149,.004),3)
 shell((-.357,0,1.219),(.006,.144,.004),1)
 shell((-.365,-.11,1.196),(.006,.008,.028),1)
 shell((-.371,-.11,1.178),(.004,.008,.007),2)
 shell((-.321,0,1.311),(.008,.079,.041),1)
 patch(lambda u,t:(-.331,(u-.5)*.15,1.348-.074*t),4,2,2)
 band([(-.209-.019*sin(pi*t),-.067*cos(pi*t),1.465+.051*sin(pi*t)) for t in np.linspace(0,1,15)],.012,1)
 for s in [-1,1]:
  band([(-.236,s*.127,1.405),(-.159,s*.128,1.481),(-.086,s*.117,1.513),(-.027,s*.115,1.516),(.048,s*.117,1.476),(.104,s*.118,1.356),(.146,s*.119,1.223),(.143,s*.137,1.133),(.052,s*.177,1.056),(-.06,s*.184,1.033),(-.219,s*.17,1.052)],.027,1,.009)
  shell((-.331,s*.125,1.333),(.012,.015,.095),1)
  shell((-.345,s*.125,1.324),(.008,.021,.027),1)
  shell((-.352,s*.125,1.327),(.005,.018,.006),3)
  shell((-.348,s*.125,1.286),(.003,.012,.017),2)
  shell((-.226,s*.188,1.124),(.076,.025,.094),1)
  shell((-.224,s*.202,1.198),(.063,.015,.009),2)
 return np.array(v),np.array(ids)

def torso(p,t,run,bag):
 # Upper body counter-rotates around the spine, the pack lags slightly.
 x,y,z=p.T
 a=2*pi*t
 turn=(.103 if run else .07)*cos(a-.2)
 lean=(.188 if run else .038)
 shift=(.012 if run else .021)*sin(a-.3)
 bob=(-.066-.054*cos(2*a-1.65)) if run else (-.036-.018*cos(2*a-.52))
 q=rotate(p,(-.008,.949),-lean)
 yaw=turn*(1.-2.*smooth(z,.946,1.42))
 if bag:
  yaw+=.015*sin(a-.65)
  q[:,0]-=.007*(.5+.5*sin(a*2))
  q[:,2]+=(.009 if run else .004)*sin(2*a-2.54)
 u=q[:,0].copy()
 q[:,0]=u*np.cos(yaw)-y*np.sin(yaw)
 q[:,1]=y*np.cos(yaw)+u*np.sin(yaw)+shift
 q[:,2]+=bob
 return q,turn,bob,shift

def body(p,t,stride,run):
 upper,turn,bob,sway=torso(p,t,run,False)
 x,y,z=p.T
 hx=-.008;hip=.942;ax=-.042;az=.094
 r=abs(y);out=upper.copy()
 for side in [-1,1]:
  ph=(t+(.5 if side<0 else 0))%1.
  # One planted interval per foot, then heel recovery and extension.
  contact=.29 if run else .557
  f=float(smooth(ph,contact,1.))
  dx=stride*(contact*.5-ph+f)
  lift=sin(pi*max(0.,ph-contact)/(1-contact))**2
  lift*=.283+.142*sin((ph-contact)/(1-contact)*2*pi) if run else .065
  angle=.14*(1-smooth(ph,0,.114))-(1.05 if run else .56)*(smooth(ph,contact-.104,contact+.151)-smooth(ph,contact+.212,.954))+.14*smooth(ph,.876,1.)
  pivot=.154 if angle<0 else -.071
  fx=ax+dx+pivot*(1-cos(angle))+az*sin(angle)
  fz=az*cos(angle)-pivot*sin(angle)+lift
  base=hx-side*.097*turn
  dz=hip+bob-fz;theta=atan2(fx-base,dz)
  beta=acos(min(1.,hypot(fx-base,dz)/(hip-az)))
  kneeX=base+.5*(hip-az)*sin(theta+beta)
  kneeZ=hip+bob-.5*(hip-az)*cos(theta+beta)
  kx=ax+.016;kz=az+.497*(hip-az)
  thigh=rotate(p,(hx,hip),theta+beta-atan2(kx-hx,hip-kz),(base-hx,bob))
  shin=rotate(p,(ax,az),atan2(fx-kneeX,kneeZ-fz)-atan2(ax-kx,kz-az),(fx-ax,fz-az))
  foot=rotate(p,(ax,az),angle,(fx-ax,fz-az))
  leg=blend(blend(foot,shin,smooth(z,az-.025,az+.082)),thigh,smooth(z,kz-.082,kz+.08))
  leg[:,1]+=sway*smooth(z,.10,hip)-side*.011*(1-smooth(z,.06,hip))
  join=np.maximum(smooth(z,.678,.878),smooth(z,.58,.72)*(1-smooth(r,.012,.104)))
  joined=blend(leg,upper,join)
  # Elbows bend to bring the forearm forward in a run.
  arm=p.copy()
  if run:arm=blend(p,rotate(p,(.007,1.112),1.203),1.-smooth(z,1.059,1.173))
  arm=rotate(arm,(.015,1.407),-(.55 if run else .258)*cos(2*pi*ph-.14)-(.339 if run else 0))
  arm=torso(arm,t,run,False)[0]
  arm[:,1]+=side*.046*(1-smooth(z,.87,1.46))
  mask=smooth(r,.159,.207)*(1.-smooth(z,1.268,1.456))*smooth(z,.533,.736)
  joined=blend(joined,arm,mask)
  out[y*side>0]=joined[y*side>0]
 return out

def garment_constraints(rest,common,ids):
 # Solve strain in the joined shirt hem and the transition between
 # sleeve and torso. Weld UV seams in the solver, keep the original UVs.
 _,pick=np.unique(common,return_index=True)
 faces=common[ids]
 edges=np.unique(np.sort(np.concatenate([faces[:,[0,1]],faces[:,[1,2]],faces[:,[2,0]]]),axis=1),axis=0)
 p=rest[pick]
 edges=edges[(p[edges,2].max(1)>.43)&(p[edges,2].min(1)<1.51)]
 a,b=edges.T
 lengths=np.linalg.norm(p[b]-p[a],axis=1)
 freedom=smooth(p[:,2],.431,.632)*(1.-smooth(p[:,2],1.32,1.512))
 total=np.bincount(edges.ravel(),minlength=len(p)).clip(1)
 def relax(pos):
  cur=pos[pick]
  for _ in range(19):
   delta=cur[b]-cur[a]
   size=np.linalg.norm(delta,axis=1).clip(1.e-8)
   stress=(size-np.minimum(size,lengths*1.10+.0002))/size
   correction=stress[:,None]*delta
   for j,u in enumerate(correction.T):
    cur[:,j]+=.78*freedom*(np.bincount(a,weights=u,minlength=len(p))-np.bincount(b,weights=u,minlength=len(p)))/total
  return cur[common]
 return relax

def make(root):
 dest=root/'Content/StreetData'
 materials=fabric(root/'Content/Seoul/Data')
 (root/'Reference/courier.json').write_text(json.dumps(materials,indent=1))
 scene=json.loads((root/'Reference/scene.json').read_text())
 m,o,n=scene['groups']['Local0'][0]
 src=np.fromfile(root/'Reference/Hongdae.bin',dtype='<f4',offset=o,count=n*15).reshape(-1,5)
 v,indices=np.unique(src,axis=0,return_inverse=True)
 meshes=[(v,indices.reshape(-1,3)),pack()]
 result=bytearray(b'HDP1')
 for bag,(v,ids) in enumerate(meshes):
  xyz=v[:,:3].astype(float)
  a,b,c=xyz[ids].transpose(1,0,2)
  ids=ids[np.linalg.norm(np.cross(b-a,c-a),axis=1)>1e-7]
  _,common=np.unique(xyz.round(6),axis=0,return_inverse=True)
  ix=common[ids.ravel()]
  if not bag:relax=garment_constraints(xyz,common,ids)
  for run in [False,True]:
   poses=[];normals=[]
   stride=2.94 if run else 1.47
   for k in range(COUNT+1):
    t=k/COUNT
    p=xyz.copy() if k==COUNT else (torso(xyz,t,run,True)[0] if bag else body(xyz,t,stride,run))
    if k<COUNT:
     if not bag:
      p=relax(p)
      ph=t%.5
      airborne=.033*sin(pi*(ph-.29)/.21)**2 if run and ph>.29 else 0.
      dz[run,k]=airborne-p[:,2].min()
     p[:,2]+=dz[run,k]
    a,b,c=p[ids].transpose(1,0,2)
    n=np.cross(b-a,c-a)
    ns=np.column_stack([np.bincount(ix,weights=np.repeat(n[:,j],3)) for j in range(3)])[common]
    ns/=np.maximum(np.linalg.norm(ns,axis=1,keepdims=True),1.e-12)
    poses.append(p);normals.append(ns)
   result+=struct.pack('<I',bag)+encode((v,ids,stride,np.array(poses),np.array(normals)))
   print('pack' if bag else 'body',len(v),len(ids),stride,'peak step',round(float(np.linalg.norm(np.roll(poses[:-1],1,axis=0)-poses[:-1],axis=2).max()),3))
 (dest/'courier.bin').write_bytes(result)
dz={}
if __name__=='__main__':make(root)
