"""Project OA-13252 onto the city. Resolve each rack against the compiled footprint, traffic, water, trees, poles, crossing and parking data."""
from pathlib import Path
import json,math,struct,zlib,hashlib
import numpy as np, shapely as g,openpyxl
from collections import Counter
base=Path(__file__).resolve().parents[1]
db=base/'Content/Metro';dest=base/'Reference/Bikes'
src=dest/'Stations-202606.xlsx'
names='도봉 동대문 동작 은평 강북 강동 강남 강서 금천 구로 관악 광진 종로 중 중랑 마포 노원 서초 서대문 성북 성동 송파 양천 영등포 용산'.split()
rows=list(openpyxl.load_workbook(src,read_only=True,data_only=True).active.values)[5:]
index=json.loads((base/'Reference/Metro/data.json').read_bytes())
assert len(rows)==len(set(r[0] for r in rows))==2789
points=[];records=[]
for r in rows:
 i,name,gu,street,lat,lon,date,lcd,qr,*_=r
 xy=[(float(lon)-126.977)*111320*math.cos(math.radians(37.574)),(37.574-float(lat))*111320]
 points.append(xy)
 records.append(dict(id=int(i),name=name.strip(),district=names.index(gu[:-1]),gu=gu,address=str(street or '').strip(),lat=lat,lon=lon,capacity=int(qr or lcd or 0),xy=xy))
pts=g.points(points)
mask={};rings=[];roads=[];width=[];trees=[];cars=[];bridges=[]
for x,y,nb,nr,nt in index['tiles']:
 key=f'{x}_{y}.bin';raw=zlib.decompress((db/key).read_bytes()[4:])
 mask[x,y]=np.frombuffer(raw,'u1',10000,40816).copy().reshape(100,100)
 offset=50820
 for i in range(nb):
  nrings,nv,ni,end=struct.unpack_from('<4i',raw,offset+8);offset+=20+4*nrings
  data=np.frombuffer(raw,'<f4',end*2,offset).reshape(-1,2)
  rings.append(data.copy());offset+=nv*8+ni*4
 offset+=4
 for i in range(nr):
  w,flags,lanes,n=struct.unpack_from('<fiii',raw,offset);offset+=16
  data=np.frombuffer(raw,'<f4',n*3,offset).reshape(n,3)[:,:2];offset+=12*n
  if not flags&3:roads.append(data.copy());width.append(w*.5)
  if flags&2:bridges.append(data.copy())
 trees.extend(np.frombuffer(raw,'<f4',3*nt,offset+4).reshape(nt,3)[:,:2].tolist())
 count=struct.unpack_from('<i',raw,offset+4+12*nt)[0]
 for xx,yy,kind in np.frombuffer(raw,'<f4',3*count,offset+8+12*nt).reshape(-1,3):
  if kind>=3:trees.append((xx,yy))
 raw=(db/'Alleys'/key).read_bytes();off=8
 for _ in range(struct.unpack_from('<i',raw,4)[0]):
  xx,yy,n,m,h,s,c,q=struct.unpack_from('<5fiii',raw,off);off+=32+20*c+12*q
  trees.append((xx,yy))
  if s%5<2:trees.append((xx+n*.489,yy+m*.489))
 for px,py,dx,dy,*_ in struct.iter_unpack('<4f3i',(db/'Kerb'/key).read_bytes()[8:]):
  cars.append([(px-2*dx,py-2*dy),(px+2*dx,py+2*dy)])
print('Read geometry',len(rings),len(roads),flush=True)
def batch(lines,fn):
 return fn(np.concatenate(lines),indices=np.repeat(np.arange(len(lines)),list(map(len,lines))))
buildings=g.STRtree(g.polygons(batch(rings,g.linearrings)));del rings
roads=batch(roads,g.linestrings);width=np.array(width);rt=g.STRtree(roads)
obstacles=g.STRtree(g.points(trees));del trees
kerb=g.STRtree(g.linestrings(cars))
cross=[]
for x,y,a,b,_,d,l,r,tag in np.fromfile(db/'crossings.bin','<f4',offset=8).reshape(-1,9):
 cross.append([(x-a*d,y-b*d),(x+a*d,y+b*d)])
walk=g.STRtree(g.linestrings(cross))
grid=(db/'districts.bin').read_bytes();off=0;polys=[]
for d in index['districts']:
 n=struct.unpack_from('<i',grid,off)[0];off+=4
 polys.append(g.Polygon(np.frombuffer(grid,'<f4',2*n,off).reshape(-1,2)).buffer(0));off+=8*n
