# The shopping route near Exit 9. Street furniture and stalls are estimates
# informed by photographs. The narrow block by LG uses way 612473487.
group='MarketRow'
def bench(x,y,long=2.12,angle=0.):
 z=elev(x,y)+.143
 def pt(a,b):return x+cos(angle)*a-sin(angle)*b,y+sin(angle)*a+cos(angle)*b
 for s in [-1,1]:
  box('Frame',*pt(s*long*.39,0),z-.078,.096,.542,.501,angle)
 for i in range(6):
  box('Wood',*pt(0,(i-2.5)*.094),z+.419,long,.083,.058,angle)
def bollard(x,y,h=.92):
 z=elev(x,y)+.126
 rod('Frame',(x,y,z-.179),(x,y,z+h),.072,12,.058)
 for top in [.081,.176]:rod('Silver',(x,y,z+h-top),(x,y,z+h-top+.041),.064,12)
 rod('Steel',(x,y,z),(x,y,z+.109),.101,12)
def post(x,y,sgn=1):
 z=elev(x,y)+.143
 rod('Steel',(x,y,z-.25),(x,y,z+5.85),.081,12,.051)
 rod('Frame',(x,y,z-.08),(x,y,z+.36),.178,12,.11)
 rod('Silver',(x,y,z+5.31),(x+sgn*1.37,y,z+5.99),.042,8)
 box('Steel',x+sgn*1.55,y,z+5.977,.65,.332,.092)
 box('Lamp',x+sgn*1.55,y,z+5.949,.563,.291,.042)
 for h in [2.917,4.578]:
  rod('Silver',(x,y,z+h),(x+sgn*1.02,y,z+h),.023,8)
 for s in [-1,1]:
  points=[(x+sgn*t,y+.014*s) for t in (.097,1.012)]
  if s*sgn>0:points.reverse()
  mark('lane_num',*points,z+2.933,1.624,'ShopSign')
 light(x+sgn*1.54,y,z+5.76,225,'ffe3c3',.326,11)
def tree(x,y,k):
 z=elev(x,y)+.15
 objects.append(['TreeZelkova'+str(k%2),x,y,z,(k*67)%360])

def plate(x,y,width,depth,ang):
 pavement.decal('RoadMark',x,y,width,depth,ang,tiles['floor_strip'])
def cover(x,y):
 z=pavement.height(x,y)+.003
 rod('Frame',(x,y,z-.052),(x,y,z),.365,36)
 rod('Steel',(x,y,z),(x,y,z+.004),.328,36)
 for j in range(8):
  s=j*pi/4
  box('Dark',x+.201*cos(s),y+.201*sin(s),z+.004,.185,.039,.006,s)
 rod('Aluminium',(x,y,z+.001),(x,y,z+.012),.103,16)
def strand(a,b,n,drop):
 def loc(t):
  return (a[0]+t*(b[0]-a[0]),a[1]+t*(b[1]-a[1]),a[2]+t*(b[2]-a[2])-drop*4*t*(1-t))
 for j in range(n):
  p=loc(j/n);q=loc((j+1)/n)
  rod('Frame',p,q,.013,5)
  x,y,z=loc((j+.5)/n)
  rod('Frame',(x,y,z-.149),(x,y,z),.017,5)
  rod('Amber',(x,y,z-.239),(x,y,z-.145),.05,8,.034)
# Enclosed market booths and a covered deck on the long mapped footprint.
exec((root/'Tools/countertops.py').read_text())
for a in range(5):
 y=19.48+3.922*a;x=.76+.038*a;z=elev(x,y)+.145
 box('Steel',x,y,z-.096,3.628,3.92,.224)
 box('Shadow',x+1.343,y,z,.78,3.871,2.781)
 box('Steel',x,y,z+2.779,3.92,3.971,.227)
 for s in [-1,1]:
  box('Frame',x-1.711,y+s*1.884,z,.164,.15,2.898)
  box('Stone',x+1.65,y+s*1.884,z,.164,.15,2.898)
  for k in range(12):
   box('Wood',x+.1,y+s*1.883,z+.171+k*.219,3.26,.096,.12)
 name,idx=[('street',3),('photo',8),('bake',7),('vinyl',8),('food',5)][a]
 u,v,U,V=uv(idx)
 wall('WarmRoom',(x+.79,y+1.785),(x+.79,y-1.785),z+.138,z+2.665,(u,v+.095,U,V-.012))
 box('Wood',x-1.455,y,z+.064,.48,3.53,.932)
 box('Parchment',x-1.492,y,z+.973,.618,3.552,.061)
 for k in range(21):box('Espresso',x-1.709,y-1.69+k*.169,z+.151,.033,.046,.741)
 for j in range(3):
  yc=y-1.088+j*1.088
  box('Frame',x-.875,yc,z+2.358,.027,.027,.46)
  rod('Amber',(x-.875,yc,z+2.248),(x-.875,yc,z+2.431),.139,12,.035)
 counter(a,x,y,z)
 for k in range(18):
  box('Red' if k%2 else 'Parchment',x-2.013,y+(k-8.5)*.217,z+2.652,.937,.217,.095)
  box('Red' if k%2 else 'Parchment',x-2.459,y+(k-8.5)*.217,z+2.44,.056,.217,.241)
 box('Dark',x-1.943,y,z+2.871,.093,3.806,.869)
 mark('mall_'+name,(x-2.002,y+1.88),(x-2.002,y-1.88),z+2.899,.793,'ShopSign')
 light(x-1.94,y,z+2.36,99,'ffcc89',.487,5.3)
