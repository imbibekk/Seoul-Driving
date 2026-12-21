"""Extract the original tags for the broad service ways and both levels at Mokdong."""
from pathlib import Path
import osmium,sys,json
ids={46620928,173925500,220313332,220313357,255867474,264039962,264040011,344269413,378663562,380628636,380677244,468199876,468199884,468199885,469900276,601312747,601312752,601312755,614147219,615838645,664565816,910812595,910812596,1313988785,1320743226,1415849476,1442137506,1495048733,1133042770}|{1133042770,276663436,474529132,219812223,1432508676}
below={'nodes':{},'ways':{}}
class Reader(osmium.SimpleHandler):
 def way(self,w):
  if w.id in ids:
   # Keep tagged road attributes and references. Never use mapper identities.
   wanted={'lanes','lanes:forward','lanes:backward','width','highway','bridge','foot','access','surface','covered','tunnel','level','layer','service','oneway','parking','maxspeed','destination','name'}
   below['ways'][str(w.id)]={'date':str(w.timestamp)[:10],'nodes':[i.ref for i in w.nodes],'tags':{k:v for k,v in dict(w.tags).items() if k in wanted}}
 def node(self,n):
  if n.id==6218236534:below['nodes'][str(n.id)]=dict(n.tags)
Reader().apply_file(sys.argv[1])
Path(sys.argv[2]).write_text(json.dumps(below,ensure_ascii=False,indent=2)+'\n')
assert set(map(int,below["ways"]))==ids and "6218236534" in below["nodes"]
