from pathlib import Path
import json,sys,osmium,math
out=[]
for n in osmium.FileProcessor(sys.argv[1],osmium.osm.NODE):
 if n.tags.get('railway')!='subway_entrance':continue
 x=(n.location.lon-126.977)*111320*math.cos(math.radians(37.574));y=(37.574-n.location.lat)*111320
 if abs(x)<19500 and abs(y)<17000:out.append([n.id,round(x,2),round(y,2),n.tags.get('ref',''),n.tags.get('name','')])
Path(sys.argv[2]).write_text(json.dumps(out,ensure_ascii=False));print(len(out))
