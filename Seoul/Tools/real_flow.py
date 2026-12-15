"""Local 2025 population weights. Match 425 administrative dongs by ID. Output quarterly, not synthetic hourly records."""
from atlas_lib import *
import shapefile,zipfile,csv,pyproj
work=Path(sys.argv[2]);proof=root/'Reference/Real'
with zipfile.ZipFile(work/'boundary.zip') as archive:
 for info in archive.infolist():
  if Path(info.filename).suffix in ('.shp','.dbf','.shx','.prj','.cpg'):
   (work/('zone'+Path(info.filename).suffix)).write_bytes(archive.read(info))
src=shapefile.Reader(str(work/'zone.shp'))
tr=pyproj.Transformer.from_crs((work/'zone.prj').read_text(),4326,always_xy=True)
def to_local(xy):
 a,b=tr.transform(*xy.T);return np.column_stack(((a-126.977)*111320*math.cos(math.radians(37.574)),(37.574-b)*111320))
ids=[];shapes=[];names=[];sq=[]
for item in src.iterShapeRecords():
 code,label,_,_,area=item.record
 ids.append(code);names.append(label);sq.append(area)
 shape=g.geometry.shape(item.shape.__geo_interface__)
 shapes.append(g.transform(shape,to_local).buffer(0))
assert len(set(ids))==len(ids)==425 and min(sq)>0
flow={}
with (work/'people.csv').open(encoding='cp949',newline='') as f:
 reader=csv.reader(f);hdr=next(reader)
 for r in reader:
  if not r[0].startswith('2025'):continue
  q=int(r[0][-1])-1;ix=ids.index(r[1])
  assert (ix,q) not in flow
  value=[int(r[3])]+list(map(int,r[12:25]))
  assert min(value)>0 and abs(sum(value[1:7])-value[0])<9 and abs(sum(value[7:])-value[0])<9
  flow[ix,q]=value
assert len(flow)==1700
# Counts for a time band and a weekday are separate marginals. Normalize band length and days per quarter.
import datetime
weeks=np.zeros((4,7))
for j in range(365):
 day=datetime.date(2025,1,1)+datetime.timedelta(days=j)
 weeks[(day.month-1)//3,day.weekday()]+=1
v=np.array([[flow[i,q] for q in range(4)] for i in range(len(ids))],float)
days=weeks.sum(1)
density=v[:,:,1:7]/np.array([6,5,3,3,4,3])/days[None,:,None]/np.asarray(sq)[:,None,None]
median=np.median(density)
weekday=v[:,:,7:]/weeks[None,:,:]*days[None,:,None]/v[:,:,:1]
channels=np.concatenate((density/median,weekday),axis=2)
# Preserve a direct index for each 10 m grid cell, using its centre. Outside Seoul is zero.
shapes=np.array(shapes);g.prepare(shapes);tree=g.STRtree(shapes)
x,y=np.meshgrid(np.arange(5.,1000.,10),np.arange(5.,1000.,10))
buf=bytearray(struct.pack('<iii',0x50504c31,425,len(tiles)))
buf+=channels.astype('<f4').tobytes()
districtIndex=gu(g.get_coordinates(g.point_on_surface(shapes)))
hit=np.zeros(426,int)
for tilekey in tiles:
 tx,ty=map(int,tilekey.split('_'));xx=x+tx*1000;yy=y+ty*1000
 a=np.zeros(x.shape,dtype='<u2')
 for j in tree.query(g.box(tx*1000,ty*1000,tx*1000+1000,ty*1000+1000)):
  a[g.contains_xy(shapes[j],xx,yy)]=j+1
 hit+=np.bincount(a.ravel(),minlength=426)
 buf+=struct.pack('<ii',tx,ty)+a.tobytes()
assert min(hit[1:])>0 and min(districtIndex)>=0
(db/'Neighborhoods.bin').write_bytes(buf)
save(proof/'Pedestrians.json',dict(data='https://data.seoul.go.kr/dataList/OA-22178/S/1/datasetView.do',regions='https://data.seoul.go.kr/dataList/OA-22160/S/1/datasetView.do',sha256={p:sha(work/p) for p in ['boundary.zip','people.csv']},built_sha256=hashlib.sha256(buf).hexdigest(),fields=[hdr[3]]+hdr[12:25],median=median,weekdays=weeks.tolist(),zones=[dict(id=code,dong=names[j],area=sq[j],district=int(districtIndex[j]),cells=int(hit[j+1]),quarters=v[j].astype(int).tolist()) for j,code in enumerate(ids)]))
print('2025 zones',len(ids),'districts',len(set(districtIndex)),'cells',sum(hit[1:]),'range',channels.min(),channels.max())
