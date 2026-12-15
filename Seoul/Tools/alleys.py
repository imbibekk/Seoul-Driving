"""Fit decorative utility runs to mapped side streets. All dimensions are gameplay estimates."""
from pathlib import Path
from collections import Counter,defaultdict
import json,math,sys,struct,hashlib
import numpy as np
import shapely as g
from shapely.strtree import STRtree
base=Path(__file__).resolve().parents[1]
src=Path(sys.argv[1])/'public/data/seoul'
db=base/'Content/Metro'
out=db/'Alleys'
out.mkdir(exist_ok=True)
manifest=json.loads((src/'manifest.json').read_bytes())
stats=Counter()
tiles={};buildings=[];heights=[];trees=[];roads=[];radii=[];rows=[];water=[]
source=hashlib.sha256()
kinds={'residential','living_street','tertiary','unclassified'}
for f in sorted(db.glob('*[0-9]_*[0-9].bin')):
 key=tuple(map(int,f.stem.split('_')))
 tiles[key]=[]
 raw=(src/(f.stem+'.json')).read_bytes();source.update(raw);data=json.loads(raw)
 trees.extend(v[:2] for v in data.get('streetTrees',[]))
 for a in data['areas']:
  if a['kind']=='water' and len(a['ring'])>=3:water.append(g.Polygon(a['ring']))
 for block in data['buildings']:
  ring=block['ring']
  if len(ring)<3:continue
  buildings.append(g.Polygon(ring));heights.append(0 if block.get('palace') else block['height'])
 for r in data['roads']:
  if len(r['points'])<2:continue
  path=g.LineString([p[:2] for p in r['points']])
  i=len(roads);roads.append(path);w=r['width'];radii.append(w/2)
  if r['kind'] not in kinds or r.get('bridge') or r.get('tunnel') or r.get('layer') or w<2.5 or w>9:continue
  length=path.length
  if length<27.:continue
  rid=int(r['id']);seed=abs(rid)%9973
  spacing=28+(seed*16807%2147483647)/2147483647*8
  count=max(1,round(length/spacing))
  if count==1 and length>=43:count=2
  pitch=min(spacing,(length-21.)/max(1,count-1))
  for j in range(count):
   d=length*.5+pitch*(j-(count-1)*.5)
   x,y=path.interpolate(d).coords[0]
   a,b=path.interpolate(d-1).coords[0];c,e=path.interpolate(d+1).coords[0];l=math.hypot(c-a,e-b)
   if l<1.9:continue
   ux,uy=(c-a)/l,(e-b)/l
   sign=1 if rid%2 else -1;nx,ny=uy*sign,-ux*sign
   h=(abs(rid)*197+j*1987+round(x+y))%9973
   k=w*.5+.46
   rows.append((x+nx*k,y+ny*k,nx,ny,10.6+h%14*.086,h,i,j,rid,w,r.get('name') or '',x,y,ux,uy))
assert source.hexdigest()==json.loads((base/'Reference/Metro/Facades.json').read_text())['tiles_sha256']
stats['candidates']=len(rows)
print(len(roads),len(buildings),len(rows),'candidates',flush=True)
bt=STRtree(buildings);rt=STRtree(roads);tt=STRtree(g.points(trees));wt=STRtree(water)
radii=np.array(radii);pts=g.points([(r[0],r[1]) for r in rows])
valid=np.ones(len(rows),bool)
for tree,rad,key in [(bt,1.16,'building'),(tt,1.95,'tree'),(wt,2.,'water')]:
 i,j=tree.query(pts,predicate='dwithin',distance=rad)
 n=valid.sum();valid[i]=False;stats[key]=int(n-valid.sum())
for start in range(0,len(rows),10000):
 i,j=rt.query(pts[start:start+10000],predicate='dwithin',distance=max(radii)+.91);i+=start
 own=np.array([rows[k][6] for k in i])==j
 clearance=g.distance(pts[i],rt.geometries[j])-radii[j]
 near=clearance<np.where(own,.37,.86)
 stats['inner_bend']+=int(len(np.unique(i[near&own])))
 valid[i[near]]=False
for i in np.flatnonzero(valid):
 x,y=rows[i][:2];key=math.floor(x/1000),math.floor(y/1000)
 if key not in tiles or max(abs(x),abs(y))<340.:valid[i]=False
# Preserve the full simulated pedestrian path, including waiting areas and approaches.
walk=[]
for x,y,a,b,_,depth,left,right,tag in np.fromfile(db/'crossings.bin','<f4',offset=8).reshape(-1,9):
 u=np.array([a,b]);v=np.array([-b,a]);p=np.array([x,y]);l,r=p-v*depth,p+v*depth
 walk.extend([g.Polygon([l-u*1.15,r-u*1.15,r+u*1.15,l+u*1.15]),
              g.LineString([l+u*min(left,-1.5),l+u*max(left,1.5)]),
              g.LineString([r+u*min(right,-1.5),r+u*max(right,1.5)])])
crossing=STRtree(walk)
idx=np.flatnonzero(valid)
i,j=crossing.query(pts[idx],predicate='dwithin',distance=1.51)
stats['crossing_exclusions']=len(np.unique(i))
valid[idx[i]]=False
idx=np.flatnonzero(valid)
ptree=STRtree(pts[idx])
u,v=ptree.query(pts[idx],predicate='dwithin',distance=9.)
for a,b in zip(idx[u[u<v]],idx[v[u<v]]):
 if valid[a]:valid[b]=False
