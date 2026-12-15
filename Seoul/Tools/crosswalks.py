"""Fit crossing records to road axes and to both compiled sidewalk approaches.
For ambiguous junctions retain only the original paint. Coordinates in metres.
"""
from pathlib import Path
import numpy as np, math,struct,shapely as g,zlib
def tile(f):
 data=zlib.decompress(f.read_bytes()[4:])
 off=50816
 def get(fmt):
  nonlocal off
  v=struct.unpack_from(fmt,data,off);off+=struct.calcsize(fmt);return v
 blocks=[]
 for j in range(get('i')[0]):
  h,k,n,p,t=get('fiiii');end=get('i')[0];off+=4*(n-1)
  blocks.append(np.frombuffer(data,dtype='<f4',count=end*2,offset=off).reshape(-1,2))
  off+=p*8+t*4
 roads=[]
 for j in range(get('i')[0]):
  w,flags,lanes,n=get('fiii')
  pts=np.frombuffer(data,dtype='<f4',offset=off,count=n*3).reshape(-1,3)[:,:2];off+=n*12
  if flags&3:continue
  for p,q in zip(pts,pts[1:]):roads.append((*p,*q,w*.5,flags))
 n=get('i')[0]
 trees=np.frombuffer(data,dtype='<f4',count=n*3,offset=off).reshape(-1,3)[:,:2];off+=12*n
 pts=np.frombuffer(data,dtype='<f4',count=get('i')[0]*3,offset=off).reshape(-1,3)
 paths=np.frombuffer((f.parent/'Pavements'/f.name).read_bytes(),dtype='<f4',offset=4).reshape(-1,4)
 return np.array(roads).reshape(-1,6),pts[pts[:,2]<=2],paths,trees,blocks
def build():
 import json
 root=Path(__file__).resolve().parents[1]
 d=root/'Content/Metro'; records=[]; inventory={}
 count=0
 for f in sorted(d.glob('*[0-9]_*[0-9].bin')):
  roads,xing,paths,trees,blocks=tile(f)
  count+=len(xing)
  if not (len(xing) and len(paths) and len(roads)):continue
  ok=(roads[:,4]>=2)&(np.linalg.norm(roads[:,2:4]-roads[:,:2],axis=1)>.08)
  roads=roads[ok]
  if not len(roads):continue
  axis=g.STRtree(g.linestrings(roads[:,:4].reshape(-1,2,2)))
  pavement=g.STRtree(g.linestrings(paths.reshape(-1,2,2)))
  obstacles=g.STRtree([g.Polygon(b) for b in blocks]+list(g.points(trees)))
  result=[]
  for x,y,kind in xing:
   p=np.array([x,y])
   ix=axis.nearest(g.Point(p));s=roads[ix];w=s[4]
   if w<2.45 or w>10.6:continue
   e=s[2:4]-s[:2];length=np.linalg.norm(e);u=e/length
   mid=s[:2]+u*np.clip((p-s[:2])@u,0,length)
   if np.linalg.norm(mid-p)>min(10.,w+1.75):continue
   v=np.array([-u[1],u[0]])
   depth=w+(1.28 if w>=3.5 else .86)
   # Both banks must have a parallel sidewalk segment and clear turning space.
   banks=[mid+v*depth*sign for sign in (-1.,1.)]
   exits=[]
   for i,bank in enumerate(banks):
    ids=pavement.query(g.Point(bank),predicate='dwithin',distance=2.8)
    best=0
    for k in ids:
     a,b=paths[k].reshape(2,2)-bank
     uv=(b-a)/np.linalg.norm(b-a)
     if abs(uv@u)<.994 or abs(a@v)>.91 or abs(b@v)>.91:continue
     lo,hi=sorted([a@u,b@u])
     if lo>2.4 or hi< -2.4:continue
     value=hi if hi> -lo else lo
     if abs(value)>abs(best):best=value
    if abs(best)<6.5:break
    exits.append(np.sign(best)*min(18.,abs(best)-.8))
   if len(exits)<2:continue
   # Reject second carriageways or side streets cutting through waiting positions.
   valid=True
   for i,q in enumerate(banks):
    line=g.LineString([q+u*min(-1.4,exits[i]),q+u*max(1.4,exits[i])])
    if len(obstacles.query(line,predicate='dwithin',distance=.51)):valid=False;break
    ids=axis.query(line,predicate='dwithin',distance=14.)
    if np.any(g.distance(axis.geometries[ids],line)<roads[ids,4]+.32):valid=False;break
   if not valid:continue
   footprint=g.Polygon([banks[0]-u*1.08,banks[1]-u*1.08,banks[1]+u*1.08,banks[0]+u*1.08])
   if len(obstacles.query(footprint,predicate='dwithin',distance=.34)):continue
   if any(np.linalg.norm(q-mid)<8. for q in result):continue
   if any(math.floor(p[j]/1000)!=math.floor(q[j]/1000) for q in banks for j in range(2)):continue
   result.append(mid)
   records.append([*mid,*u,w,depth,*exits,kind])
  if result:inventory[f.stem]=len(result)
 out=struct.pack('<II',0x53435731,len(records))+np.asarray(records,dtype='<f4').tobytes()
 (d/'crossings.bin').write_bytes(out)
 stats=dict(source_records=count,connected=len(records),signalled=sum(int(row[-1]==2) for row in records),tiles=len(inventory),per_tile=inventory)
 (root/'Reference/Metro/Crossings.json').write_text(json.dumps(stats,indent=2)+'\n')
 print({k:v for k,v in stats.items() if k!='per_tile'})
if __name__=='__main__':build()
