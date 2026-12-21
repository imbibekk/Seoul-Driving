"""Extract complete speed-related way tags, including conditional limits."""
import json,sys,osmium,hashlib
from pathlib import Path
p=Path(sys.argv[1]);data={}
for w in osmium.FileProcessor(str(p),osmium.osm.WAY):
    if 'maxspeed' not in w.tags:continue
    d={k:v for k,v in dict(w.tags).items() if 'speed' in k or 'conditional' in k or k in ('name','highway','access','oneway','tunnel','bridge','indoor','layer','junction','area','covered','construction','motor_vehicle')}
    data[w.id]=d
Path(sys.argv[2]).write_text(json.dumps(dict(source=hashlib.sha256(p.read_bytes()).hexdigest(),ways=data),ensure_ascii=False))
print(len(data))
