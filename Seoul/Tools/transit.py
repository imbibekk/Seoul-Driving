"""Local bus geometry, median islands and stop furniture. No live schedules."""
mat('BusPaint','225bab',.27,.33)
mat('BusLight','b7d9d5',.21,.46,.31)
mat('Seat','303b56',.78)
mat('Board','ffffff',.44,.03,.5,'transit.png')
mat('Destination','ffffff',.25,0,3.18,'transit.png')
exec((root/'Tools/coach271.py').read_text())
# Set the outer tip near the crossing and shift the opposite stop laterally
# off the mapped centerline to fit the vehicle envelope.
platforms=[]
for delta in [1,-1]:
 sx,sy,stop,routes,shelter=next((*local(q),*q[2:]) for q in osm['stops'] if q[2]=='홍대입구역' and abs(local(q)[0]-(93 if delta>0 else 200))<2)
 assert shelter and '271' in routes
 group='HongdaePlatform'+('East' if delta>0 else 'West')
 y=-9.61 if delta>0 else -19.20
 x0=85 if delta>0 else 170
 x1=160 if delta>0 else 214
 platforms.append([sx,sy,x0,x1,y,delta])
 for i in range(x0,x1):
  slab=sh.box(i,y-1.385,i+1,y+1.385)
  surface('Pavers',slab,.209,3.12)
  for side in [-1,1]:
   yy=y+side*1.385
   ribbon('LightStone',i,yy,i+1,yy,.191,.215)
   a=elev(i,yy);b=elev(i+1,yy)
   pts=[(i,yy,a-.05),(i+1,yy,b-.05),(i+1,yy,b+.215),(i,yy,a+.215)]
   quad('Stone',*(pts if side<0 else pts[::-1]))
  yy=y-delta*1.101
  ribbon('Yellow',i,yy,i+1,yy,.23,.227)
 for x in [x0,x1]:
  z=elev(x,y)
  box('Granite',x,y,z-.108,.149,2.82,.339)
 yy=y+delta*1.195
 for i in range(x0,x1-1,2):
  a=elev(i,yy);b=elev(i+2,yy)
  rod('Frame',(i,yy,a+.2),(i,yy,a+1.319),.056,8)
  for h in [.452,1.113,1.287]:rod('Silver',(i,yy,a+h),(i+2,yy,b+h),.029,6)
  for j in range(1,6):
   x=i+j/6*2;z=elev(x,yy)
   rod('Steel',(x,yy,z+.445),(x,yy,z+1.143),.016,5)
 for n in [0,1]:
  x=sx+delta*(n*15.8+2.1);z=elev(x,y)+.208
  box('Frame',x,y,z+2.701,10.1,2.51,.177)
  box('Aluminium',x,y,z+2.871,10.21,2.53,.058)
  box('LED',x,y-.65*delta,z+2.656,9.7,.103,.066)
  for q in [-4.77,-1.61,1.61,4.77]:
   box('Steel',x+q,y+.805*delta,z-.243,.157,.191,3.04)
  for q in [-3.2,0,3.2]:
   box('Glass',x+q,y+.809*delta,z+.687,3.031,.04,1.658)
   box('Silver',x+q,y+.8*delta,z+1.397,3.15,.085,.06)
   box('Wood',x+q,y+.47*delta,z+.442,2.488,.461,.071)
   for side in [-.862,.862]:box('Steel',x+q+side,y+.47*delta,z-.141,.12,.27,.594)
  for side in [-1,1]:
   q=x+side*4.78
   box('Frame',q,y+.147*delta,z+.36,.108,1.254,2.211)
   mark('echo' if n==0 else 'posterB',(q+side*.06,y+.147*delta-side*.583),(q+side*.06,y+.147*delta+side*.583),z+.433,2.055,'Metro')
  mark('station0' if delta>0 else 'station1',(x-2.57*delta,y-1.268*delta),(x+2.57*delta,y-1.268*delta),z+2.231,.627,'Board')
  light(x,y-.239*delta,z+2.486,93,'d7f2ff',1.235,8)
  for j,k in enumerate([3,1,4,0]):
   xj=x+(j-1.5)*1.97+.55*n
   objects.append(['Local'+str((k+n*2+delta)%8),xj,y-.237,elev(xj,y-.237)+.217,-90*delta+rng.uniform(-33,33)])
 x=sx+delta*9.47;z=elev(x,y)+.17
 box('Frame',x,y,z,.145,.145,3.29)
 box('Blue',x,y,z+2.32,.207,1.33,1.24)
 mark('routes',(x-.114*delta,y+delta*.64),(x-.114*delta,y-delta*.64),z+2.367,1.125,'Board')
 mark('routes',(x+.114*delta,y-delta*.64),(x+.114*delta,y+delta*.64),z+2.367,1.125,'Board')
 for j in range(3):
  xx=x-delta*(3+j*.986)
  if delta<0 and j>0:xx-=.42
  objects.append(['Local'+str((j*3+delta)%8),xx,y-.775*delta,elev(xx,y-.775*delta)+.218,-90*delta+rng.uniform(-22,22)])
