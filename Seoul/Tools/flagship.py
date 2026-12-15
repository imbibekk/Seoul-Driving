"""151 Yanghwa-ro. Estimated plan within way 691173601. The showcase uses
a hand-built leather sample and original graphics. All distances in metres."""
from leather151 import carry
from studio_print import prints151

def boutique151():
 global group
 atlas=prints151(root)
 mat('Porcelain151','f7f4f0',.325,.035,.084)
 mat('Milk151','cfcec9',.436,.031,.029)
 mat('Letter151','9e988e',.218,.48,.15)
 mat('Ash151','ddd6c3',.345,.045)
 mat('Berry151','ecb8d5',.234,.18,.08)
 mat('RoseRug','d687ae',.79,.011)
 mat('Rim151','fffdf9',.32,.021,1.14)
 mat('Bright151','fff2d9',.144,.932,.04)
 mat('Stitch151','cf9973',.65,.046)
 mat('Print151','ffffff',.525,.02,.444,'Petal151.jpg')
 mat('Panel151','ffffff',.32,.046,1.193,'Petal151.jpg')
 mat('Zine151','ffffff',.521,.034,.14,'Zine151.png')
 for i,c in enumerate(['693453','1a151d','ebd9b6','e9db7a','94bad1','5d5048','ca999d','b8b4ae']):
  mat('Hide151_%d'%i,c,.234 if i!=1 else .301,.74 if i==7 else .17,.013)
 z=elev(-19.83,-40.74)+.13
 F=-1.68
 group='Yanghwa151'
 # Thin printed wrap across the upper glazing, matching the opening period.
 box('Steel',-19.83,-40.408,z+7.509,16.098,.198,12.839)
 wall('Print151',(-11.824,-40.296),(-27.836,-40.296),z+7.552,z+20.306)
 for x in (-27.862,-11.798):
  box('Satin',x,-40.289,z+7.516,.051,.097,12.83)
  for j in range(22):rod('Silver',(x,-40.39,z+7.71+j*.589),(x,-40.216,z+7.71+j*.589),.019,6)
 for i in range(16):
  box('RedGlass',-27.47+i*1.018,-40.22,z+20.407,1.011,.043,1.543)
 for x in [-26.71,-12.95]:
  box('Lip',x,-40.25,z+20.91,1.812,.692,1.255)
 group='Flagship151'
 # Street opening, two shallow risers and a parallel slope. Keep the centre of the door open.
 white='Porcelain151';milk='Milk151';steel='ElandChrome'
 for x in [-26.978,-12.744]:
  box(white,x,-41.107,F-.718,1.916,1.84,4.719)
  box('AlumMat',x,-40.176,F-.429,1.919,.035,.042)
 box(white,-19.86,-41.103,F+2.934,16.152,1.85,1.17)
 box(milk,-19.86,-41.318,F+4.105,16.116,1.402,.32)
 box('Satin',-19.86,-40.195,F+4.084,16.147,.108,.024)
 for x in [-19.705]:
  rod(white,(x,-40.876,F-.06),(x,-40.876,F+2.955),.347,32)
  box(white,x,-41.516,F-.054,.66,1.004,3.051)
 def lettering(x0,y,h,w,mt):
  # Custom raised letters. Extrude each stroke in depth so light falls across it.
  unit=w/7.14
  def stroke(points,s=.079):
   for (a,b),(c,d) in zip(points,points[1:]):
    dx=c-a;dy=d-b;r=.5*s/hypot(dx,dy)
    outline=[(a-dy*r,b+dx*r),(a+dy*r,b-dx*r),(c+dy*r,d-dx*r),(c-dy*r,d+dx*r)]
    def pt(i,t):return (x0+unit*outline[i][0],y+t*unit,h+unit*outline[i][1])
    quad(mt,*(pt(i,.104) for i in range(3,-1,-1)))
    for j in range(4):quad(mt,pt(j-1,0),pt(j,0),pt(j,.104),pt(j-1,.104))
  stroke([(.637,.887),(.49,.986),(.225,.986),(.088,.884),(.076,.717),(.154,.635),(.551,.448),(.65,.329),(.65,.18),(.515,.036),(.202,.036),(.037,.158)])
  stroke([(.797,.952),(1.503,.952)]);stroke([(1.15,.966),(1.15,.017)])
  stroke([(1.512,.017),(1.902,.973),(2.29,.017)]);stroke([(1.63,.332),(2.165,.332)])
  stroke([(2.52,.023),(2.52,.966),(3.191,.027),(3.191,.979)])
  stroke([(3.511,.008),(3.511,.969),(3.802,.969)]+[(3.802+.457*sin(pi*j/17),.506+.463*cos(pi*j/17)) for j in range(1,18)]+[(3.486,.043)])
  stroke([(5.258+.475*cos(pi*j/15),.502+.478*sin(pi*j/15)) for j in range(31)])
  stroke([(6.034,.98),(6.034,.019)]);stroke([(6.366,.98),(6.366,.042),(7.044,.042)])
 lettering(-24.338,-40.165,F+3.262,2.951,'Letter151')
 lettering(-21.012,-51.386,F+1.381,2.185,'Rim151')
 for x in [-26.957,-12.789]:lettering(x-.317,-40.174,F+1.214,.635,'Satin')
 for i in range(2):
  a=-40.16-.341*i
  box(white,-23.713,a-.169,F-.653,4.58,.344,.653-.187*(1-i))
  box('AlumMat',-23.713,a-.011,F-.195*(1-i)-.026,4.576,.027,.013)
 quad(white,(-21.413,-40.861,F),(-20.045,-40.861,F),(-20.045,-39.619,elev(-20.045,-39.619)+.157),(-21.413,-39.619,elev(-21.413,-39.619)+.157))
 box(white,-19.884,-41.365,F-.628,12.326,1.04,.628)
 box(white,-16.942,-40.51,F-.6,6.202,.749,.6)
 for l,r in [(-25.98,-24.164),(-21.807,-20.043),(-19.365,-13.722)]:
  for i in range(3 if r-l>3 else 1):
   a=l+(r-l)*i/3 if r-l>3 else l
   b=a+(r-l)/3 if r-l>3 else r
   wall('ShopGlass',(b-.013,-41.88),(a+.013,-41.88),F+.027,F+2.91)
   for x in [a,b]:box(white,x,-41.867,F,.035,.082,2.918)
  for t in [.016,2.863]:box(white,(l+r)/2,-41.882,F+t,r-l,.113,.057)
  for i in range(int((r-l)/.137)):box('White',l+.079+.137*i,-41.874,F+1.096,.044,.006,.014)
 for x in [-24.471,-21.493]:
  box(milk,x,-41.943,F,.57,.209,.85)
  box('Satin',x,-41.817,F+.74,.38,.036,.015)
  rod('Silver',(x,-41.717,F+.22),(x,-41.717,F+1.944),.017,10)
 box('Silver',-22.986,-41.808,F+.004,2.371,.244,.013)
 for k in range(6):box('AlumMat',-22.986,-41.71-.035*k,F+.018,2.373,.008,.006)
 for x in [-25.65,-20.38,-18.3,-14.08]:
  rod('Frame',(x,-40.68,F+2.915),(x,-40.68,F+2.958),.046)
  rod('LED',(x,-40.68,F+2.911),(x,-40.68,F+2.918),.034)
 group='FlagFloor'
 # Individual floor slabs stop at the court. A continuous seal hides gaps against the shell.
 CX,CY,DX,DY=-19.14,-49.039,-14.125,-44.036
 for a,b,c,d in [(-27.76,-51.535,CX,-41.885),(CX,DY,DX,-41.885),(CX,-51.535,DX,CY),(DX,-51.535,-12.055,-41.885)]:
  box('Ash151',(a+c)*.5,(b+d)*.5,F-.258,c-a,d-b,.258)
 for x in [-27.594,-12.185]:box(milk,x,-46.77,F-.624,.352,9.731,3.86)
 box(milk,-19.87,-51.61,F-.58,15.751,.351,3.859)
 box(milk,-19.867,-46.814,F+3.165,15.933,9.884,.465)
 box(milk,-19.867,-42.073,F+2.893,15.816,.44,.36)
 for x in [-26.71,-13.03]:box(milk,x,-41.995,F-.615,1.555,.44,3.596)
 for x in [-27.386,-12.393]:box('Silver',x,-46.762,F+.023,.024,9.525,.071)
 for x,y,w,d in [(-23.02,-47.915,6.62,5.15),(-16.63,-46.54,5.6,5.57),(-22.92,-43.635,6.31,1.803)]:
  box('AlumMat',x,y,F+3.131,w+.091,d+.091,.047)
  box('Rim151',x,y,F+3.113,w,d,.062)
 for x in [-26.68,-23.6,-20.78,-16.82,-13.12]:
  for y in [-42.96,-46.93,-49.895]:light(x,y,F+2.718,55 if y<-44 else 43,'fff9f3',.916,5.62)
 group='FlagCourt'
 low=F-3.65
 for x in [CX,DX]:
  box(milk,x,-46.541,low,.08,5.104,F-low)
 for y in [CY,DY]:
  box(milk,-16.626,y,low,5.12,.076,F-low)
 box('Ivory',-16.626,-46.541,low-.281,5.248,5.268,.282)
 for j,(a,b,c,d) in enumerate([(CX,CY,CX,DY),(DX,DY,DX,CY),(CX,DY,DX,DY),(DX,CY,CX,CY)]):
  w=hypot(c-a,d-b)
  for i in range(4):
   A=(a+(c-a)*i/4,b+(d-b)*i/4)
   B=(a+(c-a)*(i+1)/4,b+(d-b)*(i+1)/4)
   wall('ShopGlass',A,B,F+.038,F+1.159)
   rod('ElandChrome',(*A,F+1.156),(*B,F+1.156),.0125,8)
   rod('Silver',(*A,F+.046),(*B,F+.046),.044,8)
   rod('Silver',(*A,F+.01),(*A,F+1.157),.008,8)
   if not i:rod('ElandChrome',(*A,F+.01),(*A,F+1.157),.021,8)
 for x in [CX+.19,DX-.19]:
  for y in [CY+.21,DY-.21]:light(x,y,F-1.89,76,'ffdfea',.791,4.55)
 for x in (-16.92,-16.41):
  for y in (-46.74,-46.23):
   box('Fins',x,y,low,.057,.057,5.98)
 for y in (-46.74,-46.23):
  for j in range(7):
   h=low+.84*j
   for a,b in [(-16.92,-16.41),(-16.41,-16.92)]:rod('Fins',(a,y,h),(b,y,h+.843),.018,6)
   box('Fins',-16.66,y,h,.556,.048,.034)
 def screen(x,y,h,w,t,key=None,angle=0):
  box('Frame',x,y,h,w+.052,.083,t+.052,angle)
  ax=.5*w*math.cos(angle);ay=.5*w*math.sin(angle)
  a=x-.05*sin(angle);b=y+.05*cos(angle)
  wall('Panel151' if key is None else 'Zine151',(a+ax,b+ay),(a-ax,b-ay),h+.026,h+t+.026,(0,0,1,1) if key is None else atlas[key])
 for j,(a,b,h,w,t,key,angle) in enumerate([(-16.653,-46.113,F+1.137,1.021,1.171,None,.37),(-17.677,-46.286,F-.259,.699,1.182,3,1.21),(-15.407,-46.306,F+.341,.716,.951,0,-.41),(-16.89,-46.069,F-1.406,1.014,1.14,None,.41),(-15.472,-46.34,F-2.502,.752,1.136,1,.047),(-17.83,-46.436,F-2.042,.759,.917,2,1.18)]):
  rod('Frame',(-16.68,-46.55,h+t*.5),(a,b,h+t*.5),.027)
  screen(a,b,h,w,t,key,angle)
 screen(-17.607,-51.334,F+.025,1.675,2.539,0)
 screen(-15.257,-51.334,F+.025,1.675,2.539,1)
 group='FlagSalon'
 def bag(x,y,h,i,style,angle=0,s=1,detail=False):
  carry((x,y,F+h),angle,s,'Hide151_'+str(i),'Bright151',style,quad,rod,tri,detail)
 # A wave edged floor inlay and a two-height pink merchandise table.
 g=[]
 for i in range(81):
  t=2*pi*i/80
  g.append((-23.662+3.486*cos(t),-48.458+2.341*sin(t)+.299*cos(3*t)))
 surface('Berry151',sh.Polygon(g),flat=F+.0045)
 x=-23.845;y=-47.955
 for a,b in [(-1.41,.242),(1.419,-.242),(1.034,.212),(-1.372,-.239)]:
  box('Silver',x+a,y+b,F+.027,.094,.078,.81)
 box('AlumMat',x,y-.049,F+.025,2.45,.183,.819)
 for offset,h,depth,height in [(0,.822,.706,.064),(0,.009,.706,.041),(.557,.007,.414,.446)]:
  for k in range(38):
   def sample(j,i,b):
    a=-1.575+j*3.15/38
    return (x+a,y+offset+.47*(-.02+.221*cos(2.02*a))+i*depth*.5,F+h+b*height)
   for side in [-1,1]:
    u,v=(k,k+1) if side<0 else (k+1,k)
    quad('Berry151',sample(u,side,0),sample(v,side,0),sample(v,side,1),sample(u,side,1))
   for b in [0,1]:
    u,v=(k,k+1) if b else (k+1,k)
    quad('Berry151',sample(u,-1,b),sample(v,-1,b),sample(v,1,b),sample(u,1,b))
  for j,i in [(0,1),(38,-1)]:quad('Berry151',sample(j,i,0),sample(j,-i,0),sample(j,-i,1),sample(j,i,1))
 for i,(c,style) in enumerate([(7,0),(0,0),(2,1),(3,2)]):
  a=x-1.09+.717*i
  bag(a,y+.013,.89,c,style,-.214+i*.158,1.117,True)
  box('White',a+.235,y+.225,F+.89,.094,.067,.009)
  # Low Mary Jane samples. Profile sections share their footbed.
  for j in [-1,1]:
   ox=a+j*.061;oy=y+.55+.091*cos(2.02*(a-x))
   shade='Frame' if i<2 else 'Ivory'
   for k in range(20):
    def pt(index,height,r=1):
     t=index*pi/10
     return (ox+.047*r*cos(t)*(1+.122*sin(t)),oy+.132*r*sin(t),F+.454+height)
    u,v=k,k+1
    h=lambda t:.071-.024*sin(t*pi/10)
    quad('Rubber',pt(u,0),pt(v,0),pt(v,.016),pt(u,.016))
    quad(shade,pt(u,.016),pt(v,.016),pt(v,h(v),.93),pt(u,h(u),.93))
    quad(shade,pt(u,h(u),.93),pt(v,h(v),.93),pt(v,h(v)-.003,.653),pt(u,h(u)-.003,.653))
    tri('Stone',(ox,oy,F+.49),pt(u,h(u)-.003,.653),pt(v,h(v)-.003,.653),[(0,0),(0,1),(1,0)])
   box(shade,ox,oy,F+.516,.094,.02,.011)
 for j in range(3):
  h=.525+j*.574
  for x,y,w,d in [(-24.585,-51.086,3.574,.479),(-27.098,-48.361,.44,4.049)]:
   box(steel,x,y,F+h,w,d,.031)
   box('Rim151',x,y,F+h-.011,w-.083,d-.091,.013)
  for i in range(3):
   bag(-25.865+1.197*i,-51.069,h+.031,(3*i+j*2+4)%8,(i+j)%3,.135*i,1.03)
   bag(-27.047,-49.738+1.28*i,h+.031,(i+j*3+2)%8,(j+2*i)%3,1.516)
 for i in range(3):
  box('AlumMat',-22.167+i*.479,-51.075,F,.041,.535,2.354)
 for i in range(5):
  box('Silver',-21.689,-51.088,F+.242+.518*i,.97,.476,.024)
  bag(-21.884+i%2*.437,-51.094,.267+.518*i,(2*i+1)%8,i%3,.21,.74)
 # Column poster and rotating magazine rack, inside the front window.
 for i in range(4):
  h=.655+.47*i
  box('Silver',-12.641,-46.861,F+h,.401,4.147,.028)
  box('Rim151',-12.638,-46.861,F+h-.014,.39,4.039,.015)
  for k in range(5):bag(-12.741,-48.493+.793*k,h+.029,(i+k*3)%8,(k+2*i)%3,-1.533)
 group='FlagEditions'
 x=-19.901;y=-46.292
 box('Satin',x,y,F,.957,.308,2.563,.433)
 for j in range(2):
  a=x-.166*sin(.433);b=y+.166*cos(.433)
  wall('Panel151' if j else 'Zine151',(a+.397,b+.184),(a-.397,b-.184),F+.135+1.183*j,F+1.229+1.183*j,(0,0,1,1) if j else atlas[0])
 rod('Silver',(-19.645,-44.619,F),(-19.645,-44.619,F+1.796),.022,10)
 box('Ivory',-19.645,-44.619,F,.492,.47,.038)
 for j in range(4):
  t=.21+pi*j/2
  a=-19.645-.204*sin(t);b=-44.619+.204*cos(t);dx=.129*cos(t);dy=.129*sin(t)
  for i in range(5):
   h=F+.611+.271*i
   box(milk,a,b,h,.264,.047,.253,t)
   u=a-.026*sin(t);v=b+.026*cos(t)
   wall('Zine151',(u+dx,v+dy),(u-dx,v-dy),h,h+.249,atlas[(i+j)%4])
   rod('Silver',(u+dx,v+dy,h+.075),(u-dx,v-dy,h+.075),.006)
   box('White',a,b,h,.28,.078,.014,t)
 # Small soft pink inlay at the foot of the poster.
 star=[]
 for i in range(100):
  a=pi*i/50;r=.714+.168*cos(5*a)
  star.append((-20.77+r*cos(a),-45.372+r*sin(a)))
 surface('RoseRug',sh.Polygon(star),flat=F+.007)

boutique151()
