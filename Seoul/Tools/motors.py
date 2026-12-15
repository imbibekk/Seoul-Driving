"""Split three originally rigid cars into UV-preserving shells and articulated running gear."""
from pathlib import Path
import numpy as np
# Reuse metric triangle writer, plate and trim conventions.
exec((Path(__file__).with_name('fleet.py')).read_text().split('specs=[')[0])
dst=root/'Reference/Motors';dst.mkdir(exist_ok=True)
ref=root/'Reference'
base=json.loads((ref/'Engine.json').read_bytes())['groups']
cars=[('CarPaint',1.506,-1.294,.774,.344,.113),('CarWhite',1.474,-1.315,.785,.354,.110),('CarTaxi',1.423,-1.289,.764,.339,.105)]
def arch(x,sign,r):
 R=r+.054
 # Remove the extrusion of a semicircular arch down to the road, not a circular decal.
 planes=[(0,-sign,0,.397),(1,0,0,-x-R),(-1,0,0,x-R)]
 for i in range(22):
  a=pi*(i+.5)/22
  planes.append((cos(a),0,sin(a),-x*cos(a)-r*sin(a)-R))
 return np.array(planes)
def trim(data,planes):
 coeff=planes[:,:3];right=planes[:,3]
 values=data[:,:,:3]@coeff.T+right
 outside=(values.min(axis=1)>=0).any(axis=1)
 overlap=~outside&(values.max(axis=1)>0).any(axis=1)
 keep=[]
 for tri in data[overlap]:
  p=list(tri)
  for axis,c in zip(coeff,right):
   if not p:break
   neg=[];pos=[]
   a=p[-1];d=a[:3]@axis+c
   for b in p:
    e=b[:3]@axis+c
    if (e>=0)!=(d>=0):
     cut=a+(b-a)*(d/(d-e))
     pos.append(cut);neg.append(cut)
    (pos if e>=0 else neg).append(b)
    a,d=b,e
   for k in range(1,len(pos)-1):keep.append((pos[0],pos[k],pos[k+1]))
   p=neg
 q=np.array(keep)
 areas=np.linalg.norm(np.cross(q[:,1,:3]-q[:,0,:3],q[:,2,:3]-q[:,0,:3]),axis=1)
 return np.concatenate((data[outside],q[areas>1.e-8]))
def liner(x,sign,r,track):
 # Deep black wheelhouse with a rolled lip. The backing closes the cut behind the tyre.
 R=(r+.054)/cos(pi/44)
 outline=[(x+R,.234)]+[(x+R*cos(i*pi/22),r+R*sin(i*pi/22)) for i in range(23)]+[(x-R,.214)]
 def at(q,y,d=0):
  t,z=q;return t+d*(t-x)/R,sign*y,z+d*max(0.,z-r)/R
 for p,q in zip(outline,outline[1:]):
  n=(x-p[0],0,r-p[1])
  outer=track+.115
  quad(B,at(p,.38),at(q,.38),at(q,outer),at(p,outer),n)
  quad(B,at(p,outer),at(q,outer),at(q,outer+.001,.012),at(p,outer+.001,.012),(0,sign,0))
  quad(B,at(p,outer+.001,.012),at(q,outer+.001,.012),at(q,.78,.023),at(p,.78,.023),(-n[0],0,-n[2]))
  center=(x,sign*.396,r)
  quad(B,center,at(p,.396),at(q,.396),center,(0,sign,0))
 a=outline[0];b=outline[-1];quad(B,center,at(a,.396),at(b,.396),center,(0,sign,0))
def shell(spec):
 name,front,rear,tr,r,w=spec;reset()
 for m,start,n in base[name]:
  data=np.fromfile(ref/'Hongdae.bin','<f4',count=15*n,offset=start).reshape(n,3,5).astype(float)
  if m==name:
   for x in (front,rear):
    for sign in (-1,1):
     data=trim(data,arch(x,sign,r));liner(x,sign,r,tr)
  parts[m].extend(data.astype('<f4').tobytes())
 export(name+'Drive')
