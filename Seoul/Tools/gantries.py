"""Bind Seoul T-GIS horizontal traffic masts to directed in-game approaches."""
import csv,math,json,struct,zlib,sys,hashlib,re
from pathlib import Path
import numpy as np,shapely as g,pyproj
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro'
src=Path(sys.argv[1])/'OA-15546-7.csv'
regions=json.loads((root/'Reference/Atlas/Bounds.json').read_bytes())
districts=g.STRtree([g.Polygon(a['ring']).buffer(0) for a in regions])
# The data page and the accompanying A057_L shapefile specify 5186. The WKT field
# still contains a legacy SRID. Check that the start equals both projected columns.
tr=pyproj.Transformer.from_crs(5186,4326,always_xy=True)
def xy(x,y):
 lon,lat=tr.transform(x,y)
 return np.array([(lon-126.977)*111320*math.cos(math.radians(37.574)),(37.574-lat)*111320])
masts=[]
with src.open(encoding='cp949',errors='replace') as f:
 records=csv.reader(f);header=next(records)
 for row in records:
  if row[1]!='001' or row[2]!='003' or row[4]!='001' or row[5] not in ('002','003') or row[13]!='002':continue
  coords=re.search(r'ORDINATE_ARRAY\(([^)]+)',row[22])
  if not coords or not row[24].isdigit() or not 1<=int(row[24])<=4:continue
  vec=list(map(float,coords[1].split(',')))
  if len(vec)!=4 or math.dist(vec[:2],list(map(float,row[19:21])))>.02:continue
  p=xy(*vec[:2]);q=xy(*vec[2:])
  span=np.linalg.norm(q-p)
  if not 2.8<span<15.4 or not row[3].isdigit() or abs(span-int(row[3]))>.25:continue
  gu=districts.query(g.Point(p),predicate='intersects')
  if len(gu):masts.append((row[0],p,q,(q-p)/span,int(row[5])+1,int(row[24]),int(min(gu)),row[9]))
print('Ground masts',len(masts),flush=True)
idx=g.STRtree(g.points([m[1] for m in masts]))
raw=zlib.decompress((db/'lanes.bin').read_bytes()[4:])
magic,n,k,c=struct.unpack_from('<4I',raw)
nodes=np.frombuffer(raw,'<f4',count=n*5,offset=16).reshape(-1,5)
orig=np.repeat(np.arange(n),nodes.view('<i4')[:,3])
groups=nodes.view('<i4')[:,4]
links=np.frombuffer(raw,dtype='<i4,<f4,<f4,<i4,<i4,<u8',count=k,offset=16+20*n)
dest=links['f0']
choices=[]
for i in np.flatnonzero((groups[dest]>=0)&(groups[orig]!=groups[dest])&(links['f1']>=5.4)&((links['f3']&3)==0)):
 a,b=nodes[[orig[i],dest[i]],:2].astype(float)
 direction=(b-a)/np.linalg.norm(b-a)
 v=np.array([-direction[1],direction[0]])
 w=float(links[i][1])
 centre=b-direction*np.clip(w*.51+3.,7.,13.)
 target=centre+v*(w*.5+.38)
 for j in idx.query(g.Point(target),predicate='dwithin',distance=14.):
  key,p,q,arm,lenses,count,d,post=masts[j]
  alignment=-v@arm;along=direction@(p-centre);across=v@(p-centre)
  if alignment<.94 or not -.45<=across-w*.5<=4.5 or abs(along)>12:continue
  if not -w*.44<v@(q-centre)<w*.5-1.0:continue
  score=abs(along)+1.8*abs(across-w*.5-.38)+40*(1-alignment)
  choices.append((score,int(i),int(j),round(float(along),3),round(float(across-w*.5),3),round(float(alignment),5)))
used=set();taken=set();posts=set()
selected=[];out=bytearray();counts=[0]*25
for score,i,j,along,lateral,agreement in sorted(choices):
 key,p,q,arm,lenses,count,d,post=masts[j]
 if i in taken or j in used or post in posts:continue
 taken.add(i);used.add(j);posts.add(post)
 selected.append([i,int(links[i][5]),d,key,p.round(3).tolist(),q.round(3).tolist(),lenses,count,along,lateral,agreement])
 out+=struct.pack('<i4fii',i,*p,*q,lenses,count)
 counts[d]+=1
file=db/'Pulse/Masts.bin';file.write_bytes(struct.pack('<ii',0x4d535431,len(selected))+out)
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
(root/'Reference/Streets/Masts.json').write_text(json.dumps(dict(source=sha(src),network=sha(db/'lanes.bin'),packed=sha(file),counts=counts,
 fields='link way district mast base tip lenses heads along_m edge_m alignment'.split(),approaches=selected),separators=(',',':')))
print('Bound',len(taken),counts)
assert min(counts)>0
