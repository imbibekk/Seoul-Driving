"""Driver-space interior in metres. +X faces the road and +Y faces the passenger."""
from pathlib import Path
from collections import defaultdict
from math import pi,sin,cos
import numpy as np,json
dest=Path(__file__).resolve().parents[1]/'Reference/Cockpit'
dest.mkdir(exist_ok=True)
groups={}
def part(name):
 global mesh
 groups[name]=mesh=defaultdict(list)
def face(m,a,b,c,d):
 mesh[m].extend(((*a,0,1),(*b,0,0),(*c,1,0),(*a,0,1),(*c,1,0),(*d,1,1)))
def tube(m,a,b,r,n=10,r2=None):
 a,b=np.array(a),np.array(b)
 u=b-a;u=u/np.linalg.norm(u)
 v=np.cross(u,[0,0,1] if abs(u[2])<.97 else [1,0,0]);v/=np.linalg.norm(v);w=np.cross(u,v)
 ring=[cos(i*2*pi/n)*v+sin(i*2*pi/n)*w for i in range(n)]
 for p,q in zip(ring,ring[1:]+ring[:1]):face(m,a+p*r,a+q*r,b+q*(r2 or r),b+p*(r2 or r))
def pad(mat,x,y,z,width,height,depth,rad=.004,lean=0,yaw=0,bevel=.001):
 # Driver-facing radiused panel with a rolled lip.
 rad=min(rad,width*.499,height*.499)
 bevel=min(bevel,rad*.85,depth*.35)
 def point(a,b,t):return (x+t+lean*b+yaw*a,y+a,z+b)
 ring=[]
 for j,(sy,sz) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
  for i in range(5):
   angle=pi*(j+i/4)/2
   ring.append((sy*(width/2-rad),sz*(height/2-rad),cos(angle),sin(angle)))
 def loop(t,dr):return [point(a+c*(rad-dr),b+s*(rad-dr),t) for a,b,c,s in ring]
 sections=[loop(0,bevel),loop(.29*bevel,.29*bevel),loop(bevel,0),loop(depth,0)]
 for j in range(len(ring)):
  k=(j+1)%len(ring)
  for a,b in zip(sections,sections[1:]):face(mat,a[j],a[k],b[k],b[j])
  for p,q,c in ((k,j,0),(j,k,3)):
   mesh[mat].extend(((*point(0,0,depth if c else 0),.5,.5),(*sections[c][p],0,1),(*sections[c][q],1,1)))
def lcd(mat,x,y,z,w,h,lean=0,yaw=0):
 def p(a,b):return (x+a*yaw*w+b*lean*h,y+a*w,z+b*h)
 face(mat,p(-.5,-.5),p(-.5,.5),p(.5,.5),p(.5,-.5))
leather,trim,alloy,black,glow,seam='DashLeather DashTrim DashSteel DashBlack DashAccent DashThread'.split()
part('Cockpit')
pad(leather,.59,.35,-.49,1.89,.50,.51,.11,bevel=.042)
pad(trim,.575,.35,-.349,1.87,.12,.15,.036,bevel=.016)
pad(glow,.573,.35,-.309,1.824,.003,.003,.001)
pad(alloy,.573,.35,-.316,1.824,.005,.003,.002)
for i in range(198):
 y=-.529+.009*i
 tube(seam,(.587,y,-.276),(.587,y+.005,-.276),.00085,5)
# Instrument hood, cluster, centre console and air registers
for mat,y,z,x,w,h,oy in [('DashCluster',0,-.246,.539,.372,.154,0),('DashMap',.424,-.241,.521,.317,.194,-.206)]:
 for m,d,g in ((leather,.01,.068),(alloy,.003,.038),(black,0,.032)):
  pad(m,x+d,y,z,w+g,h+g,.104,.018,.17,oy,.006)
 lcd(mat,x-.0015,y,z,w,h,.17,oy)
pad(leather,.535,0,-.145,.441,.018,.207,.012,bevel=.009)
for y,w in ((-.377,.195),(.44,.32),(.948,.421)):
 pad(alloy,.553,y,-.39,w+.01,.092,.098,.015)
 pad(black,.549,y,-.39,w,.086,.082,.012)
 for i in range(6):pad(trim,.546,y,-.42+.012*i,w-.014,.004,.018)
 pad(alloy,.536,y,-.39,.032,.013,.025)
for y in (.28,.59):
 for m,x,r in ((black,.535,.032),(alloy,.518,.025),(black,.516,.021)):
  pad(m,x,y,-.465,r*2,r*2,.045,r)
 pad(glow,.514,y,-.45,.002,.009,.005)
for s in (-1,1):
 y=.35+s*.945
 pad(leather,-.64,y,-.475,.153,.584,1.61,.073)
 pad(trim,-.25,y-s*.079,-.273,.021,.056,1.14,.01)
 tube(glow,(-.2,y-s*.091,-.259),(.64,y-s*.091,-.259),.0018)
 for off,r,m in ((0,.057,leather),(-.051,.017,black),(.052,.017,black),(-.03,.004,trim)):
  tube(m,(.968,y+off,-.238),(.314,y+off-s*.105,.29),r,18,r*.85)
 tube(black,(-.78,y-s*.085,.243),(.35,y-s*.085,.243),.031,14)
