# Fit trim on the actual CC0 car bodies. Cast longitudinal rays through
# the triangles in the imported primitive and select the visible surface.
from functools import lru_cache
mat('PrivacyGlass','0f1723',.087,.6)
mat('Smoke','111317',.18,.36)
mat('BrakeLens','870814',.207,.33,.23)
mat('Diode','ff2511',.214,.06,3.9)
def coachwork(name):
 v=np.frombuffer(meshes[name][name],'<f4').reshape(-1,3,5)[:,:,:3].astype(float)
 def caster(side):
  A,B,C=v[(v[:,:,0]*side).max(1)>1.].transpose(1,0,2)
  a,b=B-A,C-A
  den=a[:,1]*b[:,2]-a[:,2]*b[:,1]
  ok=abs(den)>1.e-12
  k=np.stack([A[:,0],A[:,1],A[:,2],a[:,0],a[:,1],a[:,2],b[:,0],b[:,1],b[:,2],np.where(ok,den,1.)],axis=1)[ok]
  lo,hi=np.minimum.reduce([A,B,C])[ok],np.maximum.reduce([A,B,C])[ok]
  @lru_cache(None)
  def x_at(y,z):
   x0,y0,z0,dx,dy,dz,ex,ey,ez,d=k[(lo[:,1]<=y)&(hi[:,1]>=y)&(lo[:,2]<=z)&(hi[:,2]>=z)].T
   u=((y-y0)*ez-(z-z0)*ey)/d;w=((z-z0)*dy-(y-y0)*dz)/d
   depth=side*(x0+dx*u+ex*w)
   return depth[(u>=0)&(w>=0)&(u+w<=1)].max(initial=0.)
  return x_at
 rear=caster(-1);nose=caster(1)
 def band(material,y0,y1,h0,h1,offset,n=24,steps=1,tilt=0.,end=-1,taper=0.):
  def pt(i,j):
   u=i/n;t=j/steps
   y=(y0+(y1-y0)*u)*(1-t*taper);z=h0+(h1-h0)*t+u*tilt
   d=(rear if end==-1 else nose)(y,z)
   assert d>.82,(name,material,y,z,d)
   return (end*(d+offset),y,z)
  for j in range(steps):
   for i in range(n):
    q=[pt(i,j),pt(i+1,j),pt(i+1,j+1),pt(i,j+1)]
    quad(material,*(q if end*(y1-y0)>0 else q[::-1]))
 for s in (-1,1):
  band('Smoke',s*.254,s*.751,.717,.826,.012,28,5,.019)
  band('BrakeLens',s*.273,s*.738,.732,.811,.019,27,4,.019)
  for j in [0,1]:
   h=.758+.034*j
   band('Diode',s*(.361-j*.075),s*.728,h,h+.012,.025,27,1,.018)
  for j in range(6):
   u=.52+.031*j
   band('Diode',s*u,s*(u+.012),.754,.802,.027,2,2)
  band('Smoke',s*.356,s*.683,.559,.644,.013,20,4,.025,1)
  band('LED',s*.394,s*.663,.605,.621,.021,20,1,.025,1)
  band('BrakeLens',s*.438,s*.645,.386,.41,.012,16,2)
 if name!='CarPaint':return
 band('Smoke',-.303,.303,.753,.792,.014,28,3)
 band('Satin',-.295,.295,.78,.789,.021,28)
 band('Silver',-.042,.042,.696,.72,.018,5,2)
 band('Smoke',-.63,.63,.912,.931,.019,48,2)
 band('PrivacyGlass',-.616,.616,.987,1.253,.027,38,16,taper=.171)
 for j in range(10):
  h=1.009+j*.022;w=.592-j*.008
  band('Frame',-w,w,h,h+.0009,.039,32)
 for s in [-1,1]:
  band('Silver',s*.603,s*.617,.991,1.246,.038,2,15,taper=.171)
 band('Smoke',-.619,.619,.979,.99,.041,48,2)
 band('Smoke',-.515,.515,1.245,1.257,.042,48,2)
 band('Smoke',-.654,.654,.314,.37,.022,42,5)
 for s in [-1,1]:
  p=(s*.447,.312)
  rod('Silver',(-2.211,*p),(-2.315,*p),.058,18)
  rod('Rubber',(-2.315,*p),(-2.318,*p),.049,18)
