"""Read explicit OSM tags lost in the game's original width and height conversions."""
from pathlib import Path
import osmium,sys,json,hashlib
ref,pbf,cache=map(Path,sys.argv[1:])
src=ref/'public/data/seoul'
rids=set();bids=set()
for f in src.glob('*_*.json'):
 data=json.loads(f.read_bytes())
 rids.update(r['id'] for r in data['roads'])
 bids.update(b['id'].split('-')[0] for b in data['buildings'] if str(b['id'])[0] in 'wr')
print(len(rids),len(bids),flush=True)
raw={};build={}
for item in osmium.FileProcessor(str(pbf),osmium.osm.WAY | osmium.osm.RELATION):
 if item.is_way() and item.id in rids:
  tags={k:v for k,v in item.tags if k in ['lanes','width','lanes:forward','lanes:backward','maxspeed','bridge','oneway','covered','tunnel','indoor','layer','name','surface','highway']}
  raw[str(item.id)]=tags
 else:
  k=('w' if item.is_way() else 'r')+str(item.id)
  if k in bids:build[k]={a:b for a,b in item.tags if a in ['height','building:levels','min_height','building:min_level','building','name']}
with pbf.open('rb') as f:sha=hashlib.file_digest(f,'sha256').hexdigest()
(cache/'osm.json').write_text(json.dumps(dict(roads=raw,buildings=build,sha256=sha),ensure_ascii=False))
print(len(raw),len(build),sha)
