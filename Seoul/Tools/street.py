# Continue distant sight lines using mapped buildings beyond the detailed blocks.
group='Skyline'
for p,l,i,k in osm['buildings']:
 a=sh.Polygon([local(q) for q in p]);x,y=a.centroid.coords[0]
 if a.intersects(clip) or abs(x)>1250 or abs(y)>min(530,abs(x)*.49) or a.area<55:continue
 rng.seed(i)
 h=(l or rng.randint(3,10))*3.48-2
 shell=choose(['Stone','Steel','Glass','LightStone','Brick'])
 for A,B in zip(a.exterior.coords,list(a.exterior.coords)[1:]):
  wall(shell,A,B,-22,h)
  if l>5:
   for j in range(1,l,2):wall('Office' if rng.random()<.12 else 'Pane',(A[0]-math.copysign(.06,x),A[1]),(B[0]-math.copysign(.06,x),B[1]),h-3.48*j,h-3.48*j+1.32,uv(4))
  if 346<x<565 and abs(y)<82 and B[1]<A[1] and math.dist(A,B)>2:
   width=math.dist(A,B);bays=max(1,int(width/3.4))
   def along(t):
    return (A[0]-0.158+(B[0]-A[0])*t,A[1]+(B[1]-A[1])*t)
   ground=elev(*A)
   for j in range(bays):
    wall('Shop',along((j+.04)/bays),along((j+.96)/bays),ground,ground+3.1,uv(j%8))
    for k in range(4,max(5,int(h-ground-2)),4):
     wall('Office' if rng.random()<.33 else 'Glass',along((j+.09)/bays),along((j+.91)/bays),ground+k,ground+k+2.36,uv(4))
exec((root/'Tools/horizon.py').read_text())
exec((root/'Tools/trees.py').read_text())
exec((root/'Tools/exit8.py').read_text())
# Details for the original Night Frames locations.
group='NightFrames'
for i,(node,w,H,view) in enumerate([(4927966778,7,4.35,(1.4,1.97)),(4927966777,5,3.2,(55,-38)),(4162320389,7.6,4.05,(46.44,335.44))]):
 if i==0:continue
 x,y=local(osm['sites'][str(node)]['point']);z=elev(x,y)+.17
 a,b=local(view);l=hypot(a-x,b-y);dx=(a-x)/l;dy=(b-y)/l
 def side(t,d=0):return (x+t*(-dy)+d*dx,y+t*dx+d*dy)
 for k in [-1,1]:
  p=side(k*w/2)
  rod('Frame',(*p,z-.5),(*p,z+H),.108)
  p=side(k*w/2,.12);rod('Rear' if i==0 else 'LED',(*p,z+.14),(*p,z+H),.026)
 rod('Frame',(*side(-w/2),z+H),(*side(w/2),z+H),.15)

 if i==1:
  wall('Dark',side(-w/2),side(w/2),z,z+H)
  # Portable outdoor stage with timber decking, PA, mic stand and stool.
  angle=math.atan2(dy,dx)
  def rig(t,d,h):return (*side(t,d),z+h)
  def block(m,t,d,h,W,D,H):box(m,*rig(t,d,h),D,W,H,angle)
  block('Frame',0,1.25,-.38,5.17,2.53,.479)
  for j in range(15):block('Wood',0,.088+j*.17,.098,5.21,.163,.052)
  block('Frame',0,2.548,-.08,5.22,.04,.221)
  block('Lamp',0,2.572,.065,4.99,.012,.014)
  for j in range(29):
   p=side(-2.3+j*.16,.06)
   rod('Rear' if j%4==1 else 'Lamp',(*p,z+.32),(*p,z+rng.uniform(.43,1.76)),.015,5)
  wall('ShopSign',side(-1.49,.11),side(1.49,.11),z+2.118,z+2.829,tiles['mall_live'])
  for s in [-1,1]:
   T=1.94*s
   for a in [0,2.094,4.188]:
    rod('Frame',rig(T,1.58,.49),rig(T+.36*cos(a),1.58+.36*sin(a),.153),.018)
   rod('Steel',rig(T,1.58,.15),rig(T,1.58,1.27),.023)
   block('Frame',T,1.58,1.15,.44,.33,.692)
   for h,r in [(1.389,.161),(1.706,.078)]:
    for j,m in enumerate(['Steel','Rubber','Dark','Charcoal']):
     rod(m,rig(T,1.737,h),rig(T,1.76+j*.012,h),r*[1,.94,.77,.31][j],24)
   block('Frame',T,2.091,.15,.636,.48,.422)
   block('Dark',T,2.34,.179,.579,.023,.351)
   block('Silver',T,2.356,.231,.094,.01,.049)
   rod('Lamp',rig(2.27*s,.38,3.18),rig(2.22*s,.45,3.021),.087)
   light(*side(s*1.67,1.41),z+2.78,73,'ffcc84',.22)
  for a in [0,2.094,4.188]:
   rod('Silver',rig(.33,1.81,.4),rig(.33+.34*cos(a),1.81+.34*sin(a),.157),.012)
   rod('Steel',rig(-.48+.18*cos(a),1.125+.18*sin(a),.87),rig(-.48+.257*cos(a),1.125+.257*sin(a),.155),.024)
  rod('Wood',rig(-.48,1.125,.836),rig(-.48,1.125,.901),.227,24)
  rod('Frame',rig(.33,1.81,.18),rig(.33,1.81,1.494),.016)
  rod('Silver',rig(.54,1.85,1.377),rig(-.26,1.64,1.773),.011)
  rod('Frame',rig(-.26,1.73,1.795),rig(-.26,1.53,1.76),.022,12,.031)
  rod('Silver',rig(-.26,1.547,1.76),rig(-.26,1.484,1.746),.041,12,.032)
  for j in range(24):
   def lead(n):return rig(.329+.066*n,1.81+.15*sin(n*.43),.162)
   rod('Rubber',lead(j),lead(j+1),.009,6)
 if i==2:wall('Mural',side(-w/2),side(w/2),z,z+H)
 light(*side(0,1.2),z+2.4,154,['ff2354','9425ff','ffdfae'][i],.51)
