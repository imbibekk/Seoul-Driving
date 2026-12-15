"""Metric street builder shared by the UE editor importer and Cycles."""
from pathlib import Path
import math, random, json,struct,collections
from math import sqrt,sin,cos,pi,hypot
import shapely as sh, numpy as np, mapbox_earcut as cut
from signs import tiles
from cameras import camera_set
root=Path(__file__).resolve().parents[1]
out=root/'Reference'
osm=json.loads((out/'hongdae.json').read_text())
grade=json.loads((out/'grade.json').read_text())
def elev(x,y):
 i=max(0,min(599.999,300+x*.5));j=max(0,min(499.999,250+y*.5));a=int(i);b=int(j);u=i-a;v=j-b
 return (grade[b][a]*(1-u)+grade[b][a+1]*u)*(1-v)+(grade[b+1][a]*(1-u)+grade[b+1][a+1]*u)*v
def local(p):
 x,z=p[0]+51.09,p[1]+59.90
 return (.730*x-.683*z,.683*x+.730*z)
rng=random.Random(33);choose=rng.choice
mats={}
def mat(name,col,rough=.5,metal=0,glow=0,tex=None,pbr=None):
 mats[name]=dict(color=col,rough=rough,metal=metal,glow=glow,tex=tex,pbr=pbr)
mat('Asphalt','93949b',.205,0,0,'worn_asphalt_Diffuse.jpg','worn_asphalt')
mat('Pavers','d3d1cc',.39,0,0,'square_concrete_pavers_Diffuse.jpg','square_concrete_pavers')
mat('RedRoad','ea493e',.31,0,0,'square_concrete_pavers_Diffuse.jpg','square_concrete_pavers')
mat('Letters','ffffff',.33,.04,.99,'lettering.png')
mat('Poster','ffffff',.44,0,.12,'lettering.png')
mat('Shop','ffffff',.27,.02,.92,'shops.png')
mat('Facade','c6c8cb',.49,.08,.055,'upper.png')
mat('Mural','ffffff',.61,0,.08,'mural.png')
mat('Silver','b5bbc1',.235,.87);mat('Steel','41464b',.32,.73)
mat('Rubber','121516',.69);mat('Frame','212528',.31,.61)
mat('Glass','274152',.109,.58);mat('Bronze','564333',.18,.58)
mat('Pane','1f2a31',.078,.51);mat('Dark','282626',.63);mat('White','ece8df',.47)
mat('Stone','978f88',.59);mat('LightStone','c5c1ba',.65);mat('Brick','77554d',.68)
mat('Yellow','f1b525',.41);mat('Stripe','e5e2ca',.5);mat('Blue','164378',.24,.34)
mat('Taxi','e77126',.21,.28);mat('Paint','424950',.16,.67);mat('Red','b41e26',.32,.27)
mat('Lamp','ffe9bf',.2,0,10);mat('LED','eeffff',.22,0,6);mat('Rear','ff2310',.2,0,6);mat('Go','20f594',.18,0,4)
mat('Room','ffe1bd',.26,.13,.64,'upper.png');mat('Office','c7d3ea',.23,.21,.39,'upper.png')
mat('Leaf','2e4c26',.8);mat('Leaf2','637334',.76);mat('Wood','47362a',.78)
meshes=collections.defaultdict(lambda:collections.defaultdict(bytearray))
zones={};lights=[];objects=[];group='Street'
def tri(m,a,b,c,uv):
 # One packed triangle, positions in metres and top-left texture coordinates.
 meshes[group][m].extend(struct.pack('<15f',*a,*uv[0],*b,*uv[1],*c,*uv[2]))
def quad(m,a,b,c,d,t=(0,0,1,1),uv=None):
 if uv is None:
  u,v,U,V=t;uv=[(U,V),(u,V),(u,v),(U,v)]
 tri(m,a,b,c,uv);tri(m,a,c,d,[uv[0],uv[2],uv[3]])
