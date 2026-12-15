"""Confirm the pedestrian-light projection and place measured objects. Keep geometry and calibration provenance separate."""
import math,io,sys,csv,struct,collections,json,zipfile,shapefile,openpyxl,hashlib
import numpy as np,shapely as g
from pyproj import CRS,Transformer
from pathlib import Path
src=Path(sys.argv[1]).resolve();ref=Path(sys.argv[2])/'public/data'
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';out=root/'Reference/Pulse'
def csvrows(name):
 with (src/name).open(encoding='cp949',errors='replace') as f:
  it=csv.reader(f);next(it);yield from it
def xy(lon,lat):return (round((float(lon)-126.977)*111320*math.cos(math.radians(37.574)),3),round((37.574-float(lat))*111320,3))
def core(p):return abs(p[0])<650 and abs(p[1])<850
def key(p):return '%d_%d'%(math.floor(p[0]/1000),math.floor(p[1]/1000))
def game(p):return (db/(key(p)+'.bin')).exists()
stats={}
z=zipfile.ZipFile(src/'cross.zip');w=zipfile.ZipFile(io.BytesIO(z.read(next(k for k in z.namelist() if k.startswith('A057_L')))))
get=lambda ext:w.read('A057_L.'+ext)
assert CRS(get('prj').decode()).to_epsg()==5186
trans=Transformer.from_crs(5186,4326,always_xy=True)
r=shapefile.Reader(**{k:io.BytesIO(get(k)) for k in ('shp','shx','dbf')},encoding='cp949',encodingErrors='ignore')
fixed=np.array([[x,y] for typ,x,y in r.iterRecords(fields=['SNLP_KND_C','XCE','YCE']) if typ==7 and x and y])
lampbook=src.parent/'place-audit/walklights.xlsx'
raw=np.array([(float(x),float(y)) for _,_,x,y,_ in openpyxl.load_workbook(lampbook,read_only=True,data_only=True).active.iter_rows(min_row=2,values_only=True) if x and y])
coincident=len(set(map(tuple,fixed.round(2)))&set(map(tuple,raw.round(2))))
print('Same pole location, cm precision',coincident,flush=True)
assert coincident>11000
points=sorted({xy(*trans.transform(x,y)) for x,y in raw})
pts=g.points(points);idx=g.STRtree(pts)
cross=np.frombuffer((db/'crossings.bin').read_bytes(),'<f4',offset=8).reshape(-1,9)
edges=[]
for i,(x,y,u,v,h,depth,exitL,exitR,signal) in enumerate(cross):
 if signal<=1.5:continue
 origin=np.array([x,y]);dir=np.array([u,v]);side=np.array([-v,u])
 for k,sign in enumerate([-1,1]):
  target=origin+sign*(side*(h+.48)+dir*2.52)
  for j in idx.query(g.Point(target),predicate='dwithin',distance=6.5):
   d=points[j]-origin;across=sign*d.dot(side);along=sign*d.dot(dir)
   if h+.16<=across<=h+3.8 and 1.52<=abs(along)<=5.2:
    edges.append((float(np.linalg.norm(points[j]-target)),2*i+k,int(j)))
used=set();pairs={}
for score,target,j in sorted(edges):
 if j in used or target in pairs:continue
 used.add(j);pairs[target]=points[j]
lamps=[]
for t in csvrows(src.parent/'place-audit/lamps.csv'):
 if t[1] and t[2]:
  p=xy(t[2],t[1])
  if game(p) and not any(k in t[0] for k in ['터널','지하','교량','대교','고가','램프','교차로내부']):lamps.append(p)
lamps=sorted(set(lamps))
# Same species, one-to-one, sub-metre agreement in the older Jung-gu register. No relocation to old positions.
inventory=collections.defaultdict(list);groups=collections.defaultdict(list)
codes={'은행나무':0,'양버즘나무':1,'느티나무':2,'왕벚나무':3,'이팝나무':4,'소나무':5,'회화나무':6}
for t in csvrows('OA-1325.csv'):
 try:p=xy(t[29],t[30]);h,d,b=map(float,[t[3],t[13],t[15]]);c=codes[t[28]]
 except (ValueError,KeyError,IndexError):continue
 if 2.5<=h<=25 and 5<=d<=80 and 1.5<=b<=15 and t[16]=='0':
  inventory[key(p)].append([*p,c,h,d,b]);groups[c].append([h,d,b])
dimensions=[];sourcepairs=[]
for k,items in inventory.items():
 path=ref/'seoul'/(k+'.json')
 if not path.exists():continue
 fresh=np.asarray(json.load(path.open()).get('streetTrees',[]))
 if not len(fresh):continue
 tree=g.STRtree(g.points(fresh[:,:2]));links=[]
 for x,y,c,h,d,b in items:
  if c==6:continue
  cand=tree.query(g.Point(x,y),predicate='dwithin',distance=.95)
  if len(cand)!=1:continue
  j=int(cand[0]);a,v,code=fresh[j]
  if c==code:links.append([j,float(a),float(v),h,d,b])
 counts=collections.Counter(q[0] for q in links)
 dimensions.extend([row[1:] for row in links if counts[row[0]]==1])
typical={c:np.median(v,axis=0).tolist() for c,v in groups.items()}
exits=json.load((src/'exits.json').open());stations=json.load((out/'Stations.json').open())
sp=g.points([s['xy'] for s in stations]);si=g.STRtree(sp);entry=[]
for node,x,y,number,name in exits:
 p=g.Point(x,y);i=int(si.nearest(p));d=p.distance(sp[i])
 if d>260:continue
 entry.append([x,y,i])
# The application centre is the station, while entrance points influence direction only.
stats.update(confirmed_to_cm=coincident,signal_points=len(points),active_crossing_banks=len(pairs),central_banks=sum(core(p) for p in pairs.values()),central_points=sum(map(core,points)),surface_light_candidates=len(lamps),tree_dimensions=len(dimensions),median_height_dbh_crown=typical,tree_samples={i:len(v)for i,v in groups.items()},exits=len(entry))
print(stats,flush=True)
with (db/'Pulse/Sites.bin').open('wb') as f:
 f.write(struct.pack('<6i',0x53544531,len(points),len(pairs),len(lamps),len(dimensions),len(entry)))
 for p in points:f.write(struct.pack('<ff',*p))
 for bank,p in sorted(pairs.items()):f.write(struct.pack('<iff',bank,*p))
 for p in lamps:f.write(struct.pack('<ff',*p))
 for d in dimensions:f.write(struct.pack('<5f',*d))
 for d in entry:f.write(struct.pack('<ffi',*d))
 for i in range(7):f.write(struct.pack('<3f',*typical[i]))
stats['hashes']={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in [src/'cross.zip',lampbook,src.parent/'place-audit/lamps.csv',src/'OA-1325.csv',src/'exits.json',db/'crossings.bin']}
(out/'Sites.json').write_text(json.dumps(stats,ensure_ascii=False,indent=1))