pad(leather,-.78,.35,.308,1.874,.131,1.23,.051,bevel=.016)
pad(black,.442,.35,.259,1.79,.035,.063,.017)
for y in (-.075,.757):pad(trim,.401,y,.261,.462,.066,.058,.02)
for y,z,x,w,h,oy,mat in ((.257,.128,.488,.204,.061,-.25,'DashMirror'),(-.705,-.045,.778,.159,.104,.23,'DashWing')):
 pad(black,x,y,z,w+.031,h+.032,.064,.026,.04,oy,.011)
 pad(trim,x-.003,y,z,w+.009,h+.009,.022,.011,.04,oy)
 lcd(mat,x-.005,y,z,w,h,.04,oy)
tube(black,(.491,.257,.280),(.518,.259,.147),.015)
tube(black,(.744,-.536,-.18),(.81,-.707,-.057),.022)
for s in (-1,1):
 tube(black,(.558,0,-.355),(.552,.23*s,-.286),.012)
 tube(trim,(.555,.17*s,-.303),(.552,.232*s,-.286),.019)
 for i in range(3):tube(seam,(.535,s*(.201+i*.007),-.288),(.537,s*(.201+i*.007),-.281),.001)
pad(black,.503,0,-.407,.166,.149,.361,.073)
pad(black,-.68,.35,-.79,1.97,.17,1.69,.033)
pad(leather,-.23,.389,-.676,.331,.323,.876,.047)
pad(trim,-.198,.388,-.519,.308,.069,.78,.033)
pad(black,-.137,.388,-.487,.248,.052,.685,.015)
for x in (.02,.17):tube(trim,(x,.389,-.46),(x,.389,-.45),.062,28)
pad(black,.372,.389,-.593,.372,.225,.29,.039)
face('DashRain',(.991,-.58,-.21),(.438,-.58,.288),(.438,1.28,.288),(.991,1.28,-.21))
part('CarBonnet')
for i in range(40):
 def hood(k,t):
  a=k/20-1
  return (.90+1.52*t-.118*a*a,.36+a*.981,-.221-.083*t*t-.041*a*a+.017*np.exp(-((abs(a)-.665)*25)**2))
 for j in range(6):face('DashHood',hood(i,j/6),hood(i,(j+1)/6),hood(i+1,(j+1)/6),hood(i+1,j/6))
part('WindscreenArm')
tube(black,(0,0,0),(0,-.362,.014),.007,9,.004)
tube(black,(0,-.108,.01),(0,-.692,.01),.006,9)
tube(trim,(0,-.26,.013),(0,-.47,.013),.008,9)
part('CarSteering')
def rim(a,b,r,c=.18):return (r*cos(b),(c+r*sin(b))*sin(a),(c+r*sin(b))*cos(a))
for j in range(128):
 a=j*pi/64;d=(j+1)*pi/64;r=.0185+.0032*sin(a)**8
 for i in range(18):
  b,e=i*pi/9,(i+1)*pi/9
  face(glow if j in (0,127) else leather,rim(a,b,r),rim(a,e,r),rim(d,e,.0185+.0032*sin(d)**8),rim(d,b,.0185+.0032*sin(d)**8))
 if j%2: tube(seam,rim(a,3.97,r+.0003),rim(d,3.97,r+.0003),.00076,5)
for s in (-1,1):
 pad(trim,-.009,.114*s,-.006,.131,.061,.037,.016,bevel=.006)
 pad(black,-.012,.116*s,0,.078,.04,.016,.009)
 for i in range(3):
  y=s*(.092+.023*i)
  pad(leather,-.014,y,0,.021,.03,.006,.005)
  pad(seam,-.015,y,0,.009,.0018,.002)
  if i==2:pad(seam,-.015,y,0,.0018,.009,.002)
 tube(alloy,(-.004,.064*s,-.034),(.004,.164*s,-.034),.0045)
 tube(trim,(.011,.046*s,-.042),(.008,.026*s,-.177),.018)
 tube(alloy,(-.005,.045*s,-.044),(-.005,.023*s,-.17),.004)
pad(alloy,-.026,0,0,.168,.137,.052,.065,bevel=.008)
pad(leather,-.037,0,0,.162,.131,.05,.061,bevel=.013)
for i in range(3):
 tube(alloy,(-.038,-.018+.012*i,-.008),(-.038,-.007+.012*i,.009),.0027,8)
doc={}
with (dest/'Hongdae.bin').open('wb') as f:
 for name,d in groups.items():
  doc[name]=[]
  for m,v in d.items():
   doc[name].append([m,f.tell(),len(v)//3])
   f.write(np.array(v,dtype='<f4').tobytes())
(dest/'Engine.json').write_text(json.dumps(dict(groups=doc),indent=2))
