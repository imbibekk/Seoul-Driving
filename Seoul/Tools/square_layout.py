"""Fit the square to Seoul map features. Generate offline mesh buffers in the map's east/south coordinate system."""
from pathlib import Path
import math,sys,random,struct,json
from shapely.geometry import Polygon,LineString,Point,box
import shapely as g
import numpy as np
import mapbox_earcut as ear
root=Path(__file__).resolve().parents[1];out=root/'Reference/Survey'
source=json.loads(Path(sys.argv[1]).read_bytes())
ids=['w759569676','w380883704','w1518476437','w1551642269','w1551642270','n3841809500','n3403193753','n3841809478','n3841809480','n3841809481','n3841809527','n2653074012']+['w'+str(x) for x in range(1293019248,1293019256)]
lookup={i:p for i,t,p in source if i in ids or t.get('natural')=='tree' and -53<p[0][0]<-4 and -110<p[0][1]<400}
assert set(ids)<=lookup.keys()
(out/'Square.json').write_text(json.dumps(lookup,indent=1))
rng=random.Random(175)
buf=bytearray();solids=[];trees=[];points=[]
def face(rgb,a,b,c):
 if (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])<0:b,c=c,b
 buf.extend(struct.pack('<I9f',rgb,*a,*b,*c))
def field(p,z,color):
 if p.is_empty or p.area<.015:return
 if p.geom_type!='Polygon':
  for poly in p.geoms:field(poly,z,color)
  return
 v=np.array(p.exterior.coords[:-1],dtype='<f4')
 for a,b,c in ear.triangulate_float32(v,np.array([len(v)],dtype='<u4')).reshape(-1,3):face(color,(*v[a],z),(*v[b],z),(*v[c],z))
def panel(a,b,bottom,top,depth,tint,solid=False):
 x,y=a;dx=b[0]-x;dy=b[1]-y;L=math.hypot(dx,dy);u=dx/L;v=dy/L
 if solid:solids.append([x+dx*.5,y+dy*.5,u,v,L*.5,depth*.5])
 poly=[(x+v*depth/2,y-u*depth/2),(x+dx+v*depth/2,y+dy-u*depth/2),(x+dx-v*depth/2,y+dy+u*depth/2),(x-v*depth/2,y+u*depth/2)]
 face(tint,(*poly[0],top),(*poly[1],top),(*poly[2],top));face(tint,(*poly[0],top),(*poly[2],top),(*poly[3],top))
 for a,b in zip(poly,poly[1:]+poly[:1]):
  face(tint,(*a,bottom),(*b,bottom),(*b,top));face(tint,(*a,bottom),(*b,top),(*a,top))
def block(x,y,w,l,h,d,color,solid=False):panel((x-w*.5,y),(x+w*.5,y),h,h+d,l,color,solid)
# Public paving and adjacent walking space. The official plan supplements the pedestrian outline.
square=Polygon(lookup['w759569676'])
west=Polygon([(-55,-115),(-31,-105),(-12,-89),(-10,42),(-7,112),(1,221),(-2,302),(-12,398),(-51,396),(-54,305),(-53,203),(-56,196)])
base=g.union(square,west).buffer(.04).simplify(.02)
field(base,.18,0x827e74)
stone=[0xbfb9ad,0xbab7ac,0xc6c1b3,0xbdb8ad,0xc3bfb5,0xb9b7ae,0xb4b4aa]
for i in range(-30,102):
 for j in range(-16,3):
  x=j*4+(i%2)*2;y=i*4
  cell=box(x+.018,y+.019,x+3.982,y+3.981)
  if not cell.intersects(base):continue
  col=0x999793 if j in (-14,-13) else rng.choice(stone)
  field(cell.intersection(base),.191,col)
# Bed edges, soft planting and small granite seats.
for i in ids:
 if i not in ('w1551642269','w1551642270') and not i.startswith('w12930192'):continue
 ring=lookup[i];poly=Polygon(ring);lawn=i=='w1293019248'
 field(poly,.213 if lawn else .30,0x759049 if lawn else 0x536839)
 for a,b in zip(ring,ring[1:]):panel(a,b,.13,.235 if lawn else .383,.22,0xaaa697)
 if lawn:continue
 x,y,xx,yy=poly.bounds
 for k in range(int(poly.area/2)):
  u=rng.uniform(x,xx);v=rng.uniform(y,yy)
  if not poly.contains(Point(u,v)):continue
  block(u,v,.69,.76,.29,rng.uniform(.12,.46),rng.choice([0x496039,0x556f36,0x44532e,0x697740,0x495a32]))
 for a in np.arange(x+2.7,xx-1,6.1):
  for b in np.arange(y+3.2,yy-1,6.0):
   q=Point(a+rng.uniform(-1,1),b+rng.uniform(-1,1))
   if poly.contains(q) and poly.boundary.distance(q)>1.05:points.append((q.x,q.y))
 for b in np.arange(y+3,yy-1,10):
  line=poly.intersection(LineString([(-60,b),(-5,b)]))
  if line.is_empty:continue
  u=line.bounds[2]+.48
  if u> -26:continue
  block(u,b,.59,3.3,.185,.37,0xa39f98,True)
  for v in range(5):block(u-.244+.121*v,b,.098,3.36,.555,.068,0x916f4f)
