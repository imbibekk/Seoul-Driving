"""Measure coverage inside official dong boundaries. Reconstruct district summaries from runtime stream manifests."""
from atlas_lib import *
import shapefile,gzip,pyproj
work=Path(sys.argv[2]);proof=root/'Reference/Real'
shape=shapefile.Reader(str(work/'zone.shp'));tr=pyproj.Transformer.from_crs((work/'zone.prj').read_text(),4326,always_xy=True)
def local(xy):
 a,b=tr.transform(*xy.T);return np.column_stack(((a-126.977)*111320*math.cos(math.radians(37.574)),(37.574-b)*111320))
zones=read(proof/'Pedestrians.json')['zones']
shapes=[]
for j,r in enumerate(shape.iterShapeRecords()):
 assert zones[j]['id']==r.record[0]
 poly=g.transform(g.geometry.shape(r.shape.__geo_interface__),local).buffer(0)
 shapes.append(poly)
 zones[j]['rings']=[np.round(g.get_coordinates(p.exterior)/50,1).tolist() for p in g.get_parts(poly.simplify(18))]
tree=g.STRtree(shapes)
build={}
with gzip.open(proof/'Applied.jsonl.gz','rt',encoding='utf8') as f:
 for s in f:
  t,i,z,l,r,n,c,h,fl,w,way,same,p=json.loads(s)
  build[t,i]=(1,int(n>0),int(w>=0))
counts=np.zeros((426,4),int)
def tally(batch):
 polygons=np.array([g.Polygon(x[-2],x[-1]) for x in batch])
 flags=~g.is_valid(polygons);polygons[flags]=g.buffer(polygons[flags],0)
 indices=np.full(len(batch),425,int)
 v,gids=tree.query(g.point_on_surface(polygons),predicate='within')
 indices[v]=gids
 data=[[1,*build.get((t,i),(0,0,0))] for t,i,*_ in batch]
 np.add.at(counts,indices,data)
part=[]
for r in load('blocks'):
 part.append(r)
 if len(part)==25000:tally(part);part=[]
if part:tally(part)
for z,c in zip(zones,counts):
 z['coverage']=c.tolist()
print('Total incl edges',counts.sum(axis=0),'beyond city',counts[-1],'zones reached',(counts[:-1]>0).sum(axis=0))
save(proof/'Areas.json',dict(columns=['base','register_layer','slopes','plates'],outside=counts[-1].tolist(),zones=zones))

extra=read(proof/'Towers.json')['records']
ids,vals=tree.query(g.points([r[-1] for r in extra]),predicate='within')
joined=set()
with gzip.open(proof/'Applied.jsonl.gz','rt',encoding='utf8') as f:
 for s in f:joined.add(tuple(json.loads(s)[:2]))
for z in zones:z['towerLevels']=z['estateLabels']=z['towerOnly']=0
for j,idx in zip(ids,vals):
 row=extra[j];z=zones[idx]
 z['towerLevels']+=int(row[4]>0);z['estateLabels']+=int(bool(row[7]));z['towerOnly']+=int(tuple(row[:2]) not in joined)
for z in zones:
 assert z['coverage'][0]>=z['coverage'][1]+z['towerOnly']
print('Extra inside boundaries',len(ids),'distinct additions',sum(z['towerOnly'] for z in zones))
save(proof/'Areas.json',dict(columns=['base','register_layer','slopes','plates'],outside=counts[-1].tolist(),zones=zones))
# Count base street-tree source points, crosswalk corrections and street centrelines in the same boundaries.
stems=[]
for t in tiles:
 data=zlib.decompress((db/(t+'.bin')).read_bytes()[4:])
 head=50816
 def readcount():
  global head
  n=struct.unpack_from('<i',data,head)[0];head+=4
  return n
 for _ in range(readcount()):
  nr,nv,nt=struct.unpack_from('<3i',data,head+8);head+=20+nr*4+nv*8+nt*4
 for _ in range(readcount()):head+=16+12*struct.unpack_from('<i',data,head+12)[0]
 n=readcount()
 if n:stems.extend(np.frombuffer(data,'<f4',n*3,head).reshape(-1,3)[:,:2].tolist())
def countpts(pts,field):
 ii,zz=tree.query(g.points(pts),predicate='within')
 assert len(ii)==len(np.unique(ii))
 c=np.bincount(zz,minlength=len(zones))
 for z,value in zip(zones,c):z[field]=int(value)
 print(field,len(pts),len(ii),int((c>0).sum()))
countpts(stems,'streetTrees')
countpts([r[5] for r in read(out/'Crosswalks.json')['rows']],'matchedCrossings')
countpts([r[4] for r in read(out/'Trees.json')],'extraTrees')
lines=np.array([g.LineString(r[-1]) for r in load('roads') if not (r[6]&1)])
polys=np.array(shapes)
ii,zz=tree.query(lines,predicate='intersects')
length=np.bincount(zz,weights=g.length(g.intersection(lines[ii],polys[zz])),minlength=425)
for z,l in zip(zones,length):z['roadMetres']=round(float(l))
print('Road centreline coverage',int((length>0).sum()),round(sum(length)))
save(proof/'Areas.json',dict(columns=['base','register_layer','slopes','plates'],outside=counts[-1].tolist(),zones=zones))
