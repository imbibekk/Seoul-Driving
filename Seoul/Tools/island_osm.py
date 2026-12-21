"""Extract mapped public transport platforms and island boundaries from a regional OSM snapshot."""
from pathlib import Path
import osmium,sys,math,json
xscale=111320*math.cos(math.radians(37.574))
class Platforms(osmium.SimpleHandler):
 def __init__(self):
  super().__init__();self.f=[]
 def way(self,w):
  if not (w.tags.get('public_transport')=='platform' or w.tags.get('highway')=='platform' or w.tags.get('area:highway')=='traffic_island'):return
  if w.tags.get('railway') in ('platform','station') or w.tags.get('train')=='yes' or w.tags.get('subway')=='yes':return
  if not all(n.location.valid() for n in w.nodes):return
  ring=[[round((n.lon-126.977)*xscale,3),round((37.574-n.lat)*111320,3)] for n in w.nodes]
  self.f.append([w.id,ring,w.tags.get('name',''),w.tags.get('bus',''),w.tags.get('highway','')])
out=Platforms()
out.apply_file(sys.argv[1],locations=True)
Path(sys.argv[2]).write_text(json.dumps(out.f,ensure_ascii=False))
print('OSM outlines',len(out.f),sum(r[1][0]==r[1][-1] for r in out.f if r[1]))
