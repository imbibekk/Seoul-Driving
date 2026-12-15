# The four facade interventions in this file use the station's local grid.
# Way 691166536 at 153 Yanghwa-ro is the E-Land building across from Exit 9.
mat('RedGlass','9c1e2b',.21,.42,.12)
mat('Shadow','14171d',.44,.39)
mat('Curtain','4c7480',.17,.65)
mat('Pearl','e1d9c7',.53,.025)
mat('Ribbon','ffffff',.4,.07,.44,'station.png')
mat('Satin','989496',.37,.66)
mat('Columns','dbd7cf',.41,.19)
exec((root/'Tools/eland.py').read_text())
# LG Palais has a banded tenant directory with side wings. Tenant lines are
# illustrative, with no personal names or phone numbers from the source.
group='Palais'
x=3.14;y=8.126;z=elev(x,y)+.13
rod('Steel',(x,y,z-.18),(x,y,z+3.32),.659,40)
for side in [-1,1]:
 c='Red' if side<0 else 'LightStone'
 box(c,x+.075,y+side*.715,z-.067,.236,.16,3.85)
 box(c,x+.074,y+side*.932,z+3.28,.246,.66,.529)
 for j in range(3):rod('Silver',(x-.07,y+side*1.115,z+3.365+.15*j),(x-.035,y+side*1.115,z+3.365+.15*j),.038)
for row in range(8):
 h=z+.334+(7-row)*.43
 name='ring'+str(row)
 u0,v0,u1,v1=tiles[name]
 for j in range(24):
  p=j/24;q=(j+1)/24
  def point(k):
   t=pi+2.76*(k-.5)
   return x+.681*cos(t),y+.681*sin(t)
  wall('Ribbon',point(p),point(q),h,h+.398,(u0+(1-q)*(u1-u0),v0,u0+(1-p)*(u1-u0),v1))
 rod('Satin',(x,y,h+.4),(x,y,h+.431),.686,36)
light(x-1.1,y-.26,z+2.57,27,'ffe0a9',.44)
# Louvers around the stair core and bands above the commercial part of the tower.
h=elev(35,27)+.14
for row in range(17):
 a=h+4.35+row*3.979
 for j in range(7):
  box('Pearl',4.42,13.13+j*4.678,a,.198,4.648,.936)
 if row>=2:
  for j in range(13):
   box('Pearl',7.28+4.77*j,9.41+.032*j,a,4.739,.189,.936)
for j in range(13):
 box('Columns',4.868+5.17*j,9.377+.034*j,h+12.31,.285,.36,59.69)
for i in range(12):
 box('Aluminium',4.16,13.34+.217*i,h+4.33,.37,.119,67.57)
box('Shadow',4.62,17.25,h+3.311,.61,14.37,1.202)
mark('open',(4.294,16.94),(4.294,13.67),h+3.39,1.025)
mark('palais',(4.271,23.67),(4.271,18.03),h+3.37,1.073)

# Mirae Plaza, OSM 358994146. The 13.8 m display wraps the rounded end facing
# the Exit 8 approach. The real changing ads are replaced by an original poster.
group='Mirae166'
z=elev(134,14)+.152
for j in range(14):
 x=120.07+1.882*j
 for k in range(14):
  h=z+4.32+k*4.32
  box('Glass' if (j+k)%4 else 'Curtain', x+.94,12.91,h,1.849,.135,4.273)
  box('Satin',x,12.745,h,.062,.235,4.32)
  for a in [0,1.42,3.98]:box('Satin',x+.934,12.77,h+a,1.88,.153,.063)
for j in range(6):
 for k in range(14):
  h=z+4.32+4.32*k
  box('LightStone',147.147,14.44+2.18*j,h,.335,2.18,4.33)
  box('Glass',147.34,14.44+2.18*j,h+.742,.168,1.11,2.328)
# Curved surface subdivided by arc length so the image wraps continuously.
def skin(t,r):
 a=-.5*pi+.5*pi*t
 return (143.55+r*cos(a),16.69+r*sin(a))
for j in range(48):
 a=j/48;b=(j+1)/48
 for k in range(15):
  h=z+4.32*k
  wall('Curtain' if k%2 else 'Glass',skin(a,5.45),skin(b,5.45),h,h+4.32)
  wall('Silver',skin(a,5.51),skin(b,5.51),h,h+.119)
 for t in [z+10.01,z+26.4]:wall('Frame',skin(a,5.76),skin(b,5.76),t,t+.288)
 if j%4==0:
  rod('Silver',(*skin(a,5.478),z),(*skin(a,5.478),z+65.4),.055,6)
screen=[(138.965,11.02)]+[skin(i/48,5.67) for i in range(49)]+[(149.22,16.999)]
u0,v0,u1,v1=tiles['echo'];length=sum(math.dist(a,b) for a,b in zip(screen,screen[1:]));s=0
for a,b in zip(screen,screen[1:]):
 width=math.dist(a,b)
 wall('Screen',a,b,z+10.27,z+26.47,(u1-(s+width)/length*(u1-u0),v0,u1-s/length*(u1-u0),v1))
 s+=width
light(143,8,z+14,300,'b47fe6',2,22)
for i in range(8):
 x=120.16+i*3.21
 box('Satin',x,12.41,z+63,.19,.19,2.58)
box('Aluminium',133,12.38,z+65.36,27.91,1.194,.44)
# Illuminated ground-floor bays continue across the curved corner. The shop
# interiors and the store occupying this space are illustrative.
front=[(120.03+j*18.95/8,12.37) for j in range(9)]+[(141.15,11.57)]
front+=[skin(j/6,5.7) for j in range(7)]+[(148.38,18.86)]
front+=[(147.72,20.64+j*1.92) for j in range(4)]
for j,(a,b) in enumerate(zip(front,front[1:])):
 d=math.dist(a,b);ang=math.atan2(b[1]-a[1],b[0]-a[0])
 x,y=(a[0]+b[0])*.5,(a[1]+b[1])*.5
 wall('Shop',a,b,z-.29,z+3.56,uv([1,1,3,3,5,5][(j//2)%6]))
 box('Shadow',*a,z-.29,.096,.154,4.68,ang)
 for h,t,m in [(0,.19,'Charcoal'),(2.88,.034,'Silver'),(3.46,.71,'Shadow'),(4.16,.26,'Satin')]:
  box(m,x,y,z+h,d+.03,.24,t,ang)
 box('LED',x+.143*sin(ang),y-.143*cos(ang),z+3.47,d,.065,.045,ang)
 if j in (3,7,12,17):light(x+.55*sin(ang),y-.55*cos(ang),z+2.94,72,'ffd2a4',.83,6.5)
