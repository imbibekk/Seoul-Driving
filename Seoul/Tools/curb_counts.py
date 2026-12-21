"""Compile 2025 Seoul hourly bus boardings, exact stop site joins and route labels."""
from pathlib import Path
import hashlib,struct,zlib,csv,openpyxl,json,math,sys,re,collections
import numpy as np, shapely as geo
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro'
src=Path(sys.argv[1])
ref=root/'Reference/Streets'
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
hashes={}
def source(name):
 f=src/name;hashes[name]=sha(f);return f
def xy(x,y):return (round((float(x)-126.977)*111320*math.cos(math.radians(37.574)),3),round((37.574-float(y))*111320,3))
def clean(s):return re.sub('[^가-힣a-zA-Z0-9]','',s or '')
def book(seq):
 sh=openpyxl.load_workbook(source('OA-15067-%s.xlsx'%seq),read_only=True,data_only=True).active
 return {int(i):(str(a).zfill(5),n,xy(x,y),kind) for i,a,n,x,y,kind in sh.iter_rows(min_row=2,values_only=True) if i and x and y}
areas=json.loads((root/'Reference/Atlas/Bounds.json').read_bytes())
index=geo.STRtree([geo.Polygon(a['ring']).buffer(0) for a in areas])
glyph=json.loads((root/'Reference/Metro/Shopfronts.json').read_bytes())['glyphs']
sites=[]
for file in sorted((db/'Frontages').glob('*.bin')):
 b=file.read_bytes()
 n,m=struct.unpack_from('<ii',b);k=8
 for _ in range(n):k+=27+2*b[k+26]
 for j in range(m):
  x,y,cover,l=struct.unpack_from('<ffBB',b,k);k+=10
  label=''.join(glyph[t] for t in struct.unpack_from('<%dH'%l,b,k));k+=2*l
  sites.append([x,y,label,file.stem,j,cover])
 assert k==len(b)
pts=geo.STRtree(geo.points([s[:2] for s in sites]))
obs=book(48);new=book(60)
options=[]
for code,(ars,name,p,kind) in obs.items():
 if code not in new or new[code][0]!=ars or not ars.isdigit() or not int(ars):continue
 if math.dist(p,new[code][2])>5.:continue
 d=index.query(geo.Point(p),predicate='intersects')
 if not len(d):continue
 for i in pts.query(geo.Point(p),predicate='dwithin',distance=5.0):
  x,y,label,*_=sites[i]
  if len(clean(label))<2 or not any(clean(s).startswith(clean(label)) for s in [name,new[code][1]]):continue
  options.append((math.dist(p,[x,y]),code,int(i),int(min(d))))
picked={};used=set()
for dist,code,i,d in sorted(options):
 if i in used or code in picked:continue
 picked[code]=(len(picked),d,sites[i],dist)
 used.add(i)
print('Matched',len(picked),'of',len(sites),flush=True)
values=np.zeros((len(picked),12,48),dtype='<u4');routes=collections.defaultdict(collections.Counter)
monthly=[]
legs=[r.split('|') for r in (db/'services.txt').read_text().splitlines()]
trips={(int(r[3]),r[1]):np.zeros((12,24),dtype='<u4') for r in legs}

for month,seq in enumerate([93,94,95,96,98,99,100,101,102,103,104,105],1):
 file=source(f'OA-12913-{seq}.csv')
 with file.open(encoding='cp949',errors='replace') as f:
  rows=csv.reader(f);h=next(rows)
  assert all(int(h[6+2*i].split('시')[0])==i and '승차' in h[6+2*i] and '하차' in h[7+2*i] for i in range(24))
  usedRows=0
  for row in rows:
   if not row:continue
   assert int(row[0])==202500+month
   if not row[3].isdigit():continue
   code=int(row[3])
   if code not in picked or row[4].zfill(5)!=obs[code][0]:continue
   a=np.array(row[6:54],dtype='<u4')
   values[picked[code][0],month-1]+=a;usedRows+=1
   line=row[1].strip()
   if (code,line) in trips:trips[code,line][month-1]+=a[::2]
   if month==12 and 1<len(line)<=7 and all(c in glyph for c in line):routes[code][line]+=int(a.sum())
  monthly.append([month,usedRows,int(values[:,month-1].sum())]);print(monthly[-1],flush=True)