def rim(label,r,w,kind):
 reset()
 def p(a,y,t):return r*t*cos(a),w*y,r*t*sin(a)
 def ring(mat,a,b,c,d,n=48):
  for i in range(n):
   t=i*2*pi/n;j=(i+1)*2*pi/n;mid=(t+j)*.5
   quad(mat,p(t,a,b),p(j,a,b),p(j,c,d),p(t,c,d),(cos(mid)*(c-a)*w,(b-d)*r,sin(mid)*(c-a)*w))
 ratio=[.713,.665,.655,.693,.661,.63][kind]
 # Shoulder and sidewall, three rain channels and a stepped bead.
 last=(-.92,0.)
 for m,y,t in [(B,-.92,.838),(B,-.87,.946),(B,-.73,.989),(B,-.58,1),(B,-.51,1),(B,-.495,.983),(B,-.412,.983),(B,-.394,1),(B,-.045,1),(B,-.03,.983),(B,.03,.983),(B,.045,1),(B,.394,1),(B,.412,.983),(B,.495,.983),(B,.51,1),(B,.66,.998),(B,.85,.969),(B,.972,.918),(B,1,.82),(B,.984,ratio+.025),(S,.989,ratio+.01),(A,1,ratio),(A,.995,ratio-.034),(S,.89,ratio-.06),(S,.37,ratio-.07),(B,.37,0)]:
  ring(m,*last,y,t);last=y,t
 ring(S,.562,ratio-.132,.562,.16)
 ring(A,.57,ratio-.158,.57,ratio-.201)
 # Machined five-bolt hub, bevelled split spokes and vent holes.
 def circle(x,z,rad,y,m,n=10):
  for i in range(n):
   a=i*2*pi/n;b=(i+1)*2*pi/n;pt=(x,y,z)
   quad(m,pt,(x+rad*cos(a),y,z+rad*sin(a)),(x+rad*cos(b),y,z+rad*sin(b)),pt,(0,1,0))
 count=[5,8,6,5,6,6][kind]
 for i in range(count):
  a=i*2*pi/count
  for j in (-1,1) if kind in (0,2,3) else (1,):
   da=a+j*.113 if kind in (0,2,3) else a
   swing=(j*.135 if kind in (0,2,3) else .21 if kind!=5 else 0.)
   def polar(l,t,W,y):return (l*cos(t)-W*sin(t),w*y,l*sin(t)+W*cos(t))
   def blade(y,offset):
    half=[.011,.018,.012,.012,.023,.035][kind]+offset
    return [polar(l,t,d,y) for l,t,d in [(.05,da,-.018-offset),(.05,da,.018+offset),(r*(ratio-.015),da+swing,half),(r*(ratio-.015),da+swing,-half)]]
   f=blade(.978,0);g=blade(.859,.006);quad(A,*f,(0,1,0))
   for k in range(4):
    l=(k+1)%4
    quad(S,f[k],g[k],g[l],f[l],(0,1,0))
 ring(A,.99,.201,.99,.121,32);circle(0,0,r*.124,w*.995,S,24)
 for i in range(5):
  a=i*pi*.4;circle(.053*cos(a),.053*sin(a),.007,w*1.007,B)
  circle(.053*cos(a),.053*sin(a),.0044,w*1.015,A,6)
 for i in range(20):
  a=i*pi*.1;circle(.137*cos(a),.137*sin(a),.0046,.579*w,B,6)
 block(B,.006,w*1.007,-.012,.027,.003,.009)
 block(A,0,w*1.029,0,.032,.002,.009)
 export('RoadRim'+label)
def lorry():
 reset()
 src=ref/'Fleet'
 for mat,off,n in json.loads((src/'Engine.json').read_bytes())['groups']['FleetDelivery']:
  with (src/'Hongdae.bin').open('rb') as stream:
   stream.seek(off);parts[mat].extend(stream.read(60*n))
 # Cab liner, ladder frame and axle housings behind the visible wheel openings.
 for side in [-1,1]:
  block(B,0,side*.375,.52,3.97,.129,.28)
  for x in [-1.409,1.409]:
   block(B,x,side*.48,.475,.80,.08,.42)
   block(S,x,side*.537,.435,.092,.062,.324)
   block(B,x,side*.556,.588,.14,.075,.061)
 for x in [-1.409,1.409]:
  block(S,x,0,.304,.099,1.449,.109)
  block(B,x,0,.312,.264,.303,.21)
 export('DeliveryDrive')
if __name__=='__main__':
 lorry()
 for i,spec in enumerate(cars):
  shell(spec);rim(spec[0],spec[4],spec[5],i)
 for name,r,w,k in [('Crossover',.355,.114,3),('Hatch',.303,.098,4),('Delivery',.304,.097,5)]:rim(name,r,w,k)
 (dst/'Hongdae.bin').write_bytes(raw)
 (dst/'Engine.json').write_text(json.dumps(dict(groups=groups,triangles=stats,sha256=hashlib.sha256(raw).hexdigest(),cars=cars),indent=1)+'\n')