for y,key in [(26.8,'kfc'),(31.65,'store')]:
 h=elev(4.4,y)
 box('Frame',4.356,y,h+3.108,.242,4.64,1.27)
 mark('mall_'+key,(4.228,y+2.27),(4.228,y-2.27),h+3.149,1.183,'ShopSign')
group='RedRoadFurniture'
for k,y in enumerate([14.5,24,33.2,45.1]):
 # The 152 shop elevations face a clear strip in the February photograph.
 # Relocate two estimated market trees farther along this pedestrian lane.
 tree(-12.128,[51.76,48.68,33.2,45.1][k],k)
 if k in [0,3]:tree(-2.24,y+.56,k+2)
for k in range(14):
 bollard(-11.173,11.11+k*3.01)
 if k%2==1:bollard(-3.31,11.11+k*3.01)
for y in [19.17,28.92,39.58]:
 bench(-12.47,y,2.51,pi*.5)
for y in [21.65,37.58]:post(-11.71,y)
post(-2.931,42.42,-1)
for i in range(12):
 y=10.5+i*3.51
 for x in [-10.47,-3.96]:pavement.line('Yellow',x,y,x,y+1.832,.094)
for y in [13,22,32,42,47]:
 strand((-16.55,y,elev(-16,y)+6.26),(4.3,y+.34,elev(4,y)+6.54),24,1.05)
for x,y in [(-8,18),(-4.6,37),(-7.6,49)]:cover(x,y)
for x,y in [(-4.67,66.6),(-4.89,87.21),(-3.22,99.89)]:cover(x,y)
for y in [62.8,69.7,76.5,84.14]:
 x=-7.03+.1225*(y-55.88)
 for side in [-1,1]:
  bollard(x+side*3.32,y)
  pavement.line('Yellow',x+side*2.65,y-1.73,x+side*2.65+.33,y+.98,.111)
for y in [63,70.2,79.21,86.01,92]:
 strand((-13.28,y,elev(-13,y)+5.67),(3.3,y+.48,elev(3,y)+6.18),19,.913)
for x,y,i in [(-9.72,65.32,0),(-9.51,72.49,1),(1.39,74.06,2),(5.82,89.21,1),(22.64,89.22,3),(59.85,89.11,6),(12.81,101.24,7),(37.65,100.91,8),(60.9,102.07,2)]:
 tree(x,y,i)
for x,y,s in [(-10.71,84.82,1),(2.2,88.14,1),(20,88.94,1),(35,99.96,-1),(50,88.96,1),(64,99.8,-1)]:
 post(x,y,s)
for x,y in [(8,101.67),(10.9,89.22),(26,89.22),(41,100.7),(49.2,100.68),(59.69,100.74)]:
 bench(x,y,2.48)
# The red pedestrian square has an offset line of street lamps and a canopy
# of warm bulbs. Keep its middle open for the walk between photo locations.
for k in range(12):
 x=5.8+5.48*k
 strand((x,85.43,elev(x,85)+5.86),(x+.84,105.48,elev(x,105)+6.36),24,1.052)
for x,y in [(11,96.7),(29,96.28),(52,95.85)]:plate(x,y,4.31,1.21,-pi*.5)
plate(-7.11,13.3,4.67,1.18,0)
plate(-3.73,83.6,4.18,1.09,pi-.122)
for j in range(13):
 x=5.5+j*4.88
 for yy in [92.01,99.35]:bollard(x,yy,.747)
for j in range(10):
 x=8+j*6.1
 for side in [-1,1]:
  y=96.37+.65*(1-j/9)+side*2.546
  pavement.line('Yellow',x,y,x+2.5,y-.051,.092)
# Stationary groups along the shop windows and coffee counters.
for i,x,y,a in [(2,-14.1,13.38,173),(4,-13.43,24.86,66),(7,-13.06,25.84,-111),(0,-2.52,21.44,6),(1,-2.71,22.17,-11),(5,-2.26,27.6,-4),(3,-2.42,35.98,-21),(6,-14.17,37.04,-72),(1,-13.39,42.3,24),(4,-12.42,42.87,-151),(7,-10.63,68.81,151),(3,-9.23,83.25,58),(2,-9.05,84.32,-130),(0,1.88,87.74,53),(5,2.88,87.99,151),(1,5.88,103.96,52),(4,6.78,104.08,117),(2,10.03,88.18,-99),(3,17.36,88.03,54),(0,17.98,88.32,-137),(6,24.08,101.21,3),(7,25.36,101.39,166),(2,38.06,89.23,56),(5,41.3,88.54,121),(4,42.11,88.79,-172),(3,49,101.73,14),(1,50,101.8,170),(7,58.39,88.64,43)]:person(i,x,y,a)
# The edge of the square beside the stage.
tree(71.24,91.72,2)
post(74.11,92.07,1)
bench(74.59,91.13,2.01)
person(3,68.96,91.13,-45)
person(6,68.35,91.52,-50)
person(0,73.29,92.93,-137)
person(2,74.43,93.41,-143)
strand((71.23,85.19,elev(71.23,85.19)+5.88),(74.11,92.07,elev(74.11,92.07)+5.77),9,.85)
