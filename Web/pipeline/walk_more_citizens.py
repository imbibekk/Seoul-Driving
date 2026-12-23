"""Walk cycles for the three townspeople the native game only shows standing (models 2, 6 and 7).
Same gait as the native Tools/gait.py, but every leg has its own rest joints, because models 6 and 7 were sculpted mid-stride.
Usage: python3 walk_more_citizens.py <folder with raw<i>.bin triangles (x forward, y right, z up, u, v) and Local<i>.png> <out.bin>"""
import heapq,struct,sys
from math import pi,sin,cos,atan2,acos,hypot
import numpy as np
from PIL import Image
COUNT=32
def smooth(x,lo,hi):
 u=np.clip((x-lo)/(hi-lo),0,1);return u*u*(3-2*u)
def blend(a,b,t):return a+(b-a)*t[:,None]
def turn(p,at,angle,to):
 o=p.copy();u=p[:,0]-at[0];v=p[:,2]-at[1];o[:,0]=to[0]+u*cos(angle)-v*sin(angle);o[:,2]=to[1]+u*sin(angle)+v*cos(angle);return o
# (x,z) of hip; per side (-1 is left): knee, ankle, pitch of the sole; neutral ankle; stride; arm swing.
RIG={2:dict(hip=(-.005,.89),legs={-1:((-.045,.49),(-.048,.09),0),1:((-.045,.49),(-.048,.09),0)},ankle=(-.045,.09),stride=1.12,arms={-1:.05,1:.05},coat=0),
 6:dict(hip=(.05,.93),legs={-1:((-.045,.53),(-.258,.20),-.88),1:((.107,.50),(.14,.094),0)},ankle=(.02,.094),stride=1.26,arms={-1:0,1:.16},coat=.93),
 7:dict(hip=(.05,.86),legs={-1:((-.012,.46),(-.16,.175),-.70),1:((.062,.47),(.062,.12),-.25)},ankle=(.03,.088),stride=1.08,arms={-1:.13,1:.13},coat=.86)}
RIG[7]['arms'][1]=0 # This hand rests on the shoulder bag.
def chain(hip,to,l1,l2):
 dx,dz=to[0]-hip[0],hip[1]-to[1];d=min(hypot(dx,dz),(l1+l2)*.9995);a=atan2(dx,dz);b=acos(np.clip((l1*l1+d*d-l2*l2)/(2*l1*d),-1,1))
 return hip[0]+l1*sin(a+b),hip[1]-l1*cos(a+b)
def reach(z,hip,knee,ankle):return np.interp(-z,[-hip[1],-knee[1],-ankle[1]],[hip[0],knee[0],ankle[0]])
def sides(p,i):
 """Which leg a point belongs to: the nearer one, since feet in mid-stride reach past the middle."""
 hip=RIG[i]['hip'];d=[]
 for side in (-1,1):
  k,a,q=RIG[i]['legs'][side];line=[(hip[0],side*.09,hip[1]),(k[0],side*.075,k[1]),(a[0],side*(.05 if i==7 else .07),a[1]),(a[0]+.15*cos(q)+.05*sin(q),side*(.05 if i==7 else .07),a[1]+.15*sin(q)-.05*cos(q))];best=np.full(len(p),9.)
  for u,v in zip(line,line[1:]):
   u,v=np.array(u),np.array(v);t=np.clip(((p-u)@(v-u))/((v-u)@(v-u)),0,1);best=np.minimum(best,np.linalg.norm(p-u-t[:,None]*(v-u),axis=1))
  d.append(best)
 return np.where(p[:,2]>.6,np.where(p[:,1]>0,1,-1),np.where(d[1]<d[0],1,-1))
