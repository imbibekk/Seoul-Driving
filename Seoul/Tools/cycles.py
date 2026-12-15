"""Metric step-through bike, turning fork, crank, pedals, spun wheels and dock furniture."""
from pathlib import Path
import numpy as np
exec((Path(__file__).with_name('fleet.py')).read_text().split('def spoke(')[0].replace("('FleetLettering',","('CycleMint','CycleLabel','MangoBike','FleetLettering',"))
from PIL import Image, ImageDraw, ImageFont
dst=root/'Reference/Bikes'
B,A,S,W,G='FleetTyre','FleetAlloy','FleetSteel','FleetPanel','CycleMint'
def normal(v):return v/np.linalg.norm(v)
def rod(m,a,b,r,t=None,n=8):
 a=np.array(a);b=np.array(b);u=normal(b-a);v=normal(np.cross(u,[0.,0.,1.] if abs(u[2])<.95 else [0.,1.,0.]));w=np.cross(u,v)
 t=r if t is None else t
 def edge(i):return v*cos(2*pi*i/n)+w*sin(2*pi*i/n)
 for i in range(n):
  p=edge(i);q=edge(i+1);aa=a+p*r;ab=a+q*r;ba=b+p*t;bb=b+q*t
  quad(m,aa,ab,bb,ba,p+q)
  quad(m,a,aa,ab,a,-u);quad(m,b,bb,ba,b,u)
def pipe(m,v,r,n=7):
 for a,b in zip(v,v[1:]):rod(m,a,b,r,n=n)
def oval(m,c,r,n=18):
 def p(i,j):
  u,v=i*2*pi/n,j*pi/8-pi/2
  return np.array([cos(u)*cos(v),sin(u)*cos(v),sin(v)])*r+c
 for i in range(n):
  for j in range(8):
   a=p(i,j);b=p(i+1,j+1);quad(m,a,p(i+1,j),b,p(i,j+1),(a+b)/2-c)
def hoop(m,x,z,r,w,h,y=0,span=(0,2*pi),n=48):
 def p(i,d,s):
  a=span[0]+(span[1]-span[0])*i/n
  return np.array([x+(r+d)*cos(a),y+s,z+(r+d)*sin(a)])
 for i in range(n):
  for side in (-1,1):
   a=side*w*.5;b=side*h*.5
   quad(m,p(i,-h*.5,a),p(i+1,-h*.5,a),p(i+1,h*.5,a),p(i,h*.5,a),(0,side,0))
   quad(m,p(i,b,a),p(i+1,b,a),p(i+1,b,-a),p(i,b,-a),(p(i,0,0)-[x,y,z])*side)
