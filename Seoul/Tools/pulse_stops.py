"""Recover explicit stop facilities from the same OSM extract as Seoul Drive. No tag means no override."""
import math,osmium,sys,struct,json,collections
from pathlib import Path
root=Path(__file__).resolve().parents[1];rows=[]
for node in osmium.FileProcessor(sys.argv[1],osmium.osm.NODE):
 t=node.tags
 if t.get('highway')!='bus_stop' and not (t.get('public_transport')=='platform' and t.get('bus')=='yes'):continue
 def flag(key):return {'yes':1,'no':-1}.get(t.get(key),0)
 values=list(map(flag,['shelter','bench','lit','tactile_paving']))
 if not any(values):continue
 x=(node.location.lon-126.977)*111320*math.cos(math.radians(37.574));y=(37.574-node.location.lat)*111320
 if abs(x)<19500 and abs(y)<17000:rows.append([node.id,round(x,2),round(y,2),*values])
(root/'Reference/Pulse/Platforms.json').write_text(json.dumps(rows,separators=(',',':')))
with (root/'Content/Metro/Pulse/Stops.bin').open('wb') as f:
 f.write(struct.pack('<i',len(rows)))
 for r in rows:f.write(struct.pack('<ff4i',*r[1:]))
print('Stop observations',len(rows),sum(1 for p in rows if abs(p[1])<650 and abs(p[2])<850))
