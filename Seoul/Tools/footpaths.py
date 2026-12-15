"""Author closed pedestrian paths on the raised portions of the two sidewalks."""
from gait import TYPES,build,encode
import math
from math import pi,atan2,cos,sin
import numpy as np
import shapely as sh
import struct

def create(root,meshes,objects,elev,asphalt,pavement):
 # x limits of straight sections, lower and upper y, target m/s, initial
 # x positions on outbound and return sections and clip IDs.
 paths=[
  (-18,26,5.36,6.55,1.18,[(-14,0),(1.75,4),(6.6,1),(14,0),(23,5)],[(18.4,4),(9.1,3),(-.48,0),(-12.2,1)]),
  (-89,-26,2.82,5.02,1.11,[(-78,3),(-58,1),(-45,4),(-29,5)],[(-38,0),(-61,4),(-81,1)]),
  (2.9,68,-36.69,-33.22,1.24,[(5.4,1),(19,4),(42,0),(63,3)],[(56,1),(31,0),(13,5)]),
  (-92,-15,-36.06,-32.94,1.19,[(-80,4),(-55,0),(-35,1),(-19,4)],[(-42,3),(-71,1),(-86,0)]),
  (35,110,3.01,6.85,1.15,[(42,0),(62,4),(77,3),(94,1)],[(101,0),(89,5),(56,1),(38,4)]),
  (82,145,-36.43,-33.28,1.14,[(96,3),(118,1),(140,0)],[(123,5),(107,4),(87,1)]),
  (117,147,7.02,9.14,1.12,[(119,0),(132,1),(143,4)],[(139,0),(128,3),(121,5)]),
  (4.4,62.8,94.15,97.16,1.195,[(7,0),(17,1),(31,4),(36,0),(55,3)],[(58,4),(40,1),(29,5),(21,0),(9.4,4)]),
  (11.16,49.4,6.18,9.31,1.17,[(15.8,1),(22.8,4),(33.6,3),(45.7,0)],[(40,1),(31.4,0),(19.7,5),(12.8,4)]),
  (0.,26.67,-.87,.87,1.13,[(1.8,1),(9.29,0),(17.46,5),(25,4)],[(23.1,1),(14,0),(7,3),(2.48,4)]),
  (0.,25.26,-1.63,-.513,1.167,[(2.44,5),(15.16,0)],[(22.13,1),(7.6,4)])]
 output=bytearray(b'HDW1'+struct.pack('<II',len(TYPES),len(paths)))
 shapes={};anchors={}
 for i in TYPES:
  key='Local'+str(i)
  clip=build(meshes[key][key],i,anchors)
  output+=struct.pack('<I',i)+encode(clip)
  v,faces,stride,frames,normals=clip
  for k in [3,19]:
   group='Stroll%d_%d'%(i,k)
   sample=np.column_stack([frames[k],v[:,3:]])[faces]
   meshes[group][key].extend(sample.astype('<f4').tobytes())
   shapes[i,k]=group
 routes=[]
 walkers=[]
 for j,(lo,hi,y0,y1,speed,there,back) in enumerate(paths):
  r=(y1-y0)/2;span=hi-lo;total=2*(span+pi*r)
  def sample(s):
   if s<span:return lo+s,y0,0.
   s-=span
   if s<pi*r:
    a=s/r
    return hi+r*sin(a),y0+r*(1-cos(a)),a
   s-=pi*r
   if s<span:return hi-s,y1,pi
   a=(s-span)/r
   return lo-r*sin(a),y1-r*(1-cos(a)),pi+a
  def height(x,y):
   bump=.024 if 5.23<y<5.83 and -11.4<x<34.5 else 0.
   return elev(x,y)+.154+bump
  # Roadside directory projects past the wall at the edge of Exit 9.
  # Narrow the return path slightly as it passes the cylindrical sign.
  def point(s):
   x,y,a=sample(s)
   if j==0 and y>6:
    u=min(1,abs(x-3.14)/2.8)
    y-=.23*(.5+.5*cos(pi*u))
   if j==8:x,y=-y,x
   if j==9:
    theta=math.atan2(34.48,4.19)
    x,y=-6.53+x*cos(theta)-y*sin(theta),60.05+x*sin(theta)+y*cos(theta)
   if j==10:x,y=y,-41.144-x
   return x,y,height(x,y) if j<7 else pavement.height(x,y)+.002
  n=round(total/.16)
  pts=np.array([point(s*total/n) for s in range(n)],dtype=float)
  path=sh.LineString(np.vstack([pts,pts[0]])[:,:2])
  if j!=9:assert path.distance(asphalt)>.42,(j,path.distance(asphalt))
  else:assert asphalt.contains(path.buffer(.45))
  assert all(path.distance(other)>.96 for other in routes)
  routes.append(path)
  output+=struct.pack('<IIff',n,len(there)+len(back),total,speed)+pts.astype('<f4').tobytes()
  for index,(x,i) in enumerate(there+back):
   outbound=index<len(there)
   s=x-lo if outbound else span+pi*r+(hi-x)
   phase=[3,19][(index+j)%2]
   dx,dy,_=point(s+.01);xx,yy,zz=point(s)
   obj=[shapes[i,phase],xx,yy,zz,math.degrees(atan2(dy-yy,dx-xx))]
   walkers.append(obj)
   output+=struct.pack('<Iff',i,s,phase/32.)
 # Retain the stop queues and small conversational groups, freeing the moving lanes.
 lanes=sh.union_all(routes)
 keep=[]
 for obj in objects:
  name,x,y,z,yaw=obj
  if name.startswith('Local') and lanes.distance(sh.Point(x,y))<.82:continue
  keep.append(obj)
 objects[:]=keep+walkers
 dst=root/'Content/StreetData'
 dst.mkdir(exist_ok=True)
 (dst/'walk.bin').write_bytes(output)
 print(len(walkers),'people on',len(paths),'pedestrian circuits')
 return lanes,anchors
