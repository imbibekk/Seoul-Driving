"""Woldeukeopbuk-ro 2-gil, based on the OSM street graph and bevel of way 690857948.
Local axes on each frontage point right and out when viewed from the street."""
import corner_print
def corner_district():
 global group
 atlas=corner_print.build(root/'Content/Seoul/Data')
 for label,power in [('ArcadeType',1.25),('Ceramic25',.093),('Box25',2.07),('Lattice25',.29)]:
  mat(label,'ffffff',.338,.07,power,'Corner25.png')
 for k,c,r,m,g in [('RoseCone','ec7b97',.39,.03,.29),('Roof25','43262a',.45,.31,.125),('TeaWood','663921',.4,.015,.085),('Gilt','e1a049',.259,.71,.34),('MilkBulb','fff2d1',.23,.01,4.88),('PostGrey','908d80',.68,.08,.03),('Flex','201e21',.61,.04,.018),('ParkSign','993421',.42,.19,.2),('Bumper','adac9c',.72,.01,.068)]:
  mat(k,c,r,m,g)
 plans={i:sh.orient_polygons(sh.Polygon(list(map(local,p)))) for p,l,i,k in osm['buildings'] if i in (690857948,690858001,690858006,691173601,691166536)}
 def edge(i,kind):
  p=list(plans[i].exterior.coords)
  q=[(A,B) for A,B in zip(p,p[1:]) if kind(A,B)]
  A,B=max(q,key=lambda pair:math.dist(*pair))
  x,y=(A[0]+B[0])/2,(A[1]+B[1])/2
  return x,y,math.atan2(A[1]-B[1],A[0]-B[0]),math.dist(A,B)
 def north(A,B):return A[0]-B[0]>2
 def side(A,B):return B[1]-A[1]>2
 def bevel(A,B):return A[0]-B[0]>3 and B[1]-A[1]>3
 def locate(x,y,a,z):
  u,v=cos(a),sin(a)
  def pt(t,d,h=0):return (x+t*u-d*v,y+t*v+d*u,z+h)
  def block(m,t,d,h,w,q,H):box(m,*pt(t,d,h),w,q,H,a)
  def plane(m,t,d,h,w,H,rect=(0,0,1,1)):
   wall(m,pt(t+w/2,d)[:2],pt(t-w/2,d)[:2],z+h,z+h+H,rect)
  def sign(k,t,d,h,w,H,m='ArcadeType',case=True):
   if case:block('Frame',t,d-.066,h-.039,w+.071,.119,H+.078)
   plane(m,t,d,h,w,H,atlas[k])
  def rail(m,A,B,r,n=7,r2=None):rod(m,pt(*A),pt(*B),r,n,r2)
  def blade(k,t,d,h,w,H):
   block('Frame',t,d+w*.5,h-.044,.225,w+.081,H+.088)
   for s in [-1,1]:
    wall('Box25',pt(t+.115*s,d-0.5*s*w+w/2)[:2],pt(t+.115*s,d+0.5*s*w+w/2)[:2],z+h,z+h+H,atlas[k])
   for f in [.155,H-.155]:block('Steel',t,d*.5,h+f,.084,d+.21,.069)
  return pt,block,plane,sign,rail,blade
 group='Ssaep25'
 z=elev(-12,-80)+.163
 # Inside corner floor and café shell. Keep the two window runs continuous.
 surface('TeaWood',plans[690857948],flat=z+.268)
 surface('LightStone',plans[690857948],flat=z+2.998)
 for i in range(5):
  x=-15.15-i*3.02
  for j in range(2):
   y=-79.73-j*3.11
   box('Wood',x,y,z+1.001,1.45,.792,.082)
   box('Bronze',x,y,z+.266,.31,.191,.737)
   for u in [-.46,.46]:
    for v in [-1,1]:
     box('TeaWood',x+u,y+v*.699,z+.268,.397,.414,.45)
     box('Wood',x+u,y+v*.918,z+.622,.411,.055,.58)
     box('LightStone',x+u,y+v*.133,z+1.091,.239,.233,.035)
   rod('Frame',(x,y,z+2.38),(x,y,z+3.08),.013)
   rod('Gilt',(x,y,z+2.35),(x,y,z+2.61),.267,16,.078)
   rod('MilkBulb',(x,y,z+2.318),(x,y,z+2.36),.195,16)
 for i in range(4):
  x=-12.2-5.04*i
  box('TeaWood',x,-85.5,z+.17,5.17,.14,3.02)
  rect=uv([5,8,1,7][i]);u,v,U,V=rect
  wall('Shop',(x+2.51,-85.416),(x-2.51,-85.416),z+.25,z+3.023,(u,v+.092,U,V))
  light(x,-81.17,z+2.531,115,'ffb66b',.88,6)
 end_mesh('Ssaep25_Dining')
 for axis in [north,bevel,side]:
  x,y,a,L=edge(690857948,axis)
  door=axis==bevel
  if axis==side:
   # The diagonal also has a positive y component.
   x,y,a,L=edge(690857948,lambda A,B:B[1]-A[1]>5.)
  pt,block,plane,sign,rail,blade=locate(x,y,a,z)
  def span(i,N):return (i+.5)*L/N-L/2
  n=4 if door else round(L/1.04)
  W=L/n
  block('TeaWood',0,.047,-.29,L+.024,.315,.559)
  block('TeaWood',0,-.037,2.84,L,.179,.178)
  for i in range(n):
   t=span(i,n)
   block('Bronze',t-W/2,.058,.262,.069,.14,2.629)
   plane('ShopGlass',t,.084,.307,W-.018,2.531)
   block('Wood',t,.058,.305,W,.126,.06)
   plane('Lattice25',t,.091,.468,W-.042,.363,atlas['brocade'])
   plane('Lattice25',t,.095,2.581,W-.042,.153,atlas['brocade'])
   if door and i in (1,2):
    rail('Gilt',(t-.42,.17,1.02),(t-.42,.17,1.72),.022)
    for h in (1.06,1.68):rail('Gilt',(t-.42,.07,h),(t-.42,.19,h),.021)
   if (not door and i%4==0) or (door and i in [0,3]):
    v=t if door else t-W/2+.116
    block('TeaWood',v,.15,.256,.32,.242,2.612)
    plane('Ceramic25',v,.279,.91,.312,1.88,atlas['wood'])
    rail('Gilt',(v,.24,2.313),(v,.47,2.313),.037)
    rail('MilkBulb',(v,.457,1.829),(v,.457,2.211),.079,10,.129)
    rail('Bronze',(v,.457,2.2),(v,.457,2.34),.168,10,.03)
    light(*pt(v,.621,1.99),32,'ffad59',.24,4.)
  # Sloped roof, distinct overlap on each row of fish-scale shingles.
  block('Roof25',0,.334,2.865,L+.302,.898,.173)
  for k in range(9):
   h=3.012+.159*k;d=.804-.075*k
   w=L+.57*(1-k/9)
   quad('Roof25',pt(w/2,d,h),pt(-w/2,d,h),pt(-w/2,d-.089,h+.19),pt(w/2,d-.089,h+.19))
   count=round(w/.307)
   for b in range(count):
    t=(b+.5)*w/count-w/2
    for q in range(5):
     def scallop(j):
      dh=-.081*sin(j*pi/5)
      return pt(t-.5*w/count*cos(j*pi/5),d+.017-.47*dh,h+dh)
     tri('Roof25',pt(t,d-.033,h+.108),scallop(q+1),scallop(q),[(.5,0),(1,1),(0,1)])
   block('Bronze',0,d-.034,h+.118,w,.063,.023)
  for i in range(round(L/1.41)):
   t=span(i,round(L/1.41))
   rail('Gilt',(t,.739,2.812),(t,.739,2.88),.066,8)
   rail('MilkBulb',(t,.739,2.791),(t,.739,2.816),.047,8)
  # Glazed ceramic facing and ribbon windows above the shop.
  for j in range(3):
   for i in range(round(L/1.4)):
    t=span(i,round(L/1.4));w=L/round(L/1.4)
    plane('Ceramic25',t,.11,4.4+j*2.21,w,2.21,atlas['tile'])
    h=4.61+j*2.21
    plane('Office' if (i+j)%3 else 'Pane',t,.117,h,w-.098,1.369,uv(7))
    block('Satin',t,.144,h+.025,.042,.096,1.295)
    block('Steel',t,.139,h-.011,w,.121,.084)
  if door:
   block('TeaWood',0,.368,-.131,L+.15,.876,.398)
   block('TeaWood',0,.919,-.188,2.394,.402,.343)
   sign('door',0,.861,3.018,2.05,.523,'Box25')
   for s in [-1,1]:
    rail('Gilt',(0,.86,4.086),(s*2.347,.86,2.991),.048,8)
    rail('Gilt',(s*.05,.86,4.075),(-s*.47,.86,4.639),.053,7,.008)
    for i in range(6):
     t=(.167+.351*i)*s
     h=4.012-.453*abs(t)
     rail('Gilt',(t,.854,3.012),(t,.854,h),.016,8)
     for j in range(5):
      an=2*pi*j/5
      r=min(.153,.5*(h-3.06))
      rail('Gilt',(t,.879,h-.131),(t+r*cos(an),.879,h-.131+r*sin(an)),.025,6,.012)
    # Flared finials, two gilded curved stems above the threshold.
    for j in range(11):
     def swirl(i):
      u=i/11
      return s*(.233+.139*cos(u*pi*1.74)),.886,4.291+.136*sin(u*pi*1.74)+u*.131
     rail('Gilt',swirl(j),swirl(j+1),.031,7)
    v=s*1.58
    rail('Bronze',(v,.523,.26),(v,.523,.678),.196,12,.249)
    for j in range(13):
     th=j*2.4
     rail('Leaf2',(v,.523,.623),(v+.248*cos(th),.523+.219*sin(th),1.32-.036*j),.066,6,.009)
   sign('window',0,.281,4.562,4.38,1.206)
   sign('eel',0,.355,6.021,4.889,1.708,'Box25')
   light(*pt(0,1.294,3.583),98,'ffd491',.54,5)
  elif axis==north:
   sign('thai',2.162,.864,3.024,7.592,1.317,'Box25')
   sign('book',-.14,.315,6.252,9.36,1.849)
   sign('window',5.657,.26,4.662,4.142,1.178)
   blade('pole',-6.73,.36,3.616,1.043,3.717)
   blade('fish',7.783,.484,5.123,.887,3.46)
  else:
   sign('corner',-.67,.857,3.05,4.203,.983)
   blade('pink',-.46,.34,4.839,.761,2.871)
  end_mesh('Ssaep25_'+('Door' if door else 'Front' if axis==north else 'Side'))
 group='DonggyoStores'
 # Across the junction. Shop positions come from the OSM points, glazing is estimated.
 for X,Y,A,L,kind in [(*edge(690858001,north),'store'),(*edge(690858006,lambda A,B:B[1]<A[1]-5),'cu')]:
  z=elev(X,Y)+.16
  pt,block,plane,sign,rail,blade=locate(X,Y,A,z)
  block('Frame',0,.30,-.47,L,.322,4.661)
  n=max(2,round(L/3.68))
  for i in range(n):
   t=L*((i+.5)/n-.5);w=L/n
   u,v,U,V=uv(0 if kind=='cu' else 4)
   plane('Shop',t,.49,.03,w,3.04,(u,v+.083,U,V))
   for q in [-.5,-.166,.166]:block('ElandChrome',t+w*q,.516,-.33,.038,.063,3.57)
  sign(kind,0,.63,3.085,L-.21,1.047)
  if kind=='cu':
   block('Leaf2',0,.66,3.012,L,.045,.066)
   blade('cu',L/2-.218,.57,3.22,1.45,.601)
   light(*pt(0,1.21,3.09),93,'bfffea',.619,5)
  end_mesh('DonggyoStores_'+kind)
 # Ground floor return at the mall. Keep pedestrian clearance on the wide pavement.
 for sideX,sgn in [(1.013,-1),(-11.14,1)]:
  for j in range(6):
   yy=-42.305-j*3.69
   z=elev(sideX,yy)+.149
   pt,block,plane,sign,rail,blade=locate(sideX,yy,-pi*.5*sgn,z)
   block('BlueBlack' if sgn<0 else 'Satin',0,.064,-.31,3.674,.146,4.237)
   if (sgn<0 and j in (0,1,2,5)) or (sgn>0 and j in (3,4)):
    u,v,U,V=uv(3 if sgn<0 else 4)
    plane('Office' if sgn>0 else 'Shop',0,.15,.083,3.54,2.794,(u,v+.084,U,V))
    plane('ShopGlass',0,.163,.092,3.54,2.798)
    for v in [-1.775,-.591,.591,1.775]:block('Frame',v,.162,0,.052,.096,2.992)
    key=('cinema' if j==5 else 'cgv') if sgn<0 else ('bank' if j==3 else 'bank2')
    block('Frame',0,.15,2.929,3.625,.274,.898)
    if j in (3,5) or sgn>0:sign(key,0,.302,3.017,3.436 if j!=4 else 1.062,.736)
    block('LED',0,.283,2.897,3.423,.05,.014)
    if j%2:light(*pt(0,.713,2.775),49,'ffe6ce',.469,5)
   else:
    for n in range(3):
     t=(n-1)*1.212
     block('SpandrelPale' if sgn>0 else 'Steel',t,.158,-.277,1.194,.057,3.881)
     if j<=2 and n==1 and j!=1:
      sign('poster',t,.249,.564,1.018,2.049)
     if j>=3:
      for m in range(25):block('AlumMat',t,.21,.562+.082*m,1.107,.072,.041)
   block('Frame',0,.338,3.759,3.698,.723,.091)
   if sgn<0 and j==1:blade('ad',1.32,.314,3.741,1.309,3.156)
   if sgn>0 and j==3:blade('fine',-1.45,.283,3.42,.966,2.493)
   if sgn>0 and j==4:blade('bank',1.68,.29,4.865,2.468,.707)
   if sgn<0 and j==4:blade('cinema',.08,.451,4.514,2.253,.742)
  end_mesh('DonggyoStores_'+('Mall' if sgn<0 else 'Bank'))
 # Roadside warning cones match the small pink markers outside the dining room.
 group='CrossStreet'
 for x in [-16.26,-18.97,-21.737]:
  y=-76.504;z=elev(x,y)+.016
  rod('RoseCone',(x,y,z),(x,y,z+.099),.235,12,.19)
  rod('RoseCone',(x,y,z+.095),(x,y,z+.679),.186,12,.045)
  rod('RoseCone',(x,y-.05,z+.779),(x,y+.05,z+.779),.196,18)
  rod('White',(x,y-.059,z+.779),(x,y+.059,z+.779),.146,18)
  rod('Red',(x,y-.061,z+.779),(x,y+.061,z+.779),.104,18)
 for Y in [-42.8,-53.91,-65.47,-82.14,-92.2]:
  for s in [-1,1]:
   X=-5.51-.0092*(Y+73.81)+s*2.594
   z=elev(X,Y)
   box('Frame',X,Y,z-.041,.362,.659,.078)
   for t in range(11):box('Satin',X,Y-.29+t*.057,z+.038,.349,.021,.007)
 for x,y in [(-6.146,-47.25),(-5.85,-74.62),(-6.45,-89.077)]:
  z=elev(x,y)
  for i,r in enumerate([.367,.332,.319,.291,.263,.228,.199]):
   rod('Steel' if i%2 else 'Paint',(x,y,z-.043),(x,y,z+.025+i*.002),r,32)
  for i in range(-3,4):box('Steel',x,y+i*.042,z+.038,.257,.016,.004)
 end_mesh('CrossStreet_Ironwork')
 # Use the triangulated asphalt for each line, including the chamfer.
 for p,w,one,name in lanes:
  if name not in ('양화로','동교로','월드컵북로2길') or w!=6:continue
  for dist in [-2.714,2.714]:
   track=p.offset_curve(dist).intersection(sh.box(-43,-109,27,-37.33))
   if name=='월드컵북로2길':
    track=track.difference(sh.box(-8.237,-74.,-2.793,-70.15)).difference(sh.box(-12.11,-77.48,-2.793,-74.))
   else:
    track=track.difference(sh.box(-22,-76.486,2,-71.062)).difference(sh.box(-19,-80.403,-6.3,-76.12))
   for seg in sh.get_parts(track):
    if seg.geom_type!='LineString':continue
    for A,B in zip(seg.coords,list(seg.coords)[1:]):
     if math.dist(A,B)>.009:pavement.line('LaneYellow',*A,*B,.119)
 pavement.line('LaneYellow',-12.119,-76.517,-8.186,-80.43,.119)
 end_mesh('CrossStreet_Paint')
 for yy in [-46.48,-55.88,-65.52]:
  xx=-10.379
  pt,block,plane,sign,rail,blade=locate(xx,yy,-1.02,elev(xx,yy)+.149)
  block('Frame',0,0,.01,.585,.461,.081)
  for s in [-1,1]:rail('Steel',(.22*s,.139,.02),(.22*s,-.022,1.318),.017)
  sign('no',0,.124,.149,.477,1.061,'Lattice25')
 for yy in [-51.66,-60.82]:
  curb_bike(-10.409,yy,-1.578)
 end_mesh('CrossStreet_Cycles')
 # Ducts and condenser fan housings at the service end of the mall.
 for j in range(3):
  x=.944
  y=-58.66-1.081*j
  pt,block,plane,sign,rail,blade=locate(x,y,pi*.5,elev(x,y)+.16)
  block('Bumper',0,.287,.23,.938,.442,.672)
  block('Steel',0,.275,.17,.953,.435,.069)
  rail('Frame',(-.117,.51,.568),(-.117,.519,.568),.287,20)
  for i in range(-8,9):
   r=sqrt(.277**2-(i*.032)**2)
   rail('AlumMat',(-.117-r,.523,.568+.032*i),(-.117+r,.523,.568+.032*i),.007,5)
  for i in range(4):block('Frame',.318,.512,.403+.079*i,.162,.009,.019)
  for t in [-.429,.429]:block('Steel',t,.192,0,.064,.439,.185)
 end_mesh('CrossStreet_Condensers')
 # Cable droop in spans between concrete posts, including service branches.
 group='ServicePoles'
 nodes=[(-9.39,-39.21),(-9.085,-56.72),(-13.63,-69.73),(-9.245,-83.211),(-9.148,-99.73),(-9.11,-116.04),(-32.55,-69.884),(13.77,-69.842)]
 def wire(A,B,r,sag):
  last=A
  for i in range(1,11):
   t=i/10
   p=tuple(a+(b-a)*t for a,b in zip(A,B))
   p=(*p[:2],p[2]-4*sag*t*(1-t))
   rod('Flex',last,p,r,5)
   last=p
 for j,(x,y) in enumerate(nodes):
  z=elev(x,y)+.144
  rod('PostGrey',(x,y,z-.24),(x,y,z+9.784),.181,12,.124)
  for h in [.098,1.653,2.416,5.51,6.43,6.885,7.629,9.285]:
   rod('Steel',(x,y,z+h),(x,y,z+h+.069),.182 if h<3 else .161,12)
  for k in range(14):
   rod('Yellow' if k%2 else 'Frame',(x,y,z+.129+k*.099),(x,y,z+.228+k*.099),.185,12)
  for h in (6.522,9.379):
   box('Steel',x,y,z+h,1.755,.098,.071)
   for t in [-.73,-.36,.36,.73]:
    rod('Stone',(x+t,y,z+h),(x+t,y,z+h+.255),.055,8)
    for m in [.057,.114,.171]:rod('LightStone',(x+t,y,z+h+m),(x+t,y,z+h+m+.027),.093,8)
  if j in (1,3,6):
   for t in [-.48,.48]:
    box('Steel',x+t,y,z+7.13,.691,.411,.113)
    rod('Bumper',(x+t,y,z+7.193),(x+t,y,z+8.31),.284,14)
    rod('Steel',(x+t,y,z+8.31),(x+t,y,z+8.378),.308,14)
    wire((x+t,y,z+8.364),(x+t*1.29,y,z+9.582),.025,.34)
  if j in (0,2,4,6,7):
   rod('Steel',(x,y,z+5.834),(x+1.501,y,z+6.192),.048)
   box('Frame',x+1.587,y,z+6.133,.792,.366,.145)
   box('MilkBulb',x+1.607,y,z+6.103,.627,.296,.032)
   light(x+1.587,y,z+5.912,331,'ffe6be',.286,10.)
  if j==2:
   pt,block,plane,sign,rail,blade=locate(x,y,0,z)
   sign('addr',1.06,.221,3.656,2.177,.657,'Lattice25')
  if j in (0,1,4):wire((x,y,z+5.77),(-11.24,y+1.78,z+5.631),.018,.41)
  end_mesh('ServicePoles_Post%d'%j)
 for i,j in [(0,1),(1,2),(2,3),(3,4),(4,5),(6,2),(2,7)]:
  x,y=nodes[i];u,v=nodes[j]
  for k,(t,h) in enumerate([(-.73,9.62),(-.36,9.62),(.36,9.62),(.73,9.62),(-.36,6.752),(.36,6.752),(.085,5.611),(-.13,5.636)]):
   wire((x+t,y,elev(x,y)+.144+h),(u+t,v,elev(u,v)+.144+h),.013 if k<4 else .026,.183+.056*k+.186*(i%2))
  end_mesh('ServicePoles_Wire%d_%d'%(i,j))
corner_district()
