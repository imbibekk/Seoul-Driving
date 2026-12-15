"""Extract the public attributes needed by survey.py. Input directories contain the original MOLIT and ITS shapefiles."""
import shapefile,sys,math,hashlib,json
import numpy as np
from pathlib import Path
from pyproj import Transformer
import shapely as g
from shapely.geometry import shape
src,cache=map(Path,sys.argv[1:3]);cache.mkdir(exist_ok=True)
sx=111320*math.cos(math.radians(37.574))
toXY=Transformer.from_crs(5186,4326,always_xy=True)
def local(coords):
 a,b=toXY.transform(*coords.T);return np.column_stack(((a-126.977)*sx,(37.574-b)*111320))
versions={}
for road,file in [(True,src/'opendata/nodelink/x/MOCT_LINK.shp'),(False,next((src/'gis-building-raw').glob('AL_D010_11*.shp')))]:
 key='roads' if road else 'buildings'
 r=shapefile.Reader(str(file),encoding='cp949' if road else 'euc-kr')
 fields=['LINK_ID','LANES','ROAD_NAME','MAX_SPD','ROAD_TYPE','ROAD_USE','UPDATEDATE'] if road else ['A0','A9','A13','A16','A24','A26']
 with (cache/(key+'.jsonl')).open('w') as fp:
  n=0
  for sr in r.iterShapeRecords(bbox=[177000,532000,219000,571000],fields=fields):
   d=sr.record.as_dict()
   if road:
    if not d['LANES'] or not d['ROAD_NAME'] or not d['MAX_SPD']:continue
    if len(sr.shape.points)<2:continue
    p=g.LineString(sr.shape.points)
    props=[d[f] for f in fields]
   else:
    if not (d['A16'] or d['A26']):continue
    if len(sr.shape.points)<4:continue
    p=shape(sr.shape.__geo_interface__)
    props=[d[f] for f in fields]
   coords=g.transform(p,local)
   fp.write(json.dumps([sr.record.oid,props,g.to_wkb(coords,hex=True)],ensure_ascii=False)+'\n')
   n+=1
   if n%100000==0:print(key,n,flush=True)
 print(key,n,'records',flush=True)
 for ext in ('.shp','.dbf','.shx','.prj'):
  path=file.with_suffix(ext)
  if path.exists():
   with path.open('rb') as f:versions[path.name]=hashlib.file_digest(f,'sha256').hexdigest()
(cache/'sources.json').write_text(json.dumps(versions,indent=1))