data=bytearray();report=[];counts=[0]*25
for code,(k,d,site,dist) in sorted(picked.items()):
 sums=values[k]
 if sums.sum()==0:continue
 x,y,label,t,j,cover=site
 ars,name,p,kind=obs[code]
 names=[n for n,v in routes[code].most_common(3) if v]
 counts[d]+=1
 peak=np.unravel_index(np.argmax(sums[:,::2]),(12,24))
 report.append([code,ars,name,d,t,j,[x,y],p,round(dist,3),names,int(peak[0])+1,int(peak[1]),int(sums[peak[0],peak[1]*2]),cover,kind,new[code][3]])
 data+=struct.pack('<ii2fB',code,int(ars),x,y,d+128*int(kind==new[code][3]=="중앙차로"))
 for i in range(3):
  name=names[i] if i<len(names) else ''
  data+=struct.pack('<B7H',len(name),*[glyph.index(c) for c in name.ljust(7)])
 data+=sums.tobytes()
assert len(data)==len(report)*(62+2304) and min(counts)>0
payload=struct.pack('<2I',0x51425531,len(report))+data
legfile=db/'Pulse/PerRoute.bin'
# Enforce the same 13 m limit used to align a shelter to the active door.
# Multiple legs can share a pair. Reject the pair if any of its origins fails.
graph=db/'transit.bin'
network=zlib.decompress(graph.read_bytes()[4:])
assert struct.unpack_from('<II',network)==(0x53425431,len(legs))
offset=8
excluded={}
for i,row in enumerate(legs):
 n,m,a,b=struct.unpack_from('<iiff',network,offset)
 offset+=16
 code,line=int(row[3]),row[1]
 if trips[code,line].any():
  points=np.frombuffer(network,'<f4',2*n,offset).reshape(-1,2).astype(float)
  dist=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(points,axis=0),axis=1))]
  def at(s):return np.array([np.interp(s,dist,column) for column in points.T])
  u=at(a+1.65)-at(a-1.65);u/=np.linalg.norm(u)
  door=at(a)+u*4.56+np.array([-u[1],u[0]])*2.39
  gap=math.dist(door,obs[code][2])
  if gap>=13 or math.dist(door,picked[code][2][:2])>=13:
   excluded[code,line]=[code,int(line),i,round(gap,3)]
 offset+=8*n+12*m
assert offset==len(network)
keys=sorted(k for k,n in trips.items() if n.sum() and k not in excluded)
buf=struct.pack('<ii',0x4c494e31,len(keys))+b''.join(struct.pack('<ii',node,int(name))+trips[node,name].tobytes() for node,name in keys)
legfile.write_bytes(struct.pack('<i',len(buf))+zlib.compress(buf,6))
print('Route pairs',len(keys),'of',len(trips))
file=db/'Pulse/Boardings.bin'
file.write_bytes(struct.pack('<I',len(payload))+zlib.compress(payload,6))
(ref/'Boardings.json').write_text(json.dumps(dict(sources=hashes,packed=sha(file),route_hash=sha(legfile),pairs=len(keys),excluded=list(excluded.values()),graph=sha(graph),labels=sha(db/"services.txt"),months=monthly,counts=counts,
 fields='node ars name district tile stop_index game_position surveyed_position offset_m december_routes peak_month peak_hour peak_boardings covered category2025 category2026'.split(),stops=report),ensure_ascii=False,separators=(',',':')))
print('District counts',counts,'largest boarding count',values.max(),'file',file.stat().st_size)