def tyre(compact):
 n=24 if compact else 48
 hoop(B,0,0,.306,.041,.04,n=n)
 for side in (-1,1):
  hoop(G,0,0,.302,.003,.016,side*.021,n=n)
  hoop(W,0,0,.311,.002,.003,side*.022,n=n)
 hoop(A,0,0,.278,.03,.018,n=n)
 rod(S,(0,-.058,0),(0,.058,0),.029,n=12)
 for k in range(n//2):
  a=2*pi*k/(n//2)
  rod(A,(0,.023*(-1)**k,0),(.27*cos(a),0,.27*sin(a)),.0019,n=4)
 for side in (-1,1):block('MangoBike',.214*side,0,0,.033,.016,.064)
def arch(x,span):
 hoop(W,x,.326,.352,.067,.011,span=span,n=21)
 for s in [-1,1]:
  hoop(S,x,.326,.351,.004,.017,s*.033,span,21)
  a=span[1]-.19
  rod(A,(x,s*.049,.326),(x+.35*cos(a),s*.031,.326+.35*sin(a)),.004)
def chassis():
 bb=(-.124,0,.304);post=(-.214,0,.799)
 rod(W,bb,post,.03,.025);rod(A,post,(-.233,0,.877),.019)
 rod(B,(-.219,0,.801),(-.222,0,.823),.029)
 oval(B,(-.244,0,.883),(.113,.091,.033))
 oval(B,(-.163,0,.887),(.1,.047,.022))
 for s in (-1,1):
  rod(W,(-.535,.051*s,.326),(-.123,.034*s,.304),.014)
  rod(G,(-.535,.05*s,.326),(-.216,.024*s,.768),.011)
  rod(A,(-.535,.055*s,.326),(-.548,.063*s,.738),.008)
  pipe(S,[(-.711,.077*s,.726),(-.352,.077*s,.726),(-.228,.056*s,.756)],.009)
  rod(S,(-.709,.078*s,.721),(-.535,.053*s,.326),.006)
 for i in range(7):rod(A,(-.709+i*.057,-.078,.725),(-.709+i*.057,.078,.725),.005)
 block('BrakeLens',-.726,0,.696,.028,.107,.044)
 block('Diode',-.744,0,.702,.008,.079,.011)
 arch(-.535,(.29,3.34))
 rod(W,(.45,0,.595),(.396,0,.901),.036)
 rod(G,(.41,0,.841),(.402,0,.886),.037)
 pipe(W,[(-.148,0,.437),(.049,0,.451),(.15,0,.493),(.415,0,.737)],.036,12)
 pipe(G,[(-.127,0,.314),(.19,0,.355),(.433,0,.614)],.029,12)
 rod(G,(-.07,0,.43),(.035,0,.437),.038)
 # Chain case, rear lock and reflector.
 hoop(S,-.124,.304,.093,.042,.012,.058,n=32)
 rod(W,(-.124,.065,.304),(-.124,.078,.304),.102,n=28)
 block(W,-.331,.062,.352,.431,.04,.059)
 block(S,-.337,.066,.262,.398,.016,.013)
 block(B,-.414,0,.646,.088,.123,.07)
 block(G,-.413,.067,.648,.072,.019,.057)
 rod(A,(-.124,-.101,.304),(-.124,.101,.304),.023)
def fork():
 for s in (-1,1):
  pipe(G,[(.535,.055*s,.326),(.465,.054*s,.458),(.439,.046*s,.652),(.427,0,.708)],.016,9)
  rod(S,(.54,.068*s,.326),(.714,.13*s,.765),.006)
  pipe(A,[(.387,0,.984),(.436,.143*s,1.033),(.383,.204*s,1.065),(.314,.296*s,1.066)],.013,10)
  rod(B,(.383,.206*s,1.065),(.314,.302*s,1.065),.021,n=12)
  rod(S,(.396,.195*s,1.041),(.378,.294*s,1.038),.006)
  pipe(B,[(.392,.193*s,1.05),(.485,.211*s,.983),(.442,.139*s,.888),(.411,.035*s,.845)],.003)
 arch(.535,(-.38,2.79))
 rod(A,(.398,0,.89),(.387,0,.99),.018)
 rod(B,(.404,0,.964),(.408,0,.992),.027)
 # A tapered open mesh basket, rolled rims and vertical wires.
 for j in range(4):
  k=j/3;x=.11+.034*k;y=.145+.038*k;z=.765+k*.173
  pts=[(.666+a*x,b*y,z) for a,b in [(-1,-1),(-1,1),(1,1),(1,-1),(-1,-1)]]
  pipe(S,pts,.008 if j in (0,3) else .003,6)
 for s in [-1,1]:
  for i in range(-5,6):
   rod(S,(.666+.022*i,s*.145,.765),(.666+.0288*i,s*.183,.938),.0026,n=4)
   rod(S,(.666+s*.11,.029*i,.765),(.666+s*.144,.0366*i,.938),.0026,n=4)
 for k in range(8):rod(S,(.564+k*.029,-.145,.765),(.564+k*.029,.145,.765),.004,n=4)
 block(G,.801,0,.855,.031,.238,.087)
 block(W,.818,0,.855,.006,.175,.014)
 rod(B,(.746,0,.714),(.824,0,.711),.04,n=12);rod('LED',(.824,0,.711),(.831,0,.711),.03,n=12)
 oval(A,(.392,-.167,1.072),(.03,.03,.023),12)
 block(B,.385,0,1.008,.076,.099,.028)
 block('FleetGlass',.384,0,1.026,.059,.085,.009)
def crank():
 for s in (-1,1):
  rod(A,(0,s*.093,0),(0,s*.093,s*.167),.018,.012)
  rod(S,(0,s*.086,s*.167),(0,s*.171,s*.167),.01)
def pedal():
 block(B,0,0,0,.091,.087,.017);block('MangoBike',-.046,0,0,.003,.064,.009)
def dock():
 for y in (-.076,.076):
  block(S,0,y,.295,.096,.038,.59)
  block(A,0,y,.021,.222,.094,.042)
  block(G,0,y,.582,.099,.043,.076)
 block(S,-.056,0,.551,.049,.21,.115)
 block(G,-.046,0,.621,.059,.212,.026)
 block('PassGreen',.002,-.079,.582,.006,.027,.035)
def sign():
 rod(S,(0,0,0),(0,0,2.07),.048,n=12)
 rod(A,(0,0,0),(0,0,.071),.123,n=12)
 block(G,0,0,1.788,.098,.625,.926)
 block(A,0,0,.864,.092,.184,.644)
 for s in (-1,1):
  a=.051*s;y=.30*s
  quad('CycleLabel',(a,-y,1.34),(a,y,1.34),(a,y,2.24),(a,-y,2.24),(s,0,0))
def helmet():
 oval(G,(0,0,.016),(.151,.135,.098))
 oval(B,(0,0,-.017),(.153,.136,.057))
 for y in (-.072,-.038,0,.038,.072):
  oval(S,(.012,y,.104-y*y*3.1),(.061,.009,.01),10)
 block('BrakeLens',-.152,0,-.004,.014,.071,.018)
def complete():
 chassis();fork()
 def add(fn,x,y,z):
  orig={k:len(v) for k,v in parts.items()};fn()
  for key,values in parts.items():
   offset=orig.get(key,0)
   if offset<len(values):
    q=np.frombuffer(values,'<f4',offset=offset).reshape(-1,5);q[:,:3]+=[x,y,z];del q
 add(crank,-.124,0,.304)
 for s in (-1,1):
  add(lambda:tyre(True),.535*s,0,.326)
  add(pedal,-.124,.136*s,.304+s*.167)
def label():
 im=Image.new('RGB',(512,768),'#038b6a');d=ImageDraw.Draw(im)
 def text(x,z,t,size,col):
  d.text((x,z),t,fill=col,anchor='mm',font=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',size,index=7))
 text(256,89,'서울자전거',72,'white')
 text(256,161,'SEOUL   BIKE',37,'#d5fbdd')
 for x in [142,367]:d.ellipse([x-78,348-78,x+78,348+78],outline='white',width=14)
 d.line([(142,348),(220,244),(251,348),(142,348),(251,348),(327,243),(367,348),(320,224),(352,224)],fill='white',width=13)
 d.line([(188,239),(246,239)],fill='white',width=13)
 d.rounded_rectangle((22,486,490,747),15,fill='#f3f7ed')
 text(256,563,'대여  ·  반납',58,'#014b46');text(256,626,'RENT  /  RETURN',33,'#24413d')
 d.line((70,689,442,689),fill='#078666',width=8)
 im.save(root/'Content/Seoul/Data/CycleLabel.png')
label()
for name,fn in [('Body',chassis),('Fork',fork),('Wheel',lambda:tyre(False)),('Crank',crank),('Pedal',pedal),('Stand',dock),('Park',complete),('Sign',sign),('Helmet',helmet)]:
 reset();fn();export('Cycle'+name)
(dst/'Hongdae.bin').write_bytes(raw)
(dst/'Engine.json').write_text(json.dumps(dict(groups=groups,triangles=stats,sha256=hashlib.sha256(raw).hexdigest()),indent=1)+'\n')
