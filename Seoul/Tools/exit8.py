# Entrance 8. The centre of the upper landing is the mapped OSM node.
# x is positive toward the cross street. Dimensions estimated from street photos.
def entrance8(X,Y):
 Z=elev(X+2.,Y)+.152
 def p(x,y,z):return (X+x,Y+y,Z+z)
 def block(m,x,y,z,w,d,h):box(m,*p(x,y,z),w,d,h)
 def bar(m,x,y,z,a,b,c,r=.031,n=12):rod(m,p(x,y,z),p(a,b,c),r,n)
 def face(k,x,y,w,z,h,material='Mapo8'):
  wall(material,(X+x,Y+y-w/2),(X+x,Y+y+w/2),Z+z,Z+z+h,tiles[k])
 mat('Mapo8','ffffff',.35,.03,.57,'entrance8.png')
 mat('Wrap8','ffffff',.45,.08,.096,'entrance8.png')
 mat('Brushed8','ccc9c1',.371,.48)
 mat('Soffit8','dbded7',.44,.14,.056,'entrance8.png')
 mat('Glazed8','b0beac',.225,.05)
 mat('Nickel8','d7d8d4',.155,.81)
 # Opening, tread nosing and landing
 for j in range(38):
  x=-.149-j*.298;h=.463-j*.152
  block('Granite',x,0,h-.179,.299,3.58,.179)
  block('Steel',x-.118,0,h,.032,3.54,.004)
  if j%5==2:block('Yellow',x-.087,0,h,.015,3.51,.004)
 for k in range(6):
  y=-1.49+.596*k
  for j in range(3):
   h=.154*(j+1);x=1.992-.355*j;depth=.355 if j!=2 else 1.284
   block('Granite',x-.5*depth,y,-.106,depth,.594,h+.106)
   block('Granite',x-.5*depth,y,h-.044,depth,.594,.045)
   bar('Nickel8',x+.002,y-.295,h-.018,x+.002,y+.295,h-.018,.009,8)
   for i in range(3):block('Rubber',x-.026-i*.018,y,h+.001,.007,.584,.0025)
 for s in (-1,1):
  y=s*1.932
  block('Charcoal',-5.464,y,-5.52,11.81,.32,6.96)
  block('Granite',-5.465,y,1.437,11.831,.387,.071)
  for i in range(18):
   block('Granite',.123-i*.655,y+s*.166,-.125,.649,.027,1.567)
   block('Steel',.123-i*.655,y+s*.172,1.356,.65,.033,.021)
  for i in range(39):
   for j in range(20):
    h=1.437-(j+1)*.32
    if h<.026-i*.151:break
    block('Glazed8',.275-i*.3,y-s*.168,h,.297,.023,.316)
  # Granite cheek with sloping cap and exposed base
  for b in [-1,1]:
   yy=y+.157*b
   quad('Charcoal',p(.435,yy,-.09),p(2.085,yy,-.09),p(2.085,yy,.18),p(.435,yy,.677))
  for a,h in [(.435,.677),(2.085,.18)]:block('Granite',a,y,-.079,.021,.317,h+.079)
  quad('Granite',p(.426,y-.164,.68),p(2.105,y-.164,.178),p(2.105,y+.164,.178),p(.426,y+.164,.68))
  # Polished guards, returns and mounting flanges on the three outside steps.
  for x,h,top in [(.444,.67,1.853),(.795,.565,1.853),(1.066,.48,1.774),(1.327,.395,1.65),(1.80,.267,1.423)]:
   bar('Nickel8',x,y,h,x,y,top,.021 if 0.46<x<1.75 else .037)
   bar('Silver',x,y,h-.013,x,y,h+.031,.071)
  for delta in [0.,-.342]:
   path=[(.318,1.852),(.84,1.852),(.948,1.824),(1.72,1.448),(1.813,1.423),(2.079,1.423),(2.145,1.386)]
   for (x,h),(a,b) in zip(path,path[1:]):
    bar('Nickel8',x,y,h+delta,a,y,b+delta,.035)
   bar('Nickel8',2.145,y,1.386+delta,2.145,y,1.314+delta,.035)
  bar('Nickel8',2.145,y,1.376,2.145,y,1.009,.036)
  bar('Nickel8',2.145,y,1.009,1.807,y,1.009,.033)
  # Descending interior handrails
  yy=s*1.662
  bar('Nickel8',.356,yy,1.286,-.01,yy,1.286)
  bar('Nickel8',-.01,yy,1.286,-10.95,yy,-4.28)
  for i in range(10):
   x=-.08-i*1.139;h=1.253+x*.509
   bar('Steel',x,y-s*.161,h,x,yy,h,.021)
  for x in [-.57,-5.9,-10.9]:
   block('Aluminium',x,y,1.505,.303,.262,2.135)
   block('Nickel8',x,y,1.506,.337,.296,.121)
   block('Frame',x,y,3.488,.344,.309,.116)
   for t in [-.084,.084]:block('Steel',x+.153,y+t,1.562,.006,.007,1.94)
  face('watch8',-.412,y,.219,2.14,.283,'Wrap8')
  a,b=X-.652,X-5.78
  if s<0:a,b=b,a
  wall('Wrap8',(b,Y+y-s*.171),(a,Y+y-s*.171),Z+1.543,Z+3.393,tiles['wave8'])
  wall('Wrap8',(a,Y+y+s*.145),(b,Y+y+s*.145),Z+1.543,Z+3.393,tiles['wave8'])
  block('Steel',-3.216,y,1.545,5.13,.273,1.843)
  for x in [-.64,-5.79]:bar('Nickel8',x,y-s*.166,1.514,x,y-s*.166,3.493,.022)
  # Thin upper and lower rails around the wrap
  for h in (1.544,3.389):bar('Aluminium',-.66,y-s*.18,h,-5.83,y-s*.18,h,.029)
  a,b=X-.23,X-2.09
  if s<0:a,b=b,a
  wall('Wrap8',(b,Y+s*1.742),(a,Y+s*1.742),Z+.774,Z+1.26,tiles['line8'])
  for j in range(6):block('LED',-1.7*j-.83,y-s*.189,.23-j*.87,.53,.018,.045)
 block('Stone',-11.37,0,-5.5,.153,3.99,6.969)
 block('Steel',-11.37,0,1.466,.132,3.99,2.127)
 face('wave8',-11.274,0,3.54,-2.02,1.183,'Wrap8')
 # Horizontal aluminum fascia and printed soffit, outside the service conduits
 block('Frame',-4.745,0,3.623,13.59,4.684,.63)
 for i,h in enumerate([.166,.291,.163]):
  z=[3.624,3.807,4.114][i]
  block('Brushed8',2.062,0,z,.045,4.69,h)
  for s in [-1,1]:
   for j in range(8):block('Brushed8',1.192-j*1.696,s*2.357,z,1.689,.054,h)
 block('Frame',2.092,0,3.615,.036,3.411,.51)
 face('transit8',2.118,0,3.389,3.628,.489)
 for j in range(3):
  a=2.038-j*4.525
  quad('Soffit8',p(a,-2.319,3.613),p(a-4.51,-2.319,3.613),p(a-4.51,2.319,3.613),p(a,2.319,3.613),tiles['dots8'])
 for j in range(17):block('Steel',2.047-j*.846,0,3.608,.008,4.633,.016)
 for s in [-1,1]:
  for x in [-1.23,-4.57,-8.94]:
   bar('Steel',x,s*1.286,3.573,x,s*1.286,3.615,.116,16)
   bar('LED',x,s*1.286,3.566,x,s*1.286,3.574,.085,16)
 for x,h,intensity in [(.86,3.226,54),(-2.96,2.971,76),(-7.11,1.64,89),(-4.25,-.58,91),(-8.91,-2.84,112)]:
  light(*p(x,0,h),intensity,'fff5dc',.62,6.4)
 # Bounce from the opposite shopfront and small service lights.
 light(*p(5.64,1.6,3.74),181,'ffead6',1.93,9.8)
 for y in [-1.82,1.82]:
  bar('Aluminium',1.758,y,3.595,1.758,y,3.621,.092,16)
  bar('LED',1.758,y,3.588,1.758,y,3.601,.079,16)
  light(*p(1.979,y,3.354),20,'fff1d6',.47,4.8)
 # Studded warning tiles and tactile guide channel towards the corner.
 def tile8(x,y,height,guidance=False):
  block('Yellow',x,y,height,.295,.295,.014)
  if guidance:
   for k in range(4):block('Yellow',x,y-.0975+.065*k,height+.014,.271,.031,.008)
  else:
   for k in [-.092,0,.092]:
    for l in [-.092,0,.092]:bar('Yellow',x+k,y+l,height+.014,x+k,y+l,height+.023,.021,7)
 for x in [.312,.612,2.443,2.743]:
  for j in range(10):
   y=-1.35+j*.3
   tile8(x,y,.463 if x<1 else elev(X+x,Y+y)+.155-Z)
 for i in range(14):
  x=3.043+.3*i
  for y in [-.15,.15]:tile8(x,y,elev(X+x,Y+y)+.155-Z,True)
 for y in [-2.34,2.334]:
  bar('Steel',2.347,y,-.093,2.347,y,.909,.053)
  for z in [.687,.779]:bar('Silver',2.347,y,z,2.347,y,z+.037,.055)