def frame(p,i,t,leg,arm,which):
 r=RIG[i];H=p[:,2].max();hip=r['hip'];stand=t is None;ph0=0 if stand else 2*pi*t;x,y,z=p.T;live=0. if stand else 1.
 bounce=-H*(.013+.011*cos(2*ph0-.52))*live-(.006 if stand else 0);sway=.021*sin(ph0-.3)*live;yaw=.086*cos(ph0-.29)*live
 upper=smooth(z,H*.531,H*.805);th=yaw*(1-2.1*upper+.82*smooth(z,H*.849,H*.895));body=p.copy()
 body[:,0]=x*np.cos(th)-y*np.sin(th)+.012*upper*live;body[:,1]=y*np.cos(th)+x*np.sin(th)+sway;body[:,2]=z+bounce
 out=body.copy();pose={}
 for side in (-1,1):
  knee,ankle,pitch=r['legs'][side];ph=(t+(.5 if side<0 else 0))%1. if not stand else 0;ax,az=r['ankle'];stride=r['stride']
  if stand:fx,fz,angle=ax,az,0.
  else:
   dx=stride*(.254-ph+float(smooth(ph,.578,1.)));angle=float(.143*(1-smooth(ph,0,.10))-.56*smooth(ph,.414,.657)+.703*smooth(ph,.66,.953))
   lift=.051*sin(pi*max(0.,(ph-.555)/.445))**2;pivot=.169 if angle<0 else -.068
   fx=ax+dx+pivot*(1-cos(angle))+az*sin(angle);fz=az*cos(angle)-pivot*sin(angle)+lift
  h=(hip[0]-side*.097*yaw,hip[1]+bounce);k=chain(h,(fx,fz),hypot(hip[0]-knee[0],hip[1]-knee[1]),hypot(knee[0]-ankle[0],knee[1]-ankle[1]))
  bone=lambda a,b:atan2(b[0]-a[0],a[1]-b[1])
  thigh=turn(p,hip,bone(h,k)-bone(hip,knee),h);calf=turn(p,ankle,bone(k,(fx,fz))-bone(knee,ankle),(fx,fz));foot=turn(p,ankle,angle-pitch,(fx,fz))
  up=(x-ankle[0])*-sin(pitch)+(z-ankle[1])*cos(pitch);d=np.array([hip[0]-ankle[0],hip[1]-ankle[1]]);d/=np.linalg.norm(d)
  part=blend(blend(foot,calf,smooth(up,-.024,.086)),thigh,smooth((x-knee[0])*d[0]+(z-knee[1])*d[1],-.079,.079))
  part[:,1]+=sway*smooth(z,.11,hip[1])-side*.012*live*(1-smooth(z,.06,hip[1]))
  part=blend(part,body,smooth(z,hip[1]-(.30 if r['coat'] else .15),hip[1]-(.07 if r['coat'] else -.03)));w=(which==side)&(leg>0);out[w]=blend(body[w],part[w],leg[w])
  pose[side]=(h,k,(fx,fz))
 if r['coat']:
  # The coat is pushed by whichever leg is furthest forward and trails to the one behind.
  c=(leg<1)&(z<r['coat']);q=z[c];rest={s:reach(q,hip,*r['legs'][s][:2]) for s in (-1,1)};now={s:reach(q+bounce,*pose[s]) for s in (-1,1)}
  right=smooth(y[c],-.09,.09);own=lambda v:v[-1]*(1-right)+v[1]*right
  front=.45*(own(now)-own(rest))+.55*(np.maximum(now[-1],now[1])-np.maximum(rest[-1],rest[1]));back=.45*(own(now)-own(rest))+.55*(np.minimum(now[-1],now[1])-np.minimum(rest[-1],rest[1]))
  f=smooth(x[c]-(rest[-1]+rest[1])/2,-.12,.12);hang=1-arm[c].max(1) if arm.ndim>1 else 1
  out[c,0]+=(back*(1-f)+front*f)*(1-leg[c])*hang*smooth(-q,-r['coat'],-r['coat']+.2)
 for n,side in enumerate((-1,1)):
  a=r['arms'][side]
  if not a or stand:continue
  ph=(t+(.5 if side<0 else 0))%1.;out=blend(out,turn(body,(hip[0]-.02,H*.79+bounce),-a*cos(ph*2*pi-.16),(hip[0]-.02,H*.79+bounce)),arm[:,n])
 return out