for x,y in [p[0] for k,p in lookup.items() if k.startswith('n') and k not in ids]+points:
 if -51<x< -30 and 79<y<104:continue
 if min([math.hypot(x-a,y-b) for a,b,*_ in trees]+[8])<3.5:continue
 trees.append([x,y,rng.choice([0,1,2]),rng.uniform(.71,.97)])
# Stepped seating along the sloping Haechi entrance. Steps follow the mapped wedge.
wedge=Polygon(lookup['w380883704'])
for y in np.arange(227,295,2.):
 line=wedge.intersection(LineString([(-24,y),(-5,y)]));a,_,b,_=line.bounds
 if b-a<.36:continue
 n=max(1,int((b-a)/.56))
 for j in range(n):
  w=(b-a)/n
  block(a+(j+.5)*w,y,w-.013,1.987,.18,.12+.131*(n-j),0xb0ada7 if j%2 else 0x9d968a,j==0)
 if n>1:block((a+b)/2,y,b-a,1.97,.184,.018,0x6f706a,True)
# 23 stone markers aligned north to south, fitted within the mapped memorial plot.
garden=Polygon(lookup['w1518476437']);cx,cy=garden.centroid.coords[0]
field(garden,.204,0xa7a69e)
for j in range(23):
 y=cy+(j-11)*.968;x=cx+.0195*(y-cy)
 block(x,y,1.32,.84,.204,.12,0x535453,True)
 block(x,y,.81,.61,.324,6.13,0xafa99d)
 block(x+.412,y,.033,.49,.39,5.86,0x726a61)
 block(x+.435,y,.022,.41,.79,.53,0xb9a174)
 block(x+.43,y,.02,.045,1.4,5.,0xd6d5c9)
# Flush nozzle fields. Positions inferred from city plan and Yi monument, no simulated water in winter.
for x,y,w,l,n,m in [(-4.79,363.1,6.8,35.,7,19),(-38.6,303.95,16.,15.,11,10)]:
 block(x,y,w+.65,l+.65,.189,.027,0x686963)
 for j in range(m):
  for k in range(n):
   u=x+((k+.5)/n-.5)*w;v=y+((j+.5)/m-.5)*l
   block(u,v,w/n-.024,l/m-.027,.215,.011,0x858a88 if j%3 else 0x8a9190)
   block(u,v,.19,.19,.225,.012,0x434850);block(u,v,.075,.075,.237,.006,0xa8b2b0)
# Instrument plinths. Their centres use the original point features.
for i in ('n3841809478','n3841809480','n3841809481'):
 x,y=lookup[i][0]
 block(x,y,1.63,1.49,.19,.17,0x87847a,True);block(x,y,1.22,1.09,.36,.65,0xada99d)
 block(x,y,1.37,1.24,1.01,.11,0x847c6b)
# Stone and brass insets align with the pedestrian spine.
for z0,z1 in [(-96,99),(158,218),(307,328)]:
 panel((-11.9+z0*.017,z0),(-11.9+z1*.017,z1),.18,.204,.19,0xa99165)
# Restrict vehicles to the road. The western square is open to people on foot.
flight=lookup['w759569676']
for i in [0,1]:
 x,y=lookup[['n3403193753','n3841809500'][i]][0]
 block(x-1.09,y,.21,.27,.18,3.02,0x403d40,True);block(x+1.09,y,.21,.27,.18,3.02,0x403d40,True)
 block(x,y,2.52,.22,2.57,.75,0x35265d)
header=struct.pack('<4i',0x47574831,len(buf)//40,len(trees),len(solids))
binary=header+buf+b''.join(struct.pack('<ffif',*q) for q in trees)+b''.join(struct.pack('<6f',*q) for q in solids)
(root/'Content/Metro/Survey/Plaza.bin').write_bytes(binary)
print(len(buf)//40,len(trees),len(solids))
# Sample the footprint for the pawn and vehicle exclusion. Signed offsets use the same coordinate system as the mesh.
x,y=np.meshgrid(np.arange(-60,10,.25),np.arange(-130,410,.25))
floor=np.where(g.contains_xy(base,x,y),54,0).astype('u1')
for i in ids:
 if i in ('w1551642269','w1551642270') or i.startswith('w12930192'):
  floor[g.contains_xy(Polygon(lookup[i]),x,y)]=76 if i=='w1293019248' else 163
(root/'Content/Metro/Survey/Levels.bin').write_bytes(floor.tobytes())
