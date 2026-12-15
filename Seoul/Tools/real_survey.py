"""Match MOLIT cadastral geometry to all base models including OSM. Compare both areas and the original shape number."""
from atlas_lib import *
import shapefile,pyproj
work=Path(sys.argv[2])
src=next(Path(sys.argv[3]).glob('AL_D010_11_*shp'))
f=shapefile.Reader(str(src),encoding='cp949',encodingErrors='replace')
tr=pyproj.Transformer.from_crs(5186,4326,always_xy=True)
sx=111320*math.cos(math.radians(37.574))
if not (work/'shapes').exists():
 with (work/'survey').open('w') as o,(work/'shapes.tmp').open('w') as shape:
  for sr in f.iterShapeRecords(fields=['A0','A2','A4','A5','A9','A11','A13','A14','A16','A25','A26','A27']):
   r=sr.record
   o.write(json.dumps(list(r),ensure_ascii=False)+'\n')
   s=sr.shape
   if len(s.points)<3:shape.write('POLYGON EMPTY\n');continue
   a,b=tr.transform(*zip(*s.points))
   xy1=[((x-126.977)*sx,(37.574-y)*111320) for x,y in zip(a,b)]
   parts=list(s.parts)+[len(xy1)]
   rings=[xy1[i:j] for i,j in zip(parts,parts[1:]) if j-i>=3]
   shape.write((g.Polygon(rings[0],rings[1:]).wkb_hex if rings else 'POLYGON EMPTY')+'\n')
 (work/'shapes.tmp').rename(work/'shapes')
print('Register geometry ready')
a0=np.asarray([json.loads(x)[0] for x in (work/'survey').open()])
sq=g.from_wkb([s.strip() if s[0]!='P' else g.Polygon().wkb_hex for s in (work/'shapes').open()])
bad=~g.is_valid(sq);sq[bad]=g.buffer(sq[bad],0)
tree=g.STRtree(sq)
def match(rows,o):
 polys=np.array([g.Polygon(r[-2],r[-1]) for r in rows])
 bad=~g.is_valid(polys);polys[bad]=g.buffer(polys[bad],0)
 pt=g.point_on_surface(polys)
 zone=gu(g.get_coordinates(pt))
 a,b=tree.query(pt,predicate='within')
 ids=np.asarray([int(r[2][1:].split('-')[0]) if r[2].startswith('g') else -1 for r in rows])
 isgis=ids[a]>=0
 mask=((~isgis)|(a0[b]==ids[a]))&(zone[a]>=0)
 a,b=a[mask],b[mask]
 overlap=g.area(g.intersection(sq[b],polys[a]))
 fit=overlap/np.maximum(g.area(sq[b]),g.area(polys[a]))
 for j in np.flatnonzero(fit>=np.where(ids[a]<0,.83,.92)):
  k=a[j];t,i,tag,h,kind,fl,known,name,typ,ring,holes=rows[k]
  o.write(json.dumps([t,i,tag,h,kind,fl,known,int(zone[k]),int(b[j]),round(float(fit[j]),4)],ensure_ascii=False)+'\n')
with (work/'links').open('w') as o:
 chunk=[]
 for r in load('blocks'):
  if r[4] in (4,5):continue
  chunk.append(r)
  if len(chunk)>=16000:match(chunk,o);chunk=[]
 if chunk:match(chunk,o)
print('Matched candidates',sum(1 for s in (work/'links').open()))
save(work/'raw.json',dict(geometry={str(p.name):sha(p) for p in sorted(src.parent.glob(src.stem+'.*'))}))
