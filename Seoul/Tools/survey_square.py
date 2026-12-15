"""Recover plaza geometry omitted from street and building layers."""
import math,json,sys,osmium
from pathlib import Path
sx=111320*math.cos(math.radians(37.574))
def xy(lon,lat):return [round((lon-126.977)*sx,3),round((37.574-lat)*111320,3)]
nodes={};things=[]
for o in osmium.FileProcessor(sys.argv[1],osmium.osm.NODE|osmium.osm.WAY):
 if o.is_node():
  x,y=xy(o.location.lon,o.location.lat)
  if not(-210<x<185 and -285<y<545):continue
  nodes[o.id]=[x,y]
  if len(o.tags):things.append(['n'+str(o.id),dict(o.tags),[[x,y]]])
 else:
  if any(n.ref in nodes for n in o.nodes):
   things.append(['w'+str(o.id),dict(o.tags),[nodes.get(n.ref) for n in o.nodes]])
Path(sys.argv[2]).write_text(json.dumps(things,ensure_ascii=False))
print(len(things))
