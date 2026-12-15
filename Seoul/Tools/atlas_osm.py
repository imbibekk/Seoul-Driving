"""Extract geometry and public tags omitted from the original city export."""
import osmium,sys,json,math,collections,hashlib
from pathlib import Path
pbf,cache=map(Path,sys.argv[1:])
sx=111320*math.cos(math.radians(37.574))
def xy(o):return [round((o.lon-126.977)*sx,3),round((37.574-o.lat)*111320,3)]
def city(p):return -24000<p[0]<21500 and -16000<p[1]<17500
count=collections.Counter()
keys='name name:ko name:en building building:part building:levels building:material building:colour height min_height building:min_level roof:shape roof:colour roof:material roof:height roof:levels entrance surface level access natural amenity barrier leisure sport landuse highway area place material tourism historic garden:type man_made colour species genus circumference direction layer covered indoor footway width bridge tunnel railway public_transport water waterway lit wall fence_type'.split()
with (cache/'sites.jsonl').open('w') as f:
 for o in osmium.FileProcessor(str(pbf)).with_locations('flex_mem').with_filter(osmium.filter.KeyFilter('name','building','building:part','highway','leisure','landuse','railway','place','entrance','natural','amenity','barrier','tourism','historic','man_made','water')):
  if o.is_relation():continue
  if o.is_node():
   p=xy(o.location)
   if not city(p):continue
   pts=[p];kind='n'
  else:
   if not len(o.nodes) or not o.nodes[0].location.valid() or not city(xy(o.nodes[0].location)):continue
   pts=[xy(q.location) for q in o.nodes if q.location.valid()];kind='w'
   if len(pts)!=len(o.nodes):continue
  tags={k:v for k,v in o.tags if k in keys}
  if not tags:continue
  count[kind]+=1;f.write(json.dumps([kind+str(o.id),tags,pts],ensure_ascii=False,separators=(',',':'))+'\n')
print(count)