idx=np.flatnonzero(valid)
print(len(idx),'clear sites',flush=True)
# Prefer consecutive locations, then join continuous lanes across tile boundaries.
ptree=STRtree(pts[idx]);pairs=[]
u,v=ptree.query(pts[idx],predicate='dwithin',distance=42.)
for a,b in zip(idx[u[u<v]],idx[v[u<v]]):
 x,y,n,m,_,_,i,j,rid,*_=rows[a]
 X,Y,N,M,_,_,I,J,RID,*_=rows[b]
 d=math.hypot(X-x,Y-y)
 if d<12 or abs(n*N+m*M)<.82:continue
 if max(abs((x-X)*n+(y-Y)*m),abs((x-X)*N+(y-Y)*M))>d*(.33 if i==I else .18):continue
 pairs.append((int(i!=I)+int(rid!=RID),d,int(a),int(b)))
pairs.sort()
paths=g.linestrings([[rows[a][:2],rows[b][:2]] for _,_,a,b in pairs])
good=np.ones(len(pairs),bool)
for tree,rad in [(bt,1.04),(wt,.7)]:
 i,j=tree.query(paths,predicate='dwithin',distance=rad);good[i]=False
neighbours=defaultdict(list);spans=defaultdict(list)
for ok,(_,dist,a,b) in zip(good,pairs):
 if not ok:continue
 def links(i,j):
  if not neighbours[i]:return True
  if len(neighbours[i])>=2:return False
  k=neighbours[i][0];x,y=rows[i][:2]
  return (rows[k][0]-x)*(rows[j][0]-x)+(rows[k][1]-y)*(rows[j][1]-y)<0.
 if not (links(a,b) and links(b,a)):continue
 neighbours[a].append(b);neighbours[b].append(a);spans[a].append(b)
 stats['spans']+=1;stats['run_metres']+=dist
ids=sorted(i for i in neighbours if neighbours[i])
points=g.points([rows[i][:2] for i in ids])
print(len(ids),'connected sites',stats['spans'],'spans',flush=True)
# Intersect each service drop with the first actual exterior wall along the ray.
drops=defaultdict(list);rays=[];orig=[]
for i in ids:
 x,y,n,m,h,seed,_,_,_,w=rows[i][:10]
 for factor,side in [(1,0),(-1,1),(-1,-1)]:
  across=(10 if factor>0 else -(w+9.))
  along=side*5.5+(seed%23-11)*.17
  rays.append(((x,y),(x+n*across+m*along,y+m*across-n*along)));orig.append(i)
rays=g.linestrings(rays);u,v=bt.query(rays,predicate='intersects')
d=g.distance(g.get_point(rays[u],0),bt.geometries[v])
seen=set()
for k in np.argsort(d):
 j=u[k];i=orig[j]
 if j in seen:continue
 seen.add(j)
 if heights[v[k]]<5.55 or d[k]<1.24:continue
 a=g.get_point(rays[j],0)
 # The point-to-building distance need not follow the ray. Measure to the first crossing.
 wall=g.boundary(bt.geometries[v[k]])
 if not g.is_valid(bt.geometries[v[k]]):continue
 cut=g.intersection(rays[j],wall)
 if cut.is_empty:continue
 length=g.distance(a,cut);p=g.line_interpolate_point(rays[j],length)
 x,y=p.coords[0]
 if any(math.hypot(x-X,y-Y)<2. for X,Y,_ in drops[i]):continue
 drops[i].append((x,y,min(heights[v[k]]-.52,5.55+((i+j)%10)*.13)))
 stats['wall_drops']+=1
districts={};district={}
for d in manifest['districts']:
 inside=np.flatnonzero(g.covers(g.Polygon(d['ring']),points))
 districts[d['name']]=len(inside)
 for n in inside:district[ids[n]]=d['name']
assert len(districts)==25 and min(districts.values())>0
for i in ids:
 x,y=rows[i][:2];tiles[math.floor(x/1000),math.floor(y/1000)].append(i)
stats.update(poles=len(ids),tiles=len(tiles),occupied_tiles=sum(bool(t) for t in tiles.values()),lights=sum(rows[i][5]%3!=0 for i in ids),transformers=sum(rows[i][5]%4==0 for i in ids))
stats['run_metres']=round(stats['run_metres'],2)
checksum=hashlib.sha256()
for (x,y),batch in tiles.items():
 data=bytearray(struct.pack('<ii',0x414c5931,len(batch)))
 for i in batch:
  r=rows[i];data.extend(struct.pack('<5fiii',*r[:6],len(spans[i]),len(drops[i])))
  for j in spans[i]:data.extend(struct.pack('<5f',*rows[j][:5]))
  for target in drops[i]:data.extend(struct.pack('<3f',*target))
 checksum.update(data);(out/f'{x}_{y}.bin').write_bytes(data)
report=dict(source='seoul-drive/public/data/seoul',method='Estimated from mapped roads and building exteriors. Utility routing, drops, hardware and lights are fictional.',tiles_sha256=source.hexdigest(),data_sha256=checksum.hexdigest(),stats=stats,districts=districts)
(base/'Reference/Metro/Alleys.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
print(stats,districts)
if len(sys.argv)>2:
 choices=[]
 for i in ids:
  x,y,n,m,h,seed,way,j,rid,w,label,cx,cy,dx,dy=rows[i]
  if not label or w<4.8 or len(neighbours[i])!=2 or i not in district:continue
  for b in neighbours[i]:
   X,Y=rows[b][:2]
   sign=1 if (X-x)*dx+(Y-y)*dy>0 else -1
   tx,ty=cx-sign*dx*12,cy-sign*dy*12
   if roads[way].distance(g.Point(tx,ty))>.32:continue
   choices.append([district[i],label,round(tx,3),round(ty,3),round(math.degrees(math.atan2(sign*dy,sign*dx)),2),len(drops[i])+len(drops[b]),seed%4==0,seed%3!=0,w,round(x,3),round(y,3),rid])
 Path(sys.argv[2]).write_text(json.dumps(choices,ensure_ascii=False))
