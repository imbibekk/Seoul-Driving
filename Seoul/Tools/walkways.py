"""Clip pavement routes to local streets, leaving clearance for buildings, trees and junctions."""
import numpy as np,struct,shapely as g,zlib,json
from pathlib import Path
base=Path(__file__).resolve().parents[1]
d=base/'Content/Metro';out=d/'Pavements';out.mkdir(exist_ok=True)
total=0
for file in sorted(d.glob('*[0-9]_*[0-9].bin')):
 buf=zlib.decompress(file.read_bytes()[4:]);n=50816;obstacles=[];paths=[];roads=[];radii=[]
 def get(fmt):
  global n
  vals=struct.unpack_from('<'+fmt,buf,n);n+=struct.calcsize('<'+fmt);return vals
 for i in range(get('i')[0]):
  height,kind,nr,npnt,ni=get('fiiii')
  end=get('i')[0];n+=4*(nr-1)
  obstacles.append(g.Polygon(np.frombuffer(buf,dtype='<f4',offset=n,count=end*2).reshape(-1,2)))
  n+=8*npnt+4*ni
 for i in range(get('i')[0]):
  w,flags,lanes,count=get('fiii')
  pts=np.frombuffer(buf,dtype='<f4',offset=n,count=count*3).reshape(-1,3)[:,:2]
  n+=12*count
  if flags&2 or flags&1:continue
  roads.append(g.LineString(pts));radii.append(w/2+.42)
  if w<5 or w>25:continue
  for (x,y),(xx,yy) in zip(pts.tolist(),pts.tolist()[1:]):
   length=np.hypot(xx-x,yy-y)
   if length<13:continue
   u,v=(xx-x)/length,(yy-y)/length
   for side in [-1,1]:
    off=(w/2+(1.28 if w>=7 else .86))*side
    paths.append((x+off*v,y-off*u,u,v,length,v*side,-u*side))
 trees=get('i')[0]
 if trees:obstacles.extend(g.points(np.frombuffer(buf,dtype='<f4',offset=n,count=trees*3).reshape(-1,3)[:,:2]))
 result=[]
 if paths:
  groups=[];samples=[]
  across=[]
  for x,y,u,v,length,vx,vy in paths:
   distances=np.arange(1.,length-.5,1.8)
   groups.append((x,y,u,v,len(samples),distances))
   across.extend(zip(x+distances*u+vx*2.9,y+distances*v+vy*2.9))
   samples.extend(zip(x+distances*u,y+distances*v))
  queries=g.points(np.array(samples))
  bad=np.zeros(len(queries),dtype=bool)
  if obstacles:bad[g.STRtree(obstacles).query(queries,predicate='dwithin',distance=.69)[0]]=True
  if roads:
   lanes=g.STRtree(roads)
   beyond=g.points(np.array(across))
   a1,r1=lanes.query(beyond,predicate='dwithin',distance=max(radii))
   test=g.distance(beyond[a1],np.asarray(roads)[r1])<np.asarray(radii)[r1]
   bad[a1[test]]=True
   q,r=lanes.query(queries,predicate='dwithin',distance=max(radii))
   close=g.distance(queries[q],np.asarray(roads)[r])<np.asarray(radii)[r]
   bad[q[close]]=True
  for x,y,u,v,start,dist in groups:
   mask=np.r_[0,~bad[start:start+len(dist)],0]
   for a,b in zip(np.where(np.diff(mask)==1)[0],np.where(np.diff(mask)==-1)[0]):
    if b-a>=6:result.append((x+u*dist[a],y+v*dist[a],x+u*dist[b-1],y+v*dist[b-1]))
 total+=len(result)
 (out/file.name).write_bytes(struct.pack('<i',len(result))+np.asarray(result,dtype='<f4').tobytes())
print('Walkway intervals',total)
