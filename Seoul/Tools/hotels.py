"""Three façades visible across Hongik-ro. Frontage and height from the map.
The upper ledges, patterned panels and retail layers follow reference photographs.
Distances along a wall increase toward the viewer's left. Out is toward the street.
"""
from hotel_print import hotel_graphics
hotels=hotel_graphics(root/'Content/Seoul/Data')
mat('HotelType','ffffff',.33,.17,2.1,'YanghwaHotel.png')
mat('HotelBoard','ffffff',.38,.12,.81,'YanghwaHotel.png')
mat('Drapery','ffeacc',.42,.05,1.57,'SuiteLights.jpg')
mat('SuiteShade','dad2d1',.35,.21,.23,'SuiteLights.jpg')
mat('Opal','dcdad6',.38,.17)
mat('Frost','b8bcbe',.29,.21,.134)
mat('SunScreen','a0825d',.38,.61,.115)
mat('HotelGold','ffb965',.34,.35,5.8)
mat('BlueGrey','496075',.134,.597)
mat('SilverSky','70919d',.151,.641)
mat('ShadowPane','1b2a39',.084,.66)
mat('CloudPane','344b5a',.12,.56)
mat('InkPanel','181824',.22,.46)
mat('Welcome','fff1ce',.2,.16,2.15)
mat('RoofViolet','bc6fe9',.31,.34,1.36)
mat('AmberWash','e8b786',.37,.23,.31)
mat('ColdOffice','d2daea',.32,.27,.37)
def hotel_art():
 global group
 rand=random.Random(144)
 def suite(n):
  x=.25*(n%4);y=.25*((n//4)%4)
  return (x+.006,y+.005,x+.244,y+.245)
 class Bay:
  def __init__(self,a,b,z):
   self.a=a;self.L=math.dist(a,b);self.ang=math.atan2(b[1]-a[1],b[0]-a[0])
   self.u=cos(self.ang);self.v=sin(self.ang);self.z=z
  def pt(self,x,d=0):
   return self.a[0]+x*self.u+d*self.v,self.a[1]+x*self.v-d*self.u
  def xyz(self,x,d,h):return (*self.pt(x,d),self.z+h)
  def pane(self,m,a,b,d,h,H,img=(0,0,1,1)):
   wall(m,self.pt(a,d),self.pt(b,d),self.z+h,self.z+H,img)
  def beam(self,m,t,d,h,w,D,H):box(m,*self.pt(t,d),self.z+h,w,D,H,self.ang)
  def tube(self,m,a,b,r):rod(m,self.xyz(*a),self.xyz(*b),r,6)
  def sign(self,k,t,d,h,w,H,lit=True):
   self.beam('InkPanel',t,d-.064,h,w,.118,H)
   self.pane('HotelType' if lit else 'HotelBoard',t-w*.5,t+w*.5,d,h,h+H,hotels[k])
  def shop(self,count,H,d,styles,ground=True):
   # Glazing, recessed display windows, door jambs, hardware and lit soffit.
   w=self.L/count
   for i in range(count):
    a=i*w;b=a+w;x=(a+b)/2
    g=elev(*self.pt(x,d))+.147-self.z if ground else H-4.3
    self.pane('Shop',a,b,d-.96,g-.34,H-.11,uv(styles[i%len(styles)]))
    self.beam('Steel',a+.025,d-.455,g-.54,.085,1.07,H-g+.48)
    self.beam('Shadow',x,d-.48,g-.165,w,1.03,.215)
    self.beam('Satin',x,d-.263,H-.17,w,1.51,.21)
    self.beam('Welcome',x,d-.29,H-.223,w*.82,.034,.061)
    for dx in (-.33,.33):
     self.beam('Steel',x+w*dx,d-.14,H-.252,.26,.23,.194)
     self.beam('Welcome',x+w*dx,d-.14,H-.28,.175,.152,.069)
    for j in range(3):
     t=a+w*j/3
     self.pane('ShopGlass',t,t+w/3,d,g,H-.14)
     self.beam('Aluminium',t,d+.02,g-.18,.048,.149,H-g+.12)
    for h in [g+.065,g+2.66,H-.21]:
     self.beam('Silver',x,d+.014,h,w,.128,.071)
    if i%2==0:
     for dx in [-.095,.095]:
      self.tube('Silver',(x+w/6+dx,d+.174,g+.72),(x+w/6+dx,d+.174,g+1.87),.024)
    if ground and i%3==1:light(*self.xyz(x,d+.66,H-.57),74,'ffcd9e',.68,7.5)
 def shell(ax,ay,bx,by,base):
  return [Bay(a,b,base) for a,b in [((ax,ay),(bx,ay)),((bx,ay),(bx,by)),((bx,by),(ax,by)),((ax,by),(ax,ay))]]
 def cap(ax,ay,bx,by,h,m='Satin',thick=.19):
  box(m,(ax+bx)*.5,(ay+by)*.5,h-thick,bx-ax,by-ay,thick)
 def base(way):
  x,y=hotel_plans[way].centroid.coords[0]
  return elev(x,y)+.14
 # Mercure. The two Mapo polygons give the podium and upper body separately.
 group='MercurePodium'
 z=base(842095637)
 lower=hotel_plans[842095635]
 upper=hotel_plans[842095637]
 surface('Satin',lower,flat=z+17.4)
 surface('Silver',upper,flat=z+74.)
 for outline,h,H in [(lower,-2.,17.4),(upper,17.4,74.)]:
  for a,b in zip(outline.exterior.coords,list(outline.exterior.coords)[1:]):
   if max(a[1],b[1])<9.5:continue
   if max(a[0],b[0])<-103.13 and max(a[1],b[1])<32.1 and h>0:continue
   wall('Stone' if h>0 else 'Shadow',a,b,z+h,z+H)
 front=Bay((-103.27,9.29),(-68.18,9.33),z)
 L=front.L
 front.shop(7,4.82,.015,[3,1,0,1,5,2,3])
 for row in range(3):
  h=4.83+4.18*row
  for j in range(21):
   a=L*j/21;b=a+L/21;x=(a+b)*.5
   front.pane('Shop' if row==0 or j%6<2 else 'Drapery',a,b,-1.4,h+.06,h+4.,uv((j//3+row*2)%9) if row==0 or j%6<2 else suite(j+row))
   front.pane('ShopGlass',a,b,.013,h,h+4.06)
   front.beam('Steel',a,.06,h,.079,.18,4.19)
   front.beam('Frame',x,.06,h+3.17,b-a,.12,.07)
   if (j+row)%3:front.beam('Welcome',x,-.43,h+3.92,1.14,.061,.055)
  front.beam('Frame',L/2,-.37,h+3.98,L,2.95,.29)
  front.beam('Satin',L/2,.79,h-.24,L,.66,.351)
 for j in range(8):front.beam('Frame',min(L-.11,.089+L*j/7),.114,-.73,.237,.51,17.88)
 front.beam('Shadow',L*.5,.64,4.37,L+.28,2.3,.68)
 for i in range(33):
  front.beam('Aluminium',.52+i*1.061,.922,4.28,.047,1.68,.092)
  front.beam('Welcome',.52+i*1.061,1.21,4.257,.126,.29,.037)
 front.sign('goods',26.5,1.81,4.41,10.15,.94)
 front.sign('entrance',6.86,1.81,4.42,9.37,.93)
 front.sign('144',.81,.405,3.52,1.51,.41)
 front.sign('M',8.5,1.38,12.21,12.5,1.58)
 front.sign('arts',26.3,1.38,8.33,11.62,1.27)
 # Directory at the western return. Brushed metal reveals and a glazed edge.
 westDoor=Bay((-103.20,31.99),(-103.27,9.29),z)
 for i in range(10):
  westDoor.beam('Satin',22.17-.38*i,.072,-.71,.349,.27,4.64)
 westDoor.beam('Frame',20.49,.22,.19,3.28,.15,3.47)
 westDoor.sign('M',20.49,.319,2.89,3.08,.58)
 for j,k in enumerate(('shop','dir','food','arts')):
  westDoor.sign(k,20.49,.337,2.26-.457*j,3.01,.366)
 for x in [18.83,22.16]:
  westDoor.beam('Silver',x,.28,.14,.075,.135,3.53)
  westDoor.beam('Welcome',x,.362,.27,.034,.025,3.22)
 westDoor.beam('Aluminium',20.48,.47,3.64,3.64,.91,.17)
 light(*westDoor.xyz(20.68,.86,3.43),28,'ffddcb',.34,5.1)
 for x in (2.07,7.6,13.,18.,22.9,27.5,32.85):
  light(*front.xyz(x,.94,3.74),52,'ffcea4',.39,6.5)
 front.sign('dir',7.51,.182,2.87,4.31,.71)
 for x in (6.23,8.78):
  front.beam('Satin',x,.17,-.33,.197,.326,3.59)
  front.beam('Frost',x,.345,.16,.074,.041,2.6)
 # White framing and the patterned gold veil in front of the suite windows.
 group='MercureFolds'
 front.pane('ShadowPane',0,L,-.87,17.16,74.)
 for j in range(2):
  front.beam('Opal',.31+j*(L-.62),0,17.23,.68,1.93,56.7)
 for h in [17.18,73.18]:front.beam('Opal',L/2,.04,h,L,2.12,.82)
 low,top=18.,73.18
 step=(top-low)/16
 w=(L-1.24)/16
 for j in range(16):
  a=.62+w*j;b=a+w
  front.beam('Aluminium',a,.03,low,.085,1.58,top-low)
  for i in range(16):
   h=low+step*i
   lit=rand.random()
   if lit<.46:front.pane('Drapery' if lit<.19 else 'SuiteShade',a,b,-.682,h+.28,h+step-.21,suite(rand.randrange(16)))
   front.pane('ShopGlass' if lit<.46 else 'Glass',a,b,-.48,h+.14,h+step-.18)
   front.beam('InkPanel',(a+b)/2,-.33,h,w,.64,.44)
   front.beam('Steel',a+w*.61,-.41,h,.06,.24,step)
 # Eight folded vertical ribbons, alternating between a valley and a ridge.
 # Geometry for each pair of angled faces plus narrow, warm edge lights.
 for i in range(8):
  x=.62+(2*i+1)*w
  for j in range(14):
   h=low+(j+1)*step
   X=x+(-.31 if (j+i)%2 else .31)
   Y=x+(.31 if (j+i)%2 else -.31)
   side=-1 if (j+i)%2 else 1
   p=(X,.47,h);q=(Y,.47,h+step)
   r=(X+side*1.46,1.47,h+step*.5)
   t=(Y-side*.95,.84,h+step*.5)
   def plate(a,b,c,m):
    a,b,c=[front.xyz(*v) for v in [a,b,c]]
    if np.cross(np.subtract(b,a),np.subtract(c,a))[1]>0:b,c=c,b
    tri(m,a,b,c,[(0,0),(1.,.5),(0,1)])
   plate(p,q,r,'SunScreen');plate(p,q,t,'AmberWash')
   for a,b in [(p,r),(r,q),(q,t),(t,p)]:
    front.tube('SunScreen',a,b,.058)
   front.tube('HotelGold',(X,.624,h),(Y,.624,h+step),.077)
   front.tube('HotelGold',r,q,.043)
   if j%2==0:
    front.tube('HotelGold',p,r,.03)
    front.tube('HotelGold',q,t,.03)
   for a,b in [(p,r),(r,q)]:
    for f in [.2,.4,.6,.8]:
     end=tuple(a[k]*(1-f)+b[k]*f for k in range(3))
     u=(end[2]-h)/step
     front.tube('SunScreen',(X*(1-u)+Y*u,.57,end[2]),end,.021)
 group='MercureWest'
 west=Bay((-103.20,31.99),(-103.27,9.29),z)
 west.pane('Stone',0,west.L,-.082,17.,74.)
 for floor in range(16):
  h=18.+floor*step
  for j in range(6):
   a=j*west.L/6
   west.beam('Opal',a+west.L/12,.048,h,west.L/6-.023,.2,step-.022)
  west.beam('Shadow',9.6,.17,h+.29,1.57,.12,2.47)
  west.pane('Glass',8.94,10.26,.245,h+.37,h+2.63)
 for i in range(16):west.sign('m'+str(i),18.73,.304,68.99-i*1.454,1.52,1.46)
 # Unlit tower core behind the patterned facade.
 box('Stone',-85.83,20.4,z+73.94,14,6,.06)
 # L7. Perimeter retail plinth. Set the upper curtain wall inside the edge.
 group='LotteBase'
 z=base(612473483)
 east,side,street,west=shell(-132.,-68.05,-80.8,-39.,z)
 for k,f in enumerate((street,west,side,east)):
  L=f.L
  if k>1:
   f.pane('BlueGrey',0,L,0,-1.86,14.)
   continue
  count=10 if k==0 else 6
  f.shop(count,5.08,0,[3,4,1,5,7,7,3,3,0,0])
  for j in range(count*3):
   a=L*j/(count*3);b=L*(j+1)/(count*3)
   f.pane('Frost' if j%7 else 'Opal',a,b,-.23,5.,8.57)
   f.pane('ShopGlass',a,b,.022,5.,13.81)
   f.pane('Drapery' if j%13<7 else 'Glass',a,b,-.49,8.55,13.91,suite(j//3))
   f.beam('Satin',a,.031,4.93,.078,.139,9.2)
   f.beam('Frame',.5*(a+b),-.13,12.73,b-a,.25,.067)
  for h in [4.92,8.45,13.8]:f.beam('Opal',L/2,-.17,h,L,.99,.23)
 for name,t in [('sport',42),('clinic',24),('salon',10)]:street.sign(name,t,.26,9.51,10.4,1.4)
 street.sign('141',50.12,.22,3.61,1.83,.5)
 street.sign('L',9,.51,4.28,9.8,1.27)
 west.sign('coffee',24.,.6,5.47,9.89,1.89)
 cap(-132.,-68.05,-80.8,-39.,z+14.12)
 group='LotteSuites'
 rows=shell(-130.44,-66.93,-82.36,-41.36,z)
 for faceid,f in enumerate(rows):
  L=f.L;N=14 if faceid%2==0 else 7;w=L/N
  f.pane('ShadowPane',0,L,-.57,14,79.97)
  for i in range(N):
   a=i*w;b=a+w;x=(a+b)*.5
   f.beam('Satin',a,.115,14.,.18,.46,65.93)
   f.beam('Opal',a+.188,.026,14.,.325,.17,54.92)
   for row in range(16):
    h=14.+row*3.4375
    lighted=rand.random()
    back=rand.randrange(16)
    if lighted<.394:
     f.pane('Drapery' if lighted<.238 else 'SuiteShade',a+.25,b-.019,-.45,h+.13,h+3.36,suite(back))
     f.pane('ShopGlass',a+.324,b-.082,-.125,h+.18,h+3.27)
    else:f.pane(rand.choice(['BlueGrey','Glass','CloudPane','ShadowPane']),a+.25,b-.033,-.121,h+.15,h+3.34)
    f.beam('Steel',a+w*.68,-.063,h+.17,.087,.153,3.21)
    f.beam('Silver',x,.04,h,w,.42,.138)
    f.beam('Frost' if (i+row)%5 else 'Satin',x,.032,h+.065,w-.024,.43,.29)
    f.beam('Opal',b-.26,.017,h+.35,.32+(i%3)*.052,.18,3.06)
    if lighted<.12:f.beam('Welcome',x,-.273,h+3.04,w*.33,.093,.083)
   # Tall top floor glazing and a violet and white illuminated crown.
   f.pane('Glass',a,b,-.26,69.,79.76)
   f.beam('Satin',a,.14,69.,.381,.63,10.94)
   f.beam('Opal',a,.52,73.44,.134,.23,6.51)
   for h in [69.,71.9,75.5,78.64]:
    f.beam('Frame',x,-.069,h,w,.48,.188)
   f.pane('RoofViolet' if i%5 in (1,2) else 'ColdOffice',a+.31,b-.31,-.159,76.13,79.77)
   f.beam('Welcome',x,.05,79.64,w-.33,.21,.14)
   if i%3!=1:
    f.pane('Drapery',a+.21,b-.23,-.166,69.68,71.73,suite(i))
    f.beam('HotelGold',x,-.036,71.57,w-.43,.094,.076)
  f.beam('Opal',L/2,.055,79.82,L,.67,.18)
 rows[2].sign('L',36.48,.725,73.01,18.35,3.11)
 cap(-130.44,-66.93,-82.36,-41.36,z+80.)
 # West billboard, mounted on a metal service frame above the lower terrace.
 face=rows[3]
 group='LottePoster'
 for h in [19.93,28.28,37.06]:face.beam('Aluminium',18.27,.66,h,13.36,1.68,.182)
 face.sign('coffeead',18.27,1.53,19.63,13.42,17.83,False)
 for j in range(7):
  face.beam('Steel',12.62+1.87*j,1.98,37.55,.09,1.23,.13)
  face.beam('Welcome',12.62+1.87*j,2.52,37.45,.79,.239,.165)
 # The angular light pattern two blocks east is visible behind the L7 plinth.
 # The upper wall is aligned to the narrow south-facing side of way 1467292578.
 group='YanghwaEastLines'
 face=Bay((-35.6,-37.9),(-71.4,-37.6),tower_heights[1467292578][0])
 face.pane('BlueGrey',.08,35.7,.34,37.,68.88)
 for j in range(17):
  face.beam('Steel',j*2.22,.39,37.,.057,.17,31.95)
 for j in range(15):
  face.beam('Satin',17.85,.432,37.+j*2.27,35.65,.093,.062)
 pts=[(.3,50),(12,66),(22,48),(35.5,65),(8,58),(13.4,40),(28.5,66.4),(35.4,44.4),(.3,63.5)]
 for i,(a,b) in enumerate(zip(pts,pts[1:])):
  face.tube('Welcome' if i not in (2,5) else 'HotelGold',(a[0],.64,a[1]),(b[0],.64,b[1]),.116)
 # H-Cube. Break up the corner with three projecting glass volumes and a core.
 z=base(298530915)
 group='CubeRetail'
 for j,f in enumerate(shell(-148.12,10.03,-108.67,40.,z)):
  if j in (0,3):
   f.shop(8 if j==0 else 6,5.98,-.51,[1,4,4,1,1,5,5,1])
   f.beam('Shadow',f.L*.5,-.21,5.48,f.L,1.73,.38)
   f.beam('Welcome',f.L*.5,.64,5.66,f.L,.086,.089)
   if not j:
    f.sign('cube',29.2,.958,4.82,13.1,1.56)
    f.sign('coffee',8.8,.952,4.72,11.1,1.36)
   else:f.sign('cube',21.,.97,4.98,12.21,1.41)
  else:f.pane('Frame',0,f.L,0,-1.27,6.23)
 box('Opal',-132.51,44.76,z-1.,29.,9.13,61.78)
 for i in range(19):
  box('Satin',-147.18,40.31+i*.49,z+.1,.92,.105,60.84)
 group='CubeSkin'
 for layer,(ax,ay,bx,by,h,H,floors) in enumerate([
   (-148.12,10.03,-108.67,40.,5.86,18.,2),
   (-144.,13.44,-113.2,40.,18.,20.6,1),
   (-146.15,12.12,-113.66,40.,20.6,39.66,4),
   (-142.22,10.2,-109.23,40.,39.66,60.95,4)]):
  if layer==3:group='CubeCrown'
  cap(ax,ay,bx,by,z+h,'Opal',.29)
  for m,f in enumerate(shell(ax,ay,bx,by,z)):
   L=f.L
   N=round(L/1.71)
   step=(H-h)/floors
   for j in range(N):
    a=j*L/N;b=(j+1)*L/N;x=.5*(a+b)
    f.beam('Silver' if layer!=3 else 'Steel',a,.04,h,.067,.18,H-h)
    if (layer==0 or (layer==2 and m==3)) and m in (0,3):
     f.beam('Opal',a,.365,h,.149,.84,H-h)
     f.beam('Frost',a,.8,h,.095,.037,H-h)
    for k in range(floors):
     low=h+k*step
     panes=['BlueGrey','Glass','CloudPane'] if layer!=3 else ['SilverSky','BlueGrey','SilverSky']
     inner=(j//4+k*3+m+layer*7)%7
     if inner in (1,4) and layer!=1:
      f.pane('SuiteShade' if inner==1 and layer!=0 else 'Drapery',a,b,-.68,low+.77,low+step-.1,suite(k+j//3))
      f.pane('ShopGlass',a,b,0,low+.77,low+step-.1)
      f.beam('ColdOffice',x,-.18,low+step-.52,b-a-.08,.18,.102)
     else:f.pane(rand.choice(panes),a,b,0,low+.77,low+step-.1)
     f.pane('ShadowPane',a,b,-.017,low,low+.78)
     f.beam('Satin',x,.026,low+step-.128,b-a,.18,.142)
     f.beam('Frame',x,.014,low+.74,b-a,.18,.068)
   for h0 in [h,H-.23]:
    f.beam('Aluminium',L/2,.16,h0,L,.7,.249)
    if h0==h and layer!=1:f.beam('Frost',L/2,.517,h0,L,.083,.083)
  cap(ax,ay,bx,by,z+H+.05)
 cap(-146.92,40.15,-117.84,49.37,z+61.)
hotel_art()
