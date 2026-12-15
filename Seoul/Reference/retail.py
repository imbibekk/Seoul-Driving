"""Run from the directory containing the same BBBike Seoul extract as extract.py."""
from pathlib import Path
import json,osmium
ids={10172773817,13380459014,13953793782,6411667544,6411666500,4759922321,13946953068,6411666016,6411665658,4366308196,11747581884,6411666015,13946954469}
out={}
class Shops(osmium.SimpleHandler):
 def node(self,n):
  if n.id not in ids:return
  x=(n.location.lon-126.9235)*88355+51.09
  y=(37.5555-n.location.lat)*110990+59.9
  out[str(n.id)]={'local':[round(.73*x-.683*y,3),round(.683*x+.73*y,3)],'name':n.tags.get('name',''),'category':n.tags.get('shop') or n.tags.get('amenity') or n.tags.get('tourism')}
Shops().apply_file('Seoul.osm.pbf',filters=[osmium.filter.KeyFilter('name')])
assert len(out)==len(ids)
Path(__file__).with_name('frontage.json').write_text(json.dumps(out,indent=1,ensure_ascii=False))
