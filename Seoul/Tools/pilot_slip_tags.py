"""Read the independent access and width tags before admitting a slip road."""
from pathlib import Path
import hashlib,json,sys
import osmium
pbf=Path(sys.argv[1])
extra={516174751,204781411,1219105481,413953596,525856592,282907472,359930726,228476234}
wanted={'highway','name','width','width:carriageway','maxwidth','maxwidth:physical','lanes','lanes:forward','lanes:backward','layer','bridge','tunnel','covered','oneway','maxheight','motorcar','motor_vehicle','vehicle','access','motor_vehicle:conditional','motorcar:conditional','vehicle:conditional','access:conditional','oneway:motor_vehicle','oneway:motorcar','maxspeed','destination','barrier','construction','junction'}
links={}
class Reader(osmium.SimpleHandler):
    def way(self,w):
        k=w.tags.get('highway','')
        if w.id not in extra and k not in ('primary_link','trunk_link','motorway_link','secondary_link','tertiary_link'):
            return
        links[w.id]=[str(w.timestamp)[:10],[v.ref for v in w.nodes],{k:v for k,v in dict(w.tags).items() if k in wanted}]
Reader().apply_file(str(pbf))
record=dict(pbf=hashlib.sha256(pbf.read_bytes()).hexdigest(),links=links)
Path(sys.argv[2]).write_text(json.dumps(record,ensure_ascii=False,sort_keys=True,separators=(',',':'))+'\n')
print('Reviewed OSM tags on',len(links),'roads')
