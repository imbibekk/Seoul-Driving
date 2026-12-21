"""Verify bridge, barrier and landscape evidence around the reopened roads."""
import osmium,math,sys,json,hashlib
from pathlib import Path
X=111320*math.cos(math.radians(37.574))
areas=[(-2711,6330,740),(985,1448,219),(8770,9769,505),(888,5997,136),(-1825,5587,250)]
def local(x,y):
    return [i for i,(a,b,r) in enumerate(areas) if abs(x-a)<r and abs(y-b)<r]
def xy(loc):
    return [round((loc.lon-126.977)*X,3),round((37.574-loc.lat)*111320,3)]
rows={}
class Rail(osmium.SimpleHandler):
    def way(self,w):
        if not any(s in w.tags for s in ('railway','man_made','barrier','bridge','landuse','natural','leisure','embankment','highway','traffic_sign','bridge:structure','bridge:name','bridge:support')):
            return
        if not w.nodes or not w.nodes[0].location.valid():return
        p=xy(w.nodes[0].location)
        if not local(*p)and 'railway' not in w.tags and 'bridge' not in w.tags:return
        coords=[xy(u.location)for u in w.nodes if u.location.valid()]
        near=sorted(set(i for a in coords for i in local(*a)))
        if not near:return
        group={k:v for k,v in dict(w.tags).items() if k in ('railway','man_made','barrier','bridge','landuse','natural','leisure','embankment','highway','traffic_sign','bridge:structure','bridge:name','bridge:support','name','tracktype','layer','height','width','lanes','oneway','start_date','gauge','surface','bridge:movable','material','colour','maxheight','maxspeed','tunnel','access','vehicle','maxweight','bridge:material')}
        rows[w.id]=dict(area=near,date=str(w.timestamp)[:10],pts=coords,tags=group)
p=Path(sys.argv[1])
Rail().apply_file(str(p),locations=True,idx='flex_mem')
Path(sys.argv[2]).write_text(json.dumps(dict(pbf=hashlib.sha256(p.read_bytes()).hexdigest(),ways=rows),ensure_ascii=False,separators=(',',':'))+'\n')
print('Local features',len(rows))
