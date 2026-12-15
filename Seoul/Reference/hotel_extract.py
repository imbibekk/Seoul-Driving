"""Read unambiguous height tags for ways in the modeled downtown area."""
import osmium as osm
import json,hashlib,sys
from pathlib import Path
folder=Path(__file__).resolve().parent
source=Path(sys.argv[1])
data=json.loads((folder/'hongdae.json').read_text())
assert hashlib.sha256(source.read_bytes()).hexdigest()==data['sha256']
def near(a,b):
 x=a+51.09;y=b+59.9
 return -360<=.73*x-.683*y<=345 and -255<=.683*x+.73*y<=415
ids={i for p,l,i,k in data['buildings'] if any(near(x,y) for x,y in p)}
rows={}
class Heights(osm.SimpleHandler):
 def way(self,w):
  if w.id not in ids:return
  h=w.tags.get('height','').strip().rstrip('m').strip()
  if not h.replace('.','',1).isnumeric() or not 3<float(h)<250:return
  rows[w.id]=float(h)
Heights().apply_file(str(source),filters=[osm.filter.KeyFilter('height')])
print(len(rows),rows)
(folder/'heights.json').write_text(json.dumps(dict(source=data['source'],sha256=data['sha256'],metres=rows),sort_keys=True,indent=1))