group='Exit8'
entrance8(X8,Y8)

# A rental bike parked alongside the curb. Local coordinates run from rear
# to front wheel, with the front turned toward the cross street.
def curb_bike(cx,cy,turn):
 dx=cos(turn);dy=sin(turn);z=elev(cx,cy)+.159
 def pt(x,y,h):return cx+dx*x-dy*y,cy+dy*x+dx*y,z+h
 def pipe(m,a,b,r,n=9):rod(m,pt(*a),pt(*b),r,n)
 def plate(m,x,y,h,w,d,t):box(m,*pt(x,y,h),w,d,t,turn)
 def rim(x,y,h,r,width,m,n=36,span=2*pi,start=0):
  def at(j):return x+r*cos(start+span*j/n),y,h+r*sin(start+span*j/n)
  for j in range(n):pipe(m,at(j),at(j+1),width,7)
 for x in [-.557,.557]:
  rim(x,0,.338,.307,.031,'Rubber')
  rim(x,0,.338,.279,.012,'Silver')
  rim(x,0,.338,.297,.004,'LightStone')
  for i in range(24):
   theta=i*pi/12
   pipe('Aluminium',(x,(-1)**i*.042,.338),(x+.278*cos(theta),0,.338+.278*sin(theta)),.0027,5)
  pipe('Steel',(x,-.085,.338),(x,.085,.338),.039,12)
  rim(x,0,.338,.351,.023,'Frame',18,1.14*pi,.085 if x<0 else .78)
  plate('Yellow',x-.182,0,.436,.067,.022,.024)
 for side in [-.073,.073]:
  for x,h in [(-.135,.307),(-.245,.753)]:pipe('Red',(-.557,side,.338),(x,side*.34,h),.016)
  pipe('Frame',(.557,side,.338),(.432,side*.42,.792),.026)
  pipe('Silver',(-.789,side,.777),(-.55,side,.34),.009)
 pipe('Red',(-.132,0,.311),(-.261,0,.83),.031)
 pipe('Red',(-.135,0,.31),(.442,0,.724),.047)
 pipe('Red',(-.201,0,.58),(.431,0,.789),.021)
 pipe('Steel',(.451,0,.688),(.392,0,.908),.04)
 pipe('Silver',(.392,0,.908),(.36,0,1.052),.021)
 pipe('Steel',(.36,-.295,1.052),(.36,.295,1.052),.017)
 for side in (-1,1):pipe('Rubber',(.36,side*.20,1.052),(.285,side*.325,1.093),.023)
 for side in (-1,1):
  pipe('Rubber',(.34,.182*side,1.06),(.562,.137*side,.907),.006)
  pipe('Rubber',(.562,.137*side,.907),(.421,.031*side,.7),.006)
 pipe('Silver',(-.259,0,.77),(-.285,0,.92),.021)
 pipe('Rubber',(-.39,0,.935),(-.166,0,.927),.043)
 plate('Rubber',-.338,0,.908,.147,.172,.061)
 plate('Steel',-.628,0,.747,.43,.19,.032)
 plate('Red',-.853,0,.723,.023,.106,.041)
 plate('Dark',.585,0,.799,.26,.327,.029)
 for k in range(3):
  h=.827+k*.089
  for s in (-1,1):
   pipe('Steel',(.454,.168*s,h),(.753,.168*s,h),.009)
   pipe('Steel',(.605+.149*s,-.168,h),(.605+.149*s,.168,h),.009)
 for j in range(7):
  for s in (-1,1):
   for x,y in [(.455+j*.049,s*.168),(.605+s*.149,-.168+j*.056)]:
    pipe('Steel',(x,y,.812),(x,y,1.011),.006)
 rim(-.14,.079,.318,.09,.015,'Steel',18)
 pipe('Silver',(-.15,.081,.32),(-.04,.081,.226),.012)
 plate('Frame',-.04,.16,.218,.085,.173,.031)
 pipe('Steel',(-.276,-.04,.317),(-.385,-.213,.01),.014)
curb_bike(X8+2.967,Y8-2.909,.291)
