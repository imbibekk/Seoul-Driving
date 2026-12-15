"""Original metric vehicle bodies, trim, axles and static variants for the City level."""
from math import sin,cos,pi,atan2,hypot,sqrt
from collections import defaultdict
from pathlib import Path
import struct,json,hashlib
root=Path(__file__).resolve().parents[1]
dst=root/'Reference/Fleet'
dst.mkdir(exist_ok=True)
groups={};raw=bytearray();stats={}
def reset():
 global parts
 parts=defaultdict(bytearray)
def export(name):
 groups[name]=[];n=0
 for mat,b in parts.items():
  assert b and len(b)%60==0
  groups[name].append([mat,len(raw),len(b)//60]);raw.extend(b);n+=len(b)//60
  assert mat in ('FleetLettering','FleetCoat','FleetGlass','FleetAlloy','FleetTyre','FleetSteel','FleetPanel') or (root/('Content/Seoul/Materials/M_'+mat+'.uasset')).exists(),mat
 print(name,n,len(parts));stats[name]=n
def quad(m,a,b,c,d,normal):
 p=[a,b,c,d]
 uv=[(1,1),(0,1),(0,0),(1,0)]
 for j,k in [(1,2),(2,3)]:
  x,y,z=[b-a for a,b in zip(p[0],p[j])]
  X,Y,Z=[b-a for a,b in zip(p[0],p[k])]
  v=(y*Z-z*Y,z*X-x*Z,x*Y-y*X)
  if sum(t*t for t in v)<1.e-18:continue
  if sum(u*t for u,t in zip(v,normal))<0:j,k=k,j
  parts[m].extend(struct.pack('<15f',*a,*uv[0],*p[j],*uv[j],*p[k],*uv[k]))
def block(m,x,y,z,w,d,h,a=0):
 u,v=cos(a),sin(a)
 pts=[(x+i*w*u/2-j*d*v/2,y+i*w*v/2+j*d*u/2,z-h/2) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]]
 top=[(i,j,z+h/2) for i,j,_ in pts]
 for k,b in enumerate(pts):
  l=(k+1)%4;c=pts[l];quad(m,b,c,top[l],top[k],(c[1]-b[1],b[0]-c[0],0))
 quad(m,*top,(0,0,1));quad(m,*pts,(0,0,-1))
def spoke(m,x,y,z,s,r,R,w,W,t,lean=0):
 p=[]
 for rad,b,t0 in [(r,-w,t),(r,w,t),(R,W,t+lean),(R,-W,t+lean)]:
  p.append((x+rad*cos(t0)-b*sin(t0),y,z+rad*sin(t0)+b*cos(t0)))
 quad(m,*p,(0,s,0))
C='FleetCoat';G='FleetGlass';B='FleetTyre';A='FleetAlloy';S='FleetSteel';P='FleetPanel'
def wheel(x,y,z,s,r,kind):
 # Positive Y is outboard on the right. The hub is also the rotation pivot.
 w=[.114,.098,.097][kind];N=32
 bands=[(B,-w*.83,.0),(B,-w*.83,.79),(B,-w*.76,.94),(B,-w*.55,.99),(B,0,1),(B,w*.69,.991),(B,w*.94,.943),(B,w,.827),(B,w*.96,.75),(A,w*.96,.732),(A,w*.92,.684),(S,w*.36,.675),(S,w*.36,0)]
 def pt(t,u,v):return (x+r*v*cos(t),y+u*s,z+r*v*sin(t))
 for i,(m,u,v) in enumerate(bands[1:]):
  _,u0,v0=bands[i]
  for q in range(N):
   t=q*2*pi/N;T=(q+1)*2*pi/N;mid=(t+T)/2
   quad(m,pt(t,u0,v0),pt(T,u0,v0),pt(T,u,v),pt(t,u,v),(cos(mid)*(u-u0),s*(v0-v)*r,sin(mid)*(u-u0)))
 for j in range(5 if kind==0 else 6):
  t=j*pi/(2.5 if kind==0 else 3)
  if kind==0:
   for k in [-1,1]:spoke(A,x,y+s*w*.94,z,s,.032,r*.71,.017,.013,t+k*.08,k*.215)
  elif kind==1:spoke(A,x,y+s*w*.94,z,s,.028,r*.70,.026,.017,t,.26)
  else:spoke(A,x,y+s*w*.94,z,s,.026,r*.70,.036,.057,t)
  spoke(S,x,y+s*w*.98,z,s,.031,.045,.007,.007,t)
 for j in range(12):
  t=j*pi/6;T=t+pi/6
  quad(A,(x,y+s*w*.956,z),pt(t,w*.956,.186),pt(T,w*.956,.186),(x,y+s*w*.956,z),(0,s,0))
def plate(x,z,s):
 block(S,x,0,z,.02,.556,.149)
 xx=x+.011*s
 quad('Plate20',(xx,-.258*s,z-.064),(xx,.258*s,z-.064),(xx,.258*s,z+.064),(xx,-.258*s,z+.064),(s,0,0))
def lamps(x,w,z,s,kind):
 for side in [-1,1]:
  def bar(m,u,h,b,d,o):block(m,x+s*o,side*u,h,.014,b,d)
  if s>0:
   bar(S,w*.7,z,w*.46,.114,.007)
   bar('LED',w*.70,z+.025,w*.398,.019,.019)
   bar('LED',w*.858,z-.009,.026,.064,.02)
   for i in range(3):bar(A,w*(.52+.078*i),z-.022,.042,.025,.017)
   bar(B,w*.72,z-.245,.193,.122,.006);bar(A,w*.72,z-.212,.163,.011,.018)
  else:
   bar('BrakeLens',w*.71,z,w*.43,.105,.009)
   bar('Diode',w*.711,z+.023,w*.4,.017,.02)
   bar('Diode',w*.83,z-.016,.117,.014,.02)
   if kind==0:
    bar('BrakeLens',w*.861,z-.112,.084,.18,.009)
    bar('Diode',w*.861,z-.104,.018,.178,.02)
    bar('Diode',w*.812,z-.193,.081,.02,.02)
   for j in range(3):bar('Diode',w*(.563+.054*j),z-.015,.016,.036,.021)
def body(kind,L,w,ax,r,track,h):
 # Stations along the length. The bottom edge follows four cut-out arches.
 R=r+.071
 X={-L,L,0,*[v*.08 for v in range(-11,12)]}
 for s in [-1,1]:
  X.update(s*(L-u) for u in [0,.025,.06,.105,.16,.23,.32,.49,.66])
  X.update(s*ax+R*cos(i*pi/20) for i in range(21))
 X=sorted(X)
 def width(x):
  f=max(0,1-(L-abs(x))/.48)
  return w-.112*f**3-.025*(x/L)**2
 def line(x):return h-.037*x/L-.058*max(0,(x/L-.46)/.54)**2
 def bottom(x):
  d=abs(abs(x)-ax)
  return .202 if d>R+.00001 else r+sqrt(max(0,R**2-d*d))
 def section(x,s):
  a=width(x);l=bottom(x);H=line(x)
  return [(x,s*v,z) for v,z in [(a-.084,l),(a-.018,l+.046),(a-.007,l+.093),(a-.023,l+.111+(H-l-.21)*.35),(a-.004,H-.134),(a,H-.085),(a-.017,H-.049),(a-.066,H-.012),(a-.131,H),(0,H+.025)]]
 for s in [-1,1]:
  for x,u in zip(X,X[1:]):
   f,g=section(x,s),section(u,s)
   for j in range(9):quad((B if j<2 else C),f[j],g[j],g[j+1],f[j+1],(0,s,1 if j>5 else 0))
   quad(B,f[0],g[0],(u,s*(w-.265),g[0][2]),(x,s*(w-.265),f[0][2]),(0,0,-1))
   quad(B,(x,s*(w-.265),.2),(u,s*(w-.265),.2),(u,s*(w-.265),g[0][2]),(x,s*(w-.265),f[0][2]),(0,s,0))
  for b in [-1,1]:
   for k in [-1,1]:
    x=b*ax+k*R
    block(B,x+.025*k,s*(width(x)-.058),(.21+r)/2,.05,.081,r-.17)
  block(B,0,s*(w-.034),.24,ax*2-2*R,.098,.105)
  block(A,0,s*(w+.016),.255,ax*2-2*R-.18,.009,.018)
  block(C,ax*.57,s*(w+.037),h+.105,.124,.145,.035)
  block(B,ax*.57,s*(w+.073),h+.135,.17,.161,.078)
  block(C,ax*.57+.01,s*(w+.073),h+.167,.17,.153,.044)
  block(G,ax*.57-.087,s*(w+.078),h+.136,.008,.131,.057)
  for u in [-.21*ax,-1.01*ax]:
   block(S,u,s*(width(u)+.005),line(u)-.095,.188,.014,.033)
   block(A,u,s*(width(u)+.014),line(u)-.088,.155,.018,.017)
  for u in [-.055*ax,.747*ax,-.838*ax]:
   for k in [2,3,4,5]:
    t=section(u,s);b1,b2=t[k],t[k+1]
    def edge(p,dx):return p[0]+dx,p[1]+s*.002,p[2]
    quad(S,edge(b1,-.0045),edge(b1,.0045),edge(b2,.0045),edge(b2,-.0045),(0,s,0))
  x=s*L;end=section(x,1)
  for a,b in zip(end,end[1:]):
   quad(B if a[2]<.258 else C,(x,-a[1],a[2]),a,b,(x,-b[1],b[2]),(s,0,0))
  lamps(x,w,line(x)-.147,s,kind)
  if s>0:
   block(S,x+.006,0,.478,.041,1.09,.234)
   for j in range(6):block(B,x+.029,0,.383+j*.034,.009,1.035,.018)
   block(B,x+.007,0,line(x)-.147,.025,w*.965,.081)
   block(A,x+.023,0,line(x)-.147,.01,.128,.019)
   plate(x+.043,.506,1)
  else:
   plate(x-.019,.589,-1)
   block(S,x-.014,0,line(x)-.139,.02,w,.064)
   block('Diode' if kind==0 else A,x-.026,0,line(x)-.126,.012,.9*w,.014)
   block(A,x-.028,0,.728,.009,.118,.027)
   block(S,x-.013,0,.421,.029,1.338,.022)
   block(B,x-.012,0,.273,.032,1.37,.104)
   for j in range(-4,5):block(S,x-.032,.113*j,.258,.051,.029,.069)
   for side in [-1,1]:
    block(S,x-.011,side*.487,.61,.018,.011,.368)
    block(A,x-.02,side*.473,.666,.018,.086,.012)
    block(S,x-.033,side*.531,.28,.051,.202,.089)
    block(A,x-.061,side*.531,.28,.012,.174,.067)
    block(B,x-.07,side*.531,.28,.011,.152,.047)
   for side in [-1,1]:
    block('BrakeLens',x-.015,side*.589,.341,.02,.169,.031)
    block(S,x-.015,side*.568,.258,.047,.23,.064)
 block(B,0,0,.202,L*1.91,w*1.45,.074)
 # Loft the cabin from the shoulder to a cambered roof.
 rear,front,rr,ff,H=[(-2.,1.19,-1.61,.39,1.65),(-1.676,1.05,-1.34,.39,1.493)][kind]
 def pane(u,t,s,ext=0):
  x=(rear+(front-rear)*u)*(1-t)+(rr+(ff-rr)*u)*t
  z=(line(x)-.016)*(1-t)+t*(H-.037)
  return x,s*(width(x)-.063-.116*t*t-.034*t+ext),z
 def face(u,t,v):
  x,y,z=pane(u,t,1)
  return x+(u*2-1)*.047*(1-v*v),v*y,z+.028*(1-v*v)
 for u in [0,1]:
  for j in range(18):
   a=-1+j/9;b=a+1/9
   for t,e,m in [(0,.073,C),(.073,.139,B),(.139,.863,G),(.863,.929,B),(.929,1,C)]:
    quad(C if j in [0,17] else m,face(u,t,a),face(u,t,b),face(u,e,b),face(u,e,a),(2*u-1,0,1))
 for s in [-1,1]:
  for lo,hi,m in [(0,.057,C),(.057,.095,S),(.095,.232,G),(.232,.245,S),(.245,.548,G),(.548,.589,B),(.589,.956,G),(.956,.976,B),(.976,1,C)]:
   for t,e,base in [(0,.061,C),(.061,.086,A),(.086,.13,B),(.13,.42,m),(.42,.7,m),(.7,.905,m),(.905,.955,B),(.955,1,C)]:
    quad(base,pane(lo,t,s),pane(hi,t,s),pane(hi,e,s),pane(lo,e,s),(0,s,0))
  if kind==0:
   for x in [-1.27,.036]:block(S,x,.53*s,H+.02,.109,.066,.066)
   block(A,-.607,.53*s,H+.044,1.438,.039,.036)
 def roof(u,v):
  x,y,z=face(u,1,v)
  return x,y,z+.026*(1-v*v)+.017*sin(pi*u)
 for i in range(12):
  for j in range(16):
   u=i/12;b=u+1/12;v=j/8-1;d=v+.125
   quad(G if 1<=i<=10 and 2<=j<=13 and kind==0 else C,roof(u,v),roof(b,v),roof(b,d),roof(u,d),(0,0,1))
 block(B,rr-.049,0,H-.041,.206,1.23,.045)
 block(C,rr-.045,0,H-.015,.221,1.241,.025)
 block('Diode',rr-.16,0,H-.033,.018,.408,.022)
 for t in [.22,.31,.40,.49,.58,.67,.76]:
  for j in range(-7,7):
   def strand(v,d):
    x,y,z=face(0,t+d,v)
    return x-.003,y,z
   v=j/9;u=v+1/9
   quad(S,strand(v,0),strand(u,0),strand(u,.005),strand(v,.005),(-1,0,1))
 xx,yy,zz=face(0,.231,0)
 block(B,xx-.039,0,zz,.029,.642,.023)
 block(B,xx-.054,-.216,zz-.017,.043,.089,.042)
 for k in range(2):
  x,y,z=face(1,.162,-.26+.49*k)
  block(B,x+.012,y,z,.024,.51,.019)
def delivery():
 # Cab-over light commercial, insulated body and twin loading doors.
 block(S,0,0,.389,4.45,1.11,.245)
 block(P,-.787,0,1.603,3.027,1.85,1.793)
 for s in [-1,1]:
  for z in [.716,2.485]:block(A,-.79,s*.929,z,3.055,.037,.052)
  for x in [-2.293,.713]:block(A,x,s*.926,1.60,.054,.046,1.79)
  for j in range(4):block(A,-1.96+j*.756,s*.941,.756,.058,.037,.056)
  for j in range(8):block(A,-2.+j*.34,s*.93,1.604,.014,.011,1.645)
  block(C,-.79,s*.932,1.15,2.92,.013,.153)
  quad('FleetLettering',*[(x,s*.944,z) for x,z in [(-.79+s*.978,1.289),(-.79-s*.978,1.289),(-.79-s*.978,2.267),(-.79+s*.978,2.267)]],(0,s,0))
  if s==1:
   quad('FleetLettering',(-2.338,.839,1.826),(-2.338,.067,1.826),(-2.338,.067,2.212),(-2.338,.839,2.212),(-1,0,0))
  block(S,-.79,s*.938,1.044,2.92,.011,.031)
  block(S,-1.41,s*.743,.651,.88,.282,.084)
  block(B,-1.82,s*.735,.418,.033,.254,.47)
  block(B,-.372,s*.663,.456,.85,.27,.388)
  for x in [-.686,-.059]:block(A,x,s*.799,.455,.047,.017,.385)
  # Cab doors and shaped side windows
  block(C,1.469,s*.811,.858,1.405,.075,.303)
  block(C,1.102,s*.812,1.264,.686,.071,.532)
  block(C,1.046,s*.831,1.56,.563,.048,.366)
  block(C,.836,s*.814,1.54,.145,.076,.866)
  block(C,1.39,s*.82,1.941,1.171,.052,.095)
  block(S,1.03,s*.852,1.05,.137,.028,.05)
  def side(m,y,a,b,c,d):quad(m,*[(u,s*y,z) for u,z in (a,b,c,d)],(0,s,0))
  side(C,.843,(.825,.963),(2.256,.963),(1.955,1.97),(.831,1.97))
  side(B,.851,(.894,1.13),(2.182,1.09),(1.903,1.909),(.894,1.909))
  side(G,.855,(.94,1.18),(2.105,1.14),(1.854,1.866),(.94,1.866))
  block(B,1.225,s*.86,1.52,.024,.016,.73)
  block(S,1.987,s*.908,1.27,.073,.166,.042)
  
  
  block(S,1.439,s*.714,.706,.923,.296,.102)
  block(B,1.011,s*.703,.431,.054,.281,.457)
  block(C,.873,s*.703,.548,.185,.273,.38)
  block(A,.865,s*.716,.315,.193,.31,.051)
  block(C,2.074,s*.684,.603,.459,.28,.315)
  block(B,2.023,s*.674,.357,.258,.267,.102)
  # Stainless loading hardware at the back.
  block(A,-2.315,.89*s,1.61,.031,.048,1.779)
  for z in [.972,1.592,2.192]:
   block(S,-2.319,s*.798,z,.027,.193,.058)
   block(A,-2.335,s*.799,z,.017,.159,.038)
  block(A,-2.322,s*.334,1.606,.029,.032,1.647)
  for z in [.85,1.214,1.79,2.335]:block(S,-2.343,s*.334,z,.014,.062,.077)
  block(A,-2.347,s*.21,1.188,.016,.235,.044)
  block('BrakeLens',-2.323,s*.638,.526,.031,.361,.109)
  for i in range(3):block('Diode',-2.34,s*(.537+i*.111),.524,.015,.077,.051)
  block('BrakeLens',-2.323,s*.731,2.406,.027,.172,.034)
  block('BrakeLens',-2.323,s*.653,.884,.027,.372,.034)
 block(C,1.389,0,1.969,1.23,1.664,.081)
 for j in range(6):
  block(A,2.334,0,.681+j*.018,.014,.755,.006)
 for sign in [-1,1]:
  block(A,2.335,sign*.662,.416,.015,.132,.027)
  block(B,2.029,sign*.837,1.277,.052,.225,.044)
  block(B,2.054,sign*.974,1.402,.127,.104,.249)
  block(G,1.987,sign*.974,1.402,.007,.086,.216)
  block(S,-2.336,sign*.528,1.024,.013,.211,.075)
  for j in range(5):block(A,-2.345,sign*.528,1.006+j*.009,.009,.181,.004)
 block(C,1.489,0,.872,1.45,1.671,.376)
 block(C,.825,0,1.436,.11,1.648,.997)
 for a,b,m in [(0,.114,C),(.114,.162,B),(.162,.87,G),(.87,.937,B),(.937,1,C)]:
  def cab(t,y):return (2.277-.293*t+.032*(1-y*y),y*.828,.999+.982*t)
  for k in range(18):
   t=k/9-1;u=t+1/9
   quad(C if k in [0,17] else m,cab(a,t),cab(a,u),cab(b,u),cab(b,t),(1,0,.3))
 block(C,2.221,0,.811,.189,1.636,.442)
 block(B,2.237,0,.495,.178,1.661,.231)
 block(S,2.311,0,.857,.022,.87,.122)
 for z in [.864,.902]:block(A,2.325,0,z,.015,.771,.011)
 lamps(2.317,.851,.834,1,2)
 block(S,-2.21,0,.516,.217,1.819,.244)
 block(S,-2.309,0,1.61,.027,.035,1.738)
 for z in [.714,2.478]:block(A,-2.311,0,z,.034,1.859,.052)
 for s in [-1,1]:plate(s*2.336,.49,s)
 block(P,.801,0,2.28,.174,1.19,.336)
 for i in range(5):block(S,.891,0,2.197+i*.04,.018,.966,.021)
specs=[('Crossover',2.30,.921,1.411,.355,.799,1.019),('Hatch',1.946,.851,1.241,.303,.739,.921),('Delivery',2.349,.94,1.409,.304,.743,0)]
for k,(name,L,w,ax,r,tr,h) in enumerate(specs):
 reset()
 if k==2:delivery()
 else:body(k,L,w,ax,r,tr,h)
 export('Fleet'+name)
 for side in [-1,1]:
  for end in [-1,1]:wheel(ax*end,tr*side,r,side,r,k)
 export('FleetPark'+name)
 reset();wheel(0,0,0,1,r,k);export('FleetRim'+name)
(dst/'Hongdae.bin').write_bytes(raw)
(dst/'Engine.json').write_text(json.dumps(dict(groups=groups,triangles=stats,sha256=hashlib.sha256(raw).hexdigest(),specs=specs),indent=1)+'\n')
