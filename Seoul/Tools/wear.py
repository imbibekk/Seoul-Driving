"""Fitted street clothes in local actor coordinates, +X forward.
The second moving mesh section follows the same spine as the walk clip.
"""
import numpy as np
from math import sin,cos,pi,copysign
from PIL import Image
from gait import COUNT,encode,spine
import struct

def fabric(root,mats):
 colors=['16191d','272a2e','4e565c','b6bbbd','e3dfd1','95887c','1f334c','8c4836',
         '254d43','a69471','48283a','535055','d08449','a4b6c9','eeeeec','605b54']
 swatches=np.array([list(bytes.fromhex(s)) for s in colors]).reshape(4,4,3)
 y,x=np.indices((512,512))
 thread=np.random.default_rng(9783).normal(0.,3.,(512,512))+2.8*((x+y)%3-1)
 bitmap=np.clip(swatches[y//128,x//128]+thread[:,:,None],0,255).astype('u1')
 Image.fromarray(bitmap).save(root/'Content/Seoul/Data/Carry.png')
 mats['Carry']=dict(color='ffffff',rough=.53,metal=0.,glow=0.,tex='Carry.png',pbr=None)

def curve(a,p):return copysign(abs(a)**p,a)
class Cut:
 def __init__(self):
  self.v=[];self.f=[]
 def surface(self,fn,color,nu,nv,reverse=False):
  start=len(self.v)
  for j,t in enumerate(np.linspace(0,1,nv+1)):
   for k,u in enumerate(np.linspace(0,1,nu+1)):
    self.v.append([*fn(u,t),(color%4+.09+.82*u)*.25,(color//4+.09+.82*t)*.25])
    if k*j:
     a=start+(j-1)*(nu+1)+k-1;b=a+nu+1
     for tri in [(a,a+1,b+1),(a,b+1,b)]:self.f.append(tri[::-1] if reverse else tri)
 def pillow(self,p,d,col,r=.56,n=12):
  def vertex(u,t):
   a=u*2*pi;b=(t-.5)*pi
   q=[curve(v,r) for v in (cos(a)*cos(b),sin(a)*cos(b),sin(b))]
   return [x+y*w for x,y,w in zip(p,d,q)]
  self.surface(vertex,col,n,n//2)
 def tube(self,pts,color,r,wide=None,axis=(0,1,0),n=6):
  p=np.array(pts)
  def unit(q):return q/np.linalg.norm(q,axis=1)[:,None]
  t=unit(np.gradient(p,axis=0))
  side=unit(np.cross(t,axis))
  along=np.cross(t,side)
  def vertex(u,v):
   k=round(u*(len(p)-1));q=2*pi*v
   return p[k]+r*cos(q)*side[k]+(wide or r)*sin(q)*along[k]
  self.surface(vertex,color,len(p)-1,n,True)
 def phones(self,i,col):
  x,y,z,top={0:(-.012,.092,1.64,1.785),1:(-.013,.102,1.521,1.666),4:(-.004,.106,1.648,1.811)}[i]
  dark=1 if col<3 else 5
  self.tube([(x+.014*sin(q),(y+.015)*cos(q),z+(top-z)*sin(q)) for q in np.linspace(.22,pi-.22,23)],col,.006,.016,(1,0,0),8)
  for s in [-1,1]:
   self.pillow((x,s*(y+.003),z),(.043,.017,.054),dark,.8,16)
   self.pillow((x,s*(y+.018),z),(.041,.017,.053),col,.77,16)
   self.pillow((x,s*(y+.033),z),(.031,.003,.038),3 if col==4 else 2,.85)
   self.pillow((x,s*(y+.036),z),(.028,.003,.035),col,.84)
   self.pillow((x,s*(y+.04),z+.013),(.009,.001,.002),3)
 def cap(self,i,col):
  x,z,w,d={0:(-.009,1.696,.096,.113),1:(-.021,1.576,.102,.114)}[i]
  # Six cloth panels and a bent visor with a second row of stitching.
  def crown(u,v):
   a=2*pi*u;b=v*pi*.5;k=curve(cos(b),.78)
   return x+d*cos(a)*k,w*sin(a)*k,z+.102*curve(sin(b),.93)+.009*cos(a)*k
  self.surface(crown,col,32,9)
  for a in range(6):
   self.tube([crown((a+.5)/6,v) for v in np.linspace(.01,.96,12)],1 if col==0 else col,.0016,axis=(0,0,1))
  self.pillow((x,0,z+.103),(.009,.009,.005),col)
  def bill(u,v):
   a=2*u-1
   return x+.066+.111*v*(1-.38*a*a),.087*a,z+.011-.019*a*a-.016*v
  self.surface(bill,col,16,4,True)
  self.surface(lambda u,v:np.add(bill(u,v),[0,0,-.004]),1,16,3)
  self.tube([bill(u,1) for u in np.linspace(0,1,25)],col,.003,axis=(0,0,1))
  self.tube([bill(u,.937) for u in np.linspace(0,1,25)],2,.0007,axis=(0,0,1))
  for sign in [-1,1]:
   self.tube([(x+.112,sign*.013,z+.032),(x+.107,sign*.006,z+.043),(x+.103,sign*.014,z+.054)],4,.0023)
 def mask(self,i,col):
  x,w,z,ear={0:(.122,.078,1.603,1.64),1:(.103,.073,1.483,1.529),4:(.137,.08,1.597,1.648),5:(.157,.085,1.473,1.518)}[i]
  def pt(u,v):
   a=u*2.-1
   return (x-(.069 if i==5 else .09)*abs(a)**1.9-.025*(1.-v)**3+.007*sin(pi*v),a*w*(.87+.13*v),z+(v-.5)*(.104-.05*a*a)+.004*a*a)
  self.surface(pt,col,20,7)
  for q in (.035,.947):
   self.tube([pt(u,q) for u in np.linspace(0,1,25)],col,.0018,axis=(0,0,1))
  self.tube([pt(.5,v) for v in np.linspace(0,1,9)],col,.0017)
  for side in [-1,1]:
   end=(side+1)*.5
   self.tube([pt(end,.06),(x-.102,side*(w+.009),z-.009),(x-.146,side*(w+.003),ear-.011),
    (x-.14,side*(w-.004),ear+.022),(x-.102,side*(w+.01),ear+.012),pt(end,.98)],col,.0018)
 def bag(self,i,col):
  # Small commuter daypack, off-centre zipper pulls and stitched webbing.
  dx=.014 if i==4 else 0.
  def pouch(x,y,z,a,b,c,m,p=.4,n=16):
   self.pillow((x+dx,y,z),(a,b,c),m,p,n)
  pouch(-.219,0,1.212,.089,.159,.216,col,.56,24)
  pouch(-.219,0,1.05,.087,.156,.059,1)
  pouch(-.299,0,1.145,.042,.14,.104,col,.42,20)
  pouch(-.334,0,1.209,.01,.13,.006,0)
  pouch(-.343,.092,1.196,.003,.007,.015,3)
  pouch(-.344,.092,1.174,.004,.006,.014,1)
  pouch(-.313,0,1.31,.01,.048,.024,1)
  for a in (-.022,0,.022):pouch(-.324,a,1.31,.0015,.007,.005,4)
  def seam(u):
   return -.235+dx,.16*curve(cos(u),.48),1.205+.221*curve(sin(u),.58)
  self.tube([seam(q) for q in np.linspace(-.7,pi+.7,33)],0,.005,axis=(1,0,0))
  self.tube([(-.197+dx,.055*cos(u),1.413+.054*sin(u)) for u in np.linspace(0,pi,11)],1,.006,.011,(1,0,0))
  for s in [-1,1]:
   pouch(-.22,.157*s,1.13,.068,.019,.085,1)
   pouch(-.22,.168*s,1.202,.066,.012,.009,2)
   shoulder=.017 if i==4 else 0.
   self.tube([(-.225,.111*s,1.372),(-.162,.134*s,1.451),(-.092,.131*s,1.488+shoulder),(-.051,.127*s,1.502+shoulder),
    (-.004,.123*s,1.493+shoulder),(.05,.122*s,1.443+shoulder),(.1+shoulder,.122*s,1.36),(.12+shoulder,.128*s,1.27),(.126+shoulder,.132*s,1.18),
    (.108+shoulder,.143*s,1.115),(.062,.171*s,1.077),(-.057,.179*s,1.062),(-.198,.147*s,1.039)],1,.009,.026)
   pouch(.125,.131*s,1.18,.012,.03,.019,0)
   pouch(.138,.131*s,1.179,.003,.021,.005,2)

# Clip number is implicit in this list. Outfit 0 is the untinted base.
looks=[(0,[2,4],[('bag',6),('cap',0)]),(0,[3],[('phones',2)]),
       (1,[2],[('phones',4)]),(1,[1],[('cap',8)]),
       (4,[3],[('bag',11),('phones',4)]),(4,[4,1],[('mask',0)]),
       (5,[3,1],[('mask',14)]),(0,[1],[('mask',0)]),(1,[4],[('mask',14)])]

def build(root,meshes,objects,mats,outfits,anchors):
 fabric(root,mats)
 packed=bytearray(b'HDG1'+struct.pack('<I',len(looks)))
 styles={}
 samples={}
 for j,(i,variants,pieces) in enumerate(looks):
  for variant in variants:styles['Local%d_%d'%(i,variant)]=j
  cut=Cut()
  for kind,col in pieces:getattr(cut,kind)(i,col)
  verts=np.array(cut.v);ids=np.array(cut.f)
  p=verts[:,:3];a,b,c=p[ids].transpose(1,0,2)
  ids=ids[np.linalg.norm(np.cross(b-a,c-a),axis=1)>1.4e-7]
  _,common=np.unique(p.round(6),axis=0,return_inverse=True)
  ix=common[ids.ravel()]
  frames=[];normals=[]
  h,stride,base=anchors[i]
  for k in range(COUNT+1):
   v=p.copy()
   if k<COUNT:
    v=spine(p,h,k/COUNT)[0]
    v[:,2]+=base[k]
   a,b,c=v[ids].transpose(1,0,2)
   n=np.cross(b-a,c-a)
   normal=np.column_stack([np.bincount(ix,weights=np.repeat(q,3),minlength=common.max()+1) for q in n.T])[common]
   normal/=np.maximum(np.linalg.norm(normal,axis=1,keepdims=True),1e-12)
   frames.append(v);normals.append(normal)
   if k in (3,19,COUNT):samples[j,k]=np.column_stack([v,verts[:,3:]])[ids].astype('<f4').tobytes()
  packed+=struct.pack('<I',i)+encode((verts,ids,stride,np.array(frames),np.array(normals)))
 wear={};assigned=[]
 for slot,style in outfits.items():
  label=objects[int(slot)][0];moving=label.startswith('Stroll')
  j=styles.get(style,255)
  # Keep the market hoodie bare to vary its silhouette from the station scene.
  if label.startswith('Stroll4') and style=='Local4_3' and objects[int(slot)][2]>10:j=255
  if moving:assigned.append(j)
  if j==255:continue
  k=int(label.split('_')[1]) if moving else COUNT
  name='Wear%d_%d'%(j,k)
  wear[slot]=name
  if name not in meshes:meshes[name]['Carry'].extend(samples[j,k])
 packed+=struct.pack('<I',len(assigned))+bytes(assigned)
 (root/'Content/StreetData/gear.bin').write_bytes(packed)
 print(len(wear),'accessory sets fitted,',sum(j!=255 for j in assigned),'walking')
 return wear