def masks(i,v,ids,picture):
 """Weights read from the clothes themselves: trouser legs and shoes, and arms by distance from the hand along the surface."""
 h,w=picture.shape[:2];c=picture[np.clip((v[:,4]*h).astype(int),0,h-1),np.clip((v[:,3]*w).astype(int),0,w-1)].astype(int);p=v[:,:3];red=c[:,0]-c[:,2];top=c.max(1);z=p[:,2]
 r=RIG[i];pts,common=np.unique(p,axis=0,return_inverse=True);n=len(pts);e=common[ids];e=np.unique(np.sort(np.vstack([e[:,[0,1]],e[:,[1,2]],e[:,[2,0]]]),axis=1),axis=0);e=e[e[:,0]!=e[:,1]]
 mean=lambda q:np.bincount(common,q.astype(float),n)/np.bincount(common,minlength=n)
 dark={2:(top<70),6:(top<115)&(red<16),7:(top<80)&(red<38)}[i];low={2:.12,6:.27,7:.29}[i]
 leg=mean((dark&(z<r['hip'][1]+.03)&(abs(p[:,1])<.2))|(z<low))
 for _ in range(6):
  s=np.bincount(e[:,0],leg[e[:,1]],n)+np.bincount(e[:,1],leg[e[:,0]],n);k=np.bincount(e.ravel(),minlength=n);leg=(leg*2+s)/(k+2)
 leg=smooth(leg,.35,.65)
 near=[[] for _ in range(n)];ln=np.linalg.norm(pts[e[:,0]]-pts[e[:,1]],axis=1)
 for (a,b),d in zip(e,ln):near[a].append((b,d));near[b].append((a,d))
 skin=mean((c[:,0]-c[:,1]>{2:35,6:42,7:35}[i])&(c[:,0]-c[:,1]<95)&(top>{2:150,6:150,7:185}[i])&(z<{2:.93,6:.90,7:.9}[i])&(z>.70)&(abs(p[:,1])>.2));arms=np.zeros((n,2))
 for q,side in enumerate((-1,1)):
  dist=np.full(n,9.);heap=[]
  for a in np.where((skin>.5)&(pts[:,1]*side>0))[0]:dist[a]=0;heap.append((0.,a))
  heapq.heapify(heap)
  while heap:
   d,a=heapq.heappop(heap)
   if d>dist[a] or d>.7:continue
   for b,l in near[a]:
    if d+l<dist[b]:dist[b]=d+l;heapq.heappush(heap,(d+l,b))
  arms[:,q]=1-smooth(dist,.22,.58)
  if i==2:arms[(pts[:,2]<.75)&(leg<.5)&(pts[:,1]*side>.1),q]=1
 for q,side in enumerate((-1,1)):
  if not r['arms'][side]:arms[:,q]=0
 arms*=(1-leg)[:,None];return leg[common],arms[common],common
def build(folder,i):
 v,ids=np.unique(np.fromfile(f'{folder}/raw{i}.bin','<f4').reshape(-1,5),axis=0,return_inverse=True);ids=ids.reshape(-1,3)[:,[0,2,1]];p=v[:,:3].astype(float) # glTF's axes are mirrored
 a,b,c=p[ids].transpose(1,0,2);ids=ids[np.linalg.norm(np.cross(b-a,c-a),axis=1)>1e-7]
 leg,arm,common=masks(i,v,ids,np.asarray(Image.open(f'{folder}/Local{i}.png').convert('RGB')));poses=[];normals=[];which=sides(p,i)
 # Drop the few triangles that fuse one leg to the other.
 low=(p[ids][:,:,2].min(1)<RIG[i]['hip'][1]-.14)&(leg[ids].max(1)>.3)&(np.ptp(which[ids],axis=1)>0)
 if i==2:low|=(p[ids][:,:,2].max(1)<.72)&(np.ptp(leg[ids],axis=1)>.12) # paper bags touching the trousers
 print('bridges',low.sum());ids=ids[~low]
 for k in range(COUNT+1):
  q=frame(p,i,k/COUNT if k<COUNT else None,leg,arm,which);q[:,2]-=q[:,2].min();a,b,c=q[ids].transpose(1,0,2);n=np.cross(b-a,c-a);ix=common[ids.ravel()]
  ns=np.column_stack([np.bincount(ix,weights=np.repeat(n[:,j],3)) for j in range(3)])[common];ns/=np.maximum(np.linalg.norm(ns,axis=1,keepdims=True),1e-12);poses.append(q);normals.append(ns)
 q,n=np.array(poses),np.array(normals);print(i,len(v),'height',q[-1,:,2].max().round(3),'legs',(leg>.5).sum(),'arms',(arm>.5).sum(0))
 return b''.join([struct.pack('<IIIIf',i,len(v),len(ids),COUNT+1,RIG[i]['stride']),v[:,3:].astype('<f4').tobytes(),ids.astype('<u2').tobytes(),np.rint(q*12000).astype('<i2').tobytes(),np.rint(n*127).astype('i1').tobytes()])
if __name__=='__main__':
 data=[build(sys.argv[1],i) for i in RIG]
 with open(sys.argv[2],'wb') as f:f.write(struct.pack('<4sII',b'HDW1',len(data),0));f.write(b''.join(data))
