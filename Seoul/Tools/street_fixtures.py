"""Build a metre-grid index of surveyed street objects and the five Red Road plazas.
Run with the same regional OSM snapshot and sites.jsonl as Tools/atlas_osm.py.
OSM data © OpenStreetMap contributors, ODbL 1.0. No near-road snapping.
"""
from pathlib import Path
import json, math, struct,sys,osmium,collections
root=Path(__file__).resolve().parents[1]
places=json.loads((root/'Reference/Atlas/Spaces.json').read_text())
red={i[2] for i in places if i[7].get('name')=='레드로드'}
assert len(red)==5
rings={p[0]:p[2] for p in map(json.loads,open(sys.argv[2])) if p[0] in red}
tags=['amenity=telephone','amenity=post_box','amenity=vending_machine','amenity=photo_booth','highway=street_lamp','amenity=clock','amenity=recycling','man_made=street_cabinet','advertising=column','amenity=parcel_locker','amenity=charging_station','amenity=compressed_air']
scale=111320*math.cos(math.radians(37.574))
rows=[]
class Features(osmium.SimpleHandler):
 def node(self,n):
  if not len(n.tags):return
  for t in n.tags:
   key=t.k+'='+t.v
   if key not in tags:continue
   if n.tags.get('indoor')=='yes' or n.tags.get('level','0') not in ('0','ground') or n.tags.get('location','') in ('indoor','underground'):return
   x=(n.location.lon-126.977)*scale;y=(37.574-n.location.lat)*111320
   if not (root/'Content/Metro'/f'{math.floor(x/1000)}_{math.floor(y/1000)}.bin').is_file():return
   rows.append([n.id,tags.index(key),round(x,3),round(y,3)])
   break
Features().apply_file(sys.argv[1])
rows.sort()
out=root/'Reference/Streets';out.mkdir(exist_ok=True)
(out/'Field.json').write_text(json.dumps(dict(attribution='© OpenStreetMap contributors, ODbL 1.0',source='https://www.openstreetmap.org/copyright',types=tags,nodes=rows,red_road=rings),separators=(',',':')))
with (root/'Source/Seoul/Private/StreetSurvey.inl').open('w') as f:
 print('// Generated from Reference/Streets/Field.json. © OpenStreetMap contributors, ODbL 1.0',file=f)
 print('static constexpr struct StreetPoint {double x,y;int code;} streetPoints[]={',file=f)
 for _,k,x,y in rows:print(f' {{{x},{y},{k}}},',file=f)
 print('};',file=f)
 for i,p in enumerate(rings.values()):
  print('static const P redPatch'+str(i)+'[]={'+','.join('P(%s,%s)'%tuple(a) for a in p)+'};',file=f)
print(len(rows),collections.Counter(i[1] for i in rows),[(a,len(b)) for a,b in rings.items()])