land=g.union_all(polys);g.prepare(land)
def dry(p):
 x,y=p;a=mask.get((math.floor(x/1000),math.floor(y/1000)))
 return a is not None and a[int(y%1000//10),int(x%1000//10)]!=2
def reject(t,geo,dist):
 return len(t.query(geo,predicate='dwithin',distance=dist))>0
def blocked(box):
 return reject(buildings,box,.27) or reject(obstacles,box,.40) or reject(kerb,box,1.21) or reject(walk,box,1.13)
def loc(p,u,v,w,h):
 return g.Polygon([p+u*a*w+v*b*h for a,b in [(1,1),(1,-1),(-1,-1),(-1,1)]])
used=[]
for ix,(p,pt,record) in enumerate(zip(np.array(points),pts,records)):
 if ix%500==0:print(ix,len(used),flush=True)
 rid=rt.nearest(pt);road=roads[rid];s=g.line_locate_point(road,pt)
 a=g.line_interpolate_point(road,max(0,s-.5));b=g.line_interpolate_point(road,s+.5)
 u=np.array([b.x-a.x,b.y-a.y]);u=u/max(.0001,np.linalg.norm(u));v=np.array([-u[1],u[0]])
 if np.linalg.norm(u)<.99:u=np.array([1.,0.]);v=np.array([0.,1.])
 q=np.array(g.line_interpolate_point(road,s).coords[0]);crossing=width[rid]
 if (p-q)@v<0:v=-v;u=-u
 adj=[t for t in used if np.linalg.norm(t-p)<42]
 trial=[p]
 for side in [1,-1]:
  for extra in (1.45,2.8,4.5):
   for x in (0,2,-2,4,-4,7,-7,10,-10,14,-14):trial.append(q+v*side*(crossing+extra)+x*u)
 for d in [1.9,3.8,6.,9.,13.,17.,22.,27.]:
  for a in range(12):trial.append(p+d*np.array([math.cos(a*math.pi/6),math.sin(a*math.pi/6)]))
 # A few edge sites need a denser radial sweep or a position inside the playable boundary.
 if record['id'] in (232,1672,5100):
  for d in np.arange(2,45,1):
   for a in np.linspace(0,2*math.pi,64,endpoint=False):trial.append(p+d*np.array([math.cos(a),math.sin(a)]))
 for t in sorted(trial,key=lambda t:np.linalg.norm(t-p)):
  dist=float(np.linalg.norm(t-p))
  if dist>44.01 or not dry(t) or not g.contains_xy(land,*t):continue
  if any(np.linalg.norm(t-r)<6. for r in adj):continue
  d=g.Point(t);near=rt.query(d,predicate='dwithin',distance=24.)
  gaps=g.distance(roads[near],d)-width[near]
  if len(gaps) and min(gaps)<1.06:continue
  direction=1 if (t-q)@v>=0 else -1
  forward=u*direction;across=v*direction
  found=False
  for count in (5,3,1):
   if dist<6 and count==1:continue
   rect=loc(t,u,v,count*.415+.29,1.035)
   if blocked(rect) or np.any(g.distance(roads[near],rect)<width[near]+.025):continue
   if not all(dry(z) for z in list(rect.exterior.coords)[:4]):continue
   for sign in (-1,1):
    spawn=t+across*sign*1.94
    if not dry(spawn) or not g.contains_xy(land,*spawn):continue
    if blocked(loc(spawn,u,v,1.35,.42)):continue
    found=True;break
   if found:break
  if not found:continue
  travel=0
  for length in [4,8,13,20,32]:
   end=spawn+forward*length
   if not dry(end) or not g.contains_xy(land,*end) or blocked(loc((spawn+end)/2,forward,across,length*.5+.93,.46)):break
   travel=length
  record.update(rack=t.tolist(),start=spawn.tolist(),dir=forward.tolist(),shift_m=round(dist,3),slots=count,clear=travel)
  used.append(t);break
 else:record.update(omitted='No clear mount within 44 m')
print(Counter(r.get('slots') for r in records),flush=True)
assigned=[r for r in records if 'rack' in r]
featured=[]
for i,d in enumerate(index['districts']):
 pool=[r for r in assigned if r['district']==i and r['slots']==5 and r['clear']>=8 and g.contains_xy(polys[i],*r['rack'])]
 def score(r):return math.dist(r['rack'],d['start'][:2])+.04*math.dist(r['rack'],[0,0])+r['shift_m']*12-r['clear']*15
 featured.append(min(pool,key=score)['id'] if pool else None)
report=dict(source='https://data.seoul.go.kr/dataList/OA-13252/F/1/datasetView.do?tab=F',snapshot='2026-06',sha256=hashlib.sha256(src.read_bytes()).hexdigest(),method='Coordinates in local metres. Rack layouts and bikes are simulated. Keep outside mapped motor roads, buildings, trees and parking. Search within 44 m, use the official district name. Display a compact row of one, three or five bikes.',stations=records,featured=featured)
(dest/'Stations.json').write_text(json.dumps(report,ensure_ascii=False,indent=1)+'\n')
print(len(assigned),featured,flush=True)
# Numeric station IDs keep the selection UI independent of font coverage.
lookup={r['id']:i for i,r in enumerate(assigned)}
payload=struct.pack('<27i',0x42494b31,len(assigned),*(lookup[s] for s in featured))
payload+=b''.join(struct.pack('<4i6f',r['id'],r['district'],r['slots'],r['capacity'],*r['rack'],*r['start'],*r['dir']) for r in assigned)
(db/'stations.bin').write_bytes(payload)