def wall(m,a,b,z,Z,t=(0,0,1,1)):
 quad(m,(*a,z),(*b,z),(*b,Z),(*a,Z),t)
def box(m,x,y,z,w,d,h,ang=0):
 ax,ay=cos(ang)*w*.5,sin(ang)*w*.5;bx,by=-sin(ang)*d*.5,cos(ang)*d*.5
 p=[(x+i*ax+j*bx,y+i*ay+j*by) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
 for a,b in zip(p,p[1:]+p[:1]):wall(m,a,b,z,z+h)
 quad(m,*[(*a,z+h) for a in p]);quad(m,*[(*a,z) for a in p[::-1]])
def rod(m,a,b,r,n=10,r2=None):
 ax,ay,az=a;bx,by,bz=b;dx,dy,dz=bx-ax,by-ay,bz-az;l=hypot(dx,dy,dz)
 if l<.0001:return
 t=hypot(dx,dy)
 u=(-dy/t,dx/t,0) if t else (1,0,0)
 v=(-dz*u[1]/l,dz*u[0]/l,(dx*u[1]-dy*u[0])/l)
 def pt(p,i,r):
  q=i*2*pi/n
  return tuple(p[j]+r*(cos(q)*u[j]+sin(q)*v[j]) for j in range(3))
 for i in range(n):
  c,d,e,f=pt(a,i,r),pt(a,i+1,r),pt(b,i+1,r2 or r),pt(b,i,r2 or r)
  quad(m,c,d,e,f)
  tri(m,b,f,e,[(0,0),(0,1),(1,0)]);tri(m,a,d,c,[(0,0),(0,1),(1,0)])
def polys(g):
 if g.geom_type=='Polygon':yield g
 elif hasattr(g,'geoms'):
  for p in g.geoms:yield from polys(p)
def surface(m,g,z=0,scale=3,flat=None):
 for p in polys(g):
  if p.area<.00001:continue
  rings=[list(r.coords)[:-1] for r in [p.exterior,*p.interiors]]
  xy=np.array(sum(rings,[]),dtype=np.float64)
  ends=np.cumsum([len(q) for q in rings],dtype=np.uint32)
  for ids in cut.triangulate_float64(xy,ends).reshape((-1,3)):
   pts=[(x,y,(elev(x,y) if flat is None else flat)+z) for x,y in xy[ids]]
   tri(m,*pts,[(x/scale,y/scale) for x,y,_ in pts])
def ribbon(m,x1,y1,x2,y2,w,z=.012):
 l=hypot(x2-x1,y2-y1)
 if l<.001:return
 a=-(y2-y1)*w*.5/l;b=(x2-x1)*w*.5/l
 def point(x,y,k):return (x+k*a,y+k*b,elev(x+k*a,y+k*b)+z)
 quad(m,point(x1,y1,-1),point(x2,y2,-1),point(x2,y2,1),point(x1,y1,1))
def panel(name,a,b,z,h,lit=True):wall('Letters' if lit else 'Poster',a,b,z,z+h,tiles[name])
def light(x,y,z,power,color='ffddb5',radius=.4,reach=9):lights.append([x,y,z,power,color,radius,reach])
def uv(i):
 x=i%3;y=i//3;return (x/3+.005,y/3+.006,(x+1)/3-.005,(y+1)/3-.006)
def write():
 manifest={'bus_parts':bus_parts,'topline':topline,'tower_heights':tower_heights,'plantings':plantings,'crosswalks':crosswalks,'outfits':outfits,'wear':wear,'reviewPlayer':['CarPaint',-51,-6,elev(-51,-6)+.011,0],'cameras':camera_set(grade),'platforms':platforms,'materials':mats,'groups':{},'lights':lights,'objects':objects}
 engine={}
 with open(out/'Hongdae.bin','wb') as f:
  for name,items in meshes.items():
   parts=[]
   for k,b in sorted(items.items()):
    assert k in mats and len(b)%60==0
    packet=np.frombuffer(b,dtype='<f4').reshape(-1,3,5)
    xyz=packet[:,:,:3]
    areas=np.linalg.norm(np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0]),axis=1)
    valid=areas>1.e-7
    if name.startswith('Ground_'):
     valid&=np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0])[:,2]>0
    b=packet[valid].tobytes()
    if not b:continue
    offset=f.tell()
    parts.append([k,offset,len(b)//60]);f.write(b)
    if name in engine_cuts:
     start=0
     for child,boundaries in engine_cuts[name]:
      stop=int(valid[:boundaries.get(k,0)].sum())
      if stop>start:engine.setdefault(child,[]).append([k,offset+60*start,stop-start])
      start=stop
     assert start==len(b)//60,(name,k)
    else:engine.setdefault(name,[]).append(parts[-1])
   manifest['groups'][name]=parts
 (out/'Engine.json').write_text(json.dumps({'groups':engine},indent=1))
 (out/'scene.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=1))
 print('Packed',len(meshes),'meshes,',(out/'Hongdae.bin').stat().st_size//60,'triangles,',len(lights),'lights')
# Separate physical sidewalks and lanes. Remove the stair opening from the pavement.
clip=sh.box(-360,-255,345,415)
links=[];paths=[];lanes=[]
for pts,w,n,one,id,kind,bridge in osm['roads']:
 p=sh.LineString([local(q) for q in pts])
 if not p.intersects(clip):continue
 if kind in ['path','footway','cycleway','pedestrian']:paths.append(p);continue
 if id==172022929:continue
 if n=='양화로' and kind=='residential' and p.length<23:continue
 if kind=='busway':continue
 if kind=='primary' and n=='양화로':w=13.1
 links.append(p.buffer(w*.5,quad_segs=3));lanes.append((p,w,one,n))
# The mapped residential way shares space with the pedestrian square.
# Bring the overlapping area to one grade for pedestrians and service traffic.
main=sh.box(-360,-28.35,345,-.9)
# At Exit 9 the parallel carriageways and central bus lanes form one surface.
asphalt=sh.union_all(links+[main]).intersection(clip).simplify(.07)
# Chamfer the curb where both street fronts meet.
asphalt=asphalt.union(sh.Polygon([(-8.283,-76.541),(-12.55,-76.541),(-8.283,-80.854)]))
asphalt=asphalt.difference(sh.box(.15,86.9,71,103.6))
X8,Y8=local(next(q for q in osm['exits'] if q[2]==8 and abs(q[0]-55)<2))
hole=sh.box(-.15,.23,11.7,4.37).union(sh.box(X8-11.32,Y8-1.82,X8+.04,Y8+1.82))
# Only recess the internal well behind the property line, leaving the OSM exit point intact.
hole=hole.union(sh.box(20,-48,25,-40.65))
# The glass balustrade encloses a tall, open display court.
hole=hole.union(sh.box(-19.16,-49.05,-14.11,-44.02))
red=sh.Polygon([(-10.73,8.2),(-3.5,8.2),(-3.84,54),(-10.81,54)]).difference(asphalt)
# The contiguous red finish follows the actual pedestrian square way.
rr=sh.LineString([local(q) for q in next(o[0] for o in osm['roads'] if o[4]==1275790934)[:5]])
plaza=rr.buffer(3.21,quad_segs=6).intersection(sh.box(-3,88,71,105))
paint=plaza.union(sh.LineString([(-7.03,55.88),(-2.84,90.36),(-3.37,100.8),(-19,112)]).buffer(3.22))
streetRed=paint.intersection(asphalt);roadblack=asphalt.difference(paint)
red=red.union(plaza.difference(asphalt))
exec((root/'Tools/shopping.py').read_text())
from weather import generate
generate(root/'Content/Seoul/Data')
for key,scale in [('Pavers',3.2),('RedRoad',3.2),('Asphalt',5.),('R2',4.)]:
 mats[key]['weather']=dict(tex='Pavement_Masks.png',scale=scale/19.2)

pave=clip.difference(sh.union_all([asphalt,hole,red]))
for i in range(-45,44):
 for j in range(-32,52):
  x=i*8;y=j*8;c=sh.box(x,y,x+8,y+8)
  group='Ground_%d_%d'%((i+45)//12,(j+32)//12)
  for m,shape,h,size in [('Pavers',pave,.152,3.2),('RedRoad',red,.152,3.2),('Asphalt',roadblack,0,5),('R2',streetRed,0,4)]:
   if sh.intersects(c,shape):surface(m,c.intersection(shape),h,size)
group='Curb'
for poly in polys(asphalt):
 for ring in [poly.exterior,*poly.interiors]:
  r=ring.segmentize(3)
  for a,b in zip(r.coords,list(r.coords)[1:]):
   if hypot(a[0]-b[0],a[1]-b[1])<.002:continue
   A,B=elev(*a),elev(*b)
   quad('Stone',(*a,A-.08),(*b,B-.08),(*b,B+.156),(*a,A+.156))
   ribbon('LightStone',*a,*b,.29,.16)
exec((root/'Tools/boulevard.py').read_text())
group='Curb'
for p,w,one,name in lanes:
 if name=='양화로' or w<5.5:continue
 for a,b in zip(p.coords,list(p.coords)[1:]):
  if not clip.contains(sh.Point(a)) or -30<a[1]<0:continue
  if w>=7 and abs(a[1]-b[1])<80:ribbon('Stripe' if one else 'Yellow',*a,*b,.12,.033)
# Landmark geometry. Floor count and heights from tags on the corresponding ways.
heights={int(key):h for key,h in json.loads((out/'heights.json').read_text())['metres'].items()}
hotel_plans={}
tower_heights={}
# A five-level retail block in the original scene has no OSM height tag.
art_height={691166539:24,299767125:13.35}
logos={298530907:['1','14','1'],299767126:['2'],691166531:['7'],691166536:['5','6'],691173601:['4','3']}
for p,l,i,k in osm['buildings']:
 a=sh.Polygon([local(q) for q in p])
 if not a.intersects(clip) or a.area<6 or i==612473487:continue
 a=sh.orient_polygons(a.simplify(.12).buffer(0))
 if a.geom_type!='Polygon':continue
 x,y=a.centroid.coords[0];dist=hypot(x,y);rng.seed(i)
 group='Block_%d_%d'%(int((x+405)//74),int((y+330)//74))
 base=elev(x,y)+.14
 n=l or (6 if i==691173601 else rng.randint(2,5));height=heights.get(i,art_height.get(i,n*3.34+1.2))
 if i==842095634:
  # Public building register for Donggyo-dong 162-6. OSM supplied the footprint.
  assert n==8 and len(a.exterior.coords)==7
  topline={'way':i,'base':base,'height':32.45,'floors':7,'outline':list(a.exterior.coords)[:-1]}
  continue
 if i in heights:tower_heights[i]=[base,height]
 if i in (842095635,842095637,612473483,298530915):
  hotel_plans[i]=a
  continue
 roof=base+height;upper=(height-4.35)/max(1,n-1)
 detail=dist<102;near=dist<55 or i in heights
 glass=i in [691166536,1467292578,691166531] or (i not in heights and n>8)
 siding=choose(['LightStone','Stone','Brick','Dark']) if not glass else 'Steel'
 if i==298530907:siding='LightStone'
 surface('Stone',a,flat=roof)
 for A,B in zip(a.exterior.coords,list(a.exterior.coords)[1:]):
  dx=B[0]-A[0];dy=B[1]-A[1];L=hypot(dx,dy)
  if L<.05:continue
  u=dx/L;v=dy/L;ang=math.atan2(v,u)
  def at(t,d=0):return A[0]+u*t+v*d,A[1]+v*t-u*d
  def trim(m,t,d,h,w,depth,H):box(m,*at(t,d),base+h,w,depth,H,ang)
  def face(m,t,T,d,h,H,rect=(0,0,1,1)):wall(m,at(t,d),at(T,d),base+h,base+H,rect)
  if i==690857948 and (u<-.64 or v>.8):
   # The street corner has transparent doors. Keep its room open behind the glass.
   face(siding,0,L,0,2.831,height)
   continue
  front=(y>0 and u>.8) or (y<0 and u<-.8)
  visible=detail and ((A[0]*(-v)+A[1]*u)>-8 or front)
  if i==299767126 and (u>.8 or v>.8):continue
  if i==299767125 and v>.8:continue
  if L>3.01 and mall_side(i,u,v):
   keepgroup=group;group='Frontage_'+str(i)
   facade(i,L,base,height,n,at,trim,face)
   group=keepgroup
   continue
  if i==298530907 and front:
   # Keep the measured roof and upper storeys. Build the retail podium separately.
   face(siding,0,L,0,12.3088,height)
   for floor in range(3,n):
    h=4.35+(floor-1)*upper
    for j in range(12):
     s=L*j/12; w=L/12
     for q in range(3):
      lft=s+w*q/3
      lit=(floor*29+j*19+q*3)%23
      face('Office' if lit==3 else 'Room' if lit in [5,9] else 'Glass' if lit%2 else 'Pane',lft+.026,lft+w/3-.026,.034,h+.09,h+upper-.34,uv(6 if lit!=3 else 4))
      trim('Steel',lft,.057,h,.045,.089,upper)
   continue
  if i==691173601 and front and L>15:
   face(siding,0,L,0,5.11,height)
   continue
  if i==691166536 and front and L>20:
   # The recessed retail floor and entrance replace the generic street wall.
   face(siding,0,L,0,4.46,height)
   continue
  face(siding,0,L,0,-3,height)
  if i==691166536 and abs(v)>.8 and L>8:continue
  if (i==691173601 and (front or v>.8)) or L<1.6 or (i==691166536 and front) or (i==358994146 and L>10 and (front or v>.8)):continue
  bays=max(1,round(L/5.6));w=L/bays
  shop=choose([0,1,2,3,5,7,8,4]);style=choose([1,4,7] if glass else [0,2,3,5,8])
  for j in range(bays):
   s=j*w;t=s+w;c=s+w/2
   img=(shop+j)%9
   if i==298530907:img=[2,2,1,3,7,0,3,3,3,1,4][j%11]
   u0,v0,u1,v1=uv(img)
   left=at(s+.044,.02);right=at(t-.044,.02)
   zz=elev(*left)+.12;ZZ=elev(*right)+.12
   quad('Shop',(*left,zz),(*right,ZZ),(*right,base+4.18),(*left,base+4.18),(u0,v0,u1,v1))
   if visible:
    trim('Steel',s,.095,-2,.155,.23,6.34);trim('Frame',c,.086,-2,.055,.14,5.1)
    trim('Silver',c,.075,3.14,w,.17,.085)
    trim('Frame',c,.26,4.15,w,.62,.22)
    if near:
     trim('LED',c,.42,4.087,w*.92,.05,.036)
     if front:light(*at(c,.93),base+3.3,58,'ffdbb0',.65,6)
    if front and i in logos and (j==0 or i==298530907 or j==2):
     label=logos[i][j%len(logos[i])] if j<3 else str(8+j%8)
     trim('Dark',c,.175,3.04,w-.09,.29,1.16)
     face('Letters',s+.07,t-.07,.328,3.08,4.14,tiles[label])
   if visible and near and L>8 and j in [0,bays-1] and i!=298530907:
    trim('Frame',s+.15,.87,4.7,.24,1.68,4.2)
    for h in [-.13,.13]:
     a1=at(s+.15+h,.1);b1=at(s+.15+h,1.68)
     if h>0:a1,b1=b1,a1
     panel('v'+str((j+i)%8),a1,b1,base+4.75,4.1)
   for floor in range(1,n):
    h=4.35+(floor-1)*upper
    if visible and near:
     if floor<=2 and front and i in logos and floor==1 and i!=298530907:
      face('Facade',s+.05,t-.05,.041,h+.14,h+upper-.17,uv(4))
      if j%3==0:face('Letters',s+.05,t-.05,.063,h+.23,h+1.5,tiles[logos[i][-1]])
     elif glass or i==298530907:
      for q in range(3):
       a1=s+w*q/3;b1=a1+w/3
       c1=choose(['Pane','Glass','Pane','Glass','Bronze','Glass','Office','Room'] if glass else ['Glass','Pane','Bronze','Pane','Pane','Room','Glass'])
       interior=uv(6 if c1=='Room' else 4)
       xa,ya,xb,yb=interior
       face(c1,a1+.028,b1-.028,.034,h+.12,h+upper-(.18 if glass else 1.06),(xa+q*.099,ya+.082,xa+(q+1)*.099,yb-.06))
       if floor<6:trim('Frame',a1,.065,h,.062,.12,upper)
      trim('Silver' if glass else 'Stone',c,.09,h,w,.2,.115)
     else:face('Facade',s,t,.02,h,h+upper,uv(style))
    else:face('Facade',s,t,.02,h,h+upper,uv(style))
  if visible:
   trim('Steel',L*.5,.04,height-.24,L,.5,.25)
   if i==298530907 and front:
    face('Letters',.2,8.6,.15,5.06,7.12,tiles['0'])
    trim('Frame',L*.5,.21,9,L,.55,.24)
    for j in range(0,bays+1):trim('LightStone',w*j,.19,4.3,.31,.44,height-4.3)
 if a.area>110:box('Stone',x,y,roof,5,4,2.1)
exec((root/'Tools/exit9.py').read_text())
exec((root/'Tools/landmarks.py').read_text())
exec((root/'Tools/palace.py').read_text())
exec((root/'Tools/opposite.py').read_text())
exec((root/'Tools/hotels.py').read_text())

# Curved streetlights and boulevard furniture
group='Street'
for sign,y in [(1,-.43),(-1,-28.94)]:
 for x in range(-300,324,24):
  z=elev(x,y)+.15
  rod('Steel',(x,y,z),(x,y,z+8.7),.119,12,.063)
  rod('Frame',(x,y,z),(x,y,z+.64),.179,12,.146)
  rod('Silver',(x,y,z+.64),(x,y,z+.73),.15)
  rod('Steel',(x,y,z+8.06),(x,y-sign*1.32,z+8.71),.056)
  rod('Steel',(x,y,z+8.67),(x,y-sign*2.78,z+8.9),.074)
  box('Steel',x,y-sign*2.8,z+8.82,.46,1.22,.142)
  box('Lamp',x,y-sign*2.8,z+8.79,.364,1.08,.037)
  if abs(x)<105:light(x,y-sign*2.8,z+8.4,325,'ffdeb0',.33,15)
for x in range(-58,82,3):
 if -1<=x<=12:continue
 y=-.355;z=elev(x,y)+.14
 rod('Frame',(x,y,z),(x,y,z+.86),.082,12,.067)
 for h in [.57,.71]:rod('Silver',(x,y,z+h),(x,y,z+h+.066),.079)
exec((root/'Tools/gantry.py').read_text())
# Simplified moving car and city bus meshes, all pivots at pavement level.
exec((root/'Tools/mint_meshes.py').read_text())
exec((root/'Tools/transit.py').read_text())
exec((root/'Tools/street.py').read_text())
exec((root/'Tools/paint.py').read_text())
exec((root/'Tools/redroad.py').read_text())
group='Bikes151'
curb_bike(-19.03,-30.662,-.25)
curb_bike(-16.906,-30.968,2.695)
for j in range(4):
 x=-20.499+1.61*j
 for a in [-.411,.411]:
  z=elev(x+a,-30.152)+.15
  rod('Steel',(x+a,-30.152,z-.03),(x+a,-30.152,z+.773),.026)
  rod('Aluminium',(x+a,-30.152,z),(x+a,-30.152,z+.035),.077)
 rod('Steel',(x-.411,-30.152,z+.764),(x+.411,-30.152,z+.764),.026)
 rod('Satin',(x-.411,-30.152,z+.414),(x+.411,-30.152,z+.414),.017)
exec((root/'Tools/corner25.py').read_text())
exec((root/'Tools/tower152.py').read_text())
exec((root/'Tools/topline.py').read_text())
import footpaths
walkLanes,anchors=footpaths.create(root,meshes,objects,elev,asphalt,pavement)
exec((root/'Tools/planting.py').read_text())
exec((root/'Tools/litter.py').read_text())
for x,y,name,yaw in [(-32,-6,'CarPaint',0),(22,-6,'CarWhite',0),(61,-2.7,'CarTaxi',0),(31,-21.94,'CarWhite',180),(18,-12.73,'Bus',0),(-23,-22.58,'CarTaxi',180),(-4,-25.54,'CarPaint',180),(-15,-2.7,'CarWhite',0),(platforms[1][0]+4.56,-16.08,'Bus',180),(-175,-22.58,'CarPaint',180),
 (6,-2.7,'CarTaxi',0),(49,-6,'CarPaint',0),(-187,-2.7,'CarWhite',0),(-158,-6,'CarTaxi',0),
 (107,-26.06,'CarWhite',180),(8,-22.58,'CarPaint',180),(-76,-25.92,'CarWhite',180),
 (-114,-2.7,'CarPaint',0),(194,-22.58,'CarWhite',180),(-137,-26.06,'CarTaxi',180)]:
 objects.append([name,x,y,elev(x,y)+.011,yaw])
from registration import plates
plates(mats,objects,mat,root/'Content/Seoul/Data')
from outfits import build as make_outfits
outfits=make_outfits(root,meshes,objects,mats)
from wear import build as make_gear
wear=make_gear(root,meshes,objects,mats,outfits,anchors)
group='Exit9_LightStrip'
# Reflected light beside the wayfinding map and the station eaves.
light(*guide(.14,.335),1.942,5.1,'deedff',.501,2.31)
for x in (.83,4.11,7.39,10.67):
 box('Enamel',x,4.786,3.369,3.18,.104,.027)
 box('LED',x,4.786,3.358,3.124,.073,.011)
 light(x,4.792,3.028,19.5,'f4f9ff',.337,3.96)
write()
# Runtime table for long respawns. The physics traces resolve the final surface.
dst=root/'Content/StreetData';dst.mkdir(exist_ok=True)
(dst/'bus.csv').write_text(''.join(','.join(map(str,q))+'\n' for q in bus_parts))
np.asarray(grade,dtype='<f4').tofile(dst/'grade.bin')
with (dst/'edges.csv').open('w') as f:
 for path,w,one,n in lanes:
  for a,b in zip(path.coords,list(path.coords)[1:]):
   for p in sh.get_parts(sh.LineString([a,b]).intersection(clip)):
    if p.length>.01:
     f.write(','.join(f'{v:.3f}' for pt in p.coords for v in pt)+'\n')
with (dst/'traffic.csv').open('w') as f:
 for name,x,y,z,yaw in objects:
  if name.startswith(('Car','Bus')):
   dock=platforms[1 if yaw else 0][0] if name=='Bus' else 0
   f.write(f'{name},{x},{y},{(-1 if yaw else 1)*(7.4 if name=="Bus" else 9.1)},{dock}\n')
exec((root/'Tools/navigation.py').read_text())
