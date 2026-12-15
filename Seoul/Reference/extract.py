"""Extract public OSM features from the Seoul BBBike PBF into local game coordinates."""
import osmium as osm
import json, hashlib, math, collections
from pathlib import Path
source=Path('Seoul.osm.pbf')
def coords(loc):
 return [round((loc.lon-126.9235)*88355,2),round((37.5555-loc.lat)*110990,2)]
def inside(p,b=1690):return max(map(abs,p))<b
B=[];R=[];green=[];skyline=[]
sites={};exits=[];stops=[];crossings=[];shops=[];stations=[]
categories={'convenience':0,'cafe':1,'restaurant':2,'clothes':3,'pharmacy':4,'fast_food':5,'nightclub':6,'bakery':7,'music':8}
class Features(osm.SimpleHandler):
 def node(self,n):
  pos=coords(n.location)
  if not inside(pos):return
  t=n.tags
  if n.id in [4927966778,4927966777,4162320389]:
   sites[str(n.id)]=dict(point=pos,name=t.get('name'),english=t.get('name:en'))
  if t.get('highway')=='crossing':crossings.append(pos)
  if t.get('highway')=='bus_stop':stops.append([*pos,t.get('name',''),list(dict.fromkeys(k.strip() for k in t.get('route_ref','').split(';') if k.strip())),t.get('shelter')=='yes'])
  kind=t.get('shop') or t.get('amenity')
  if kind in categories:shops.append([*pos,categories[kind]])
  if t.get('railway')=='subway_entrance' and t.get('ref','').isdigit():exits.append([*pos,int(t['ref'])])
  if t.get('railway')=='station' and t.get('name'):stations.append([*pos,t.get('name'),t.get('name:en'),t.get('ref')])
 def way(self,w):
  t=w.tags
  if len(w.nodes)<2:return
  h=t.get('highway')
  building=t.get('building')
  natural=t.get('natural')
  vegetation=t.get('leisure')=='park' or natural in ('wood','water','grassland') or t.get('landuse') in ('grass','forest')
  if not (building or vegetation or h):return
  if not w.nodes[0].location.valid():return
  a,b=coords(w.nodes[0].location)
  far=bool(building) and -5200<a<3800 and 1800<b<5000
  if not far and max(abs(a),abs(b))>2600 and len(w.nodes)<10:return
  p=[coords(n.location) for n in w.nodes if n.location.valid()]
  if far and len(p)>3 and p[0]==p[-1]:
   l=t.get('building:levels','0')
   h=t.get('height','0').strip(' m')
   h=float(h) if h.replace('.','',1).isdigit() and h!='.' else 0
   if h<5 and l.isnumeric():h=int(l)*3.2
   if h>=25 or (not h and building=='apartments'):
    xx,zz=zip(*p)
    width=max(xx)-min(xx);depth=max(zz)-min(zz)
    if 7<width<210 and 7<depth<210:
     skyline.append([round(min(xx)+width/2),round(min(zz)+depth/2),round(width),round(depth),round(h or 42)])
  if not any(inside(q) for q in p) or len(p)<2:return
  if p[0]==p[-1] and len(p)>3:
   if building and building not in ('roof','no','bridge'):
    l=t.get('building:levels','')
    B.append([p[:-1],int(l) if l.isnumeric() else 0,w.id,building])
   if vegetation and all(inside(q,3500) for q in p):green.append([p[:-1],natural or 'park',t.get('name','')])
  if h in 'residential secondary primary tertiary service secondary_link primary_link pedestrian busway footway unclassified living_street path cycleway'.split() and not t.get('tunnel'):
   width={'primary':14,'secondary':12,'tertiary':10,'residential':6,'pedestrian':6,'footway':2,'path':2,'cycleway':2}.get(h,4)
   if t.get('lanes','').isdigit() and h!='primary':width=max(4,int(t['lanes'])*3.2)
   if t.get('oneway')=='-1':p.reverse()
   R.append([p,width,t.get('name',''),t.get('oneway') in ('yes','1','-1','true'),w.id,h,t.get('bridge','no')!='no'])
handler=Features()
# KeyFilter avoids calling into Python for untagged nodes, while the location
# handler still indexes coordinates needed to assemble each way.
handler.apply_file(str(source),locations=True,filters=[osm.filter.KeyFilter('building','natural','leisure','landuse','shop','tourism','amenity','highway','railway')])
assert len(sites)==3 and len(B)>2000 and len(R)>1000
print(len(B),sum(bool(l) for p,l,i,k in B),len(R),len(stops),len(exits),len(crossings),len(shops),len(green))

print(collections.Counter(k for p,l,i,k in B).most_common(12))
# North bank of the Han River, OSM relation 152336.
bank=[]
class Bank(osm.SimpleHandler):
 def way(self,w):
  bank.extend(coords(n.location) for n in w.nodes if n.location.valid() and inside(coords(n.location),2400))
Bank().apply_file(str(source),locations=True,filters=[osm.filter.IdFilter([414371705])])
assert min(q[0] for q in bank)<-1500 and max(q[0] for q in bank)>1500
data=dict(skyline=skyline,bank=bank,sites=sites,buildings=B,roads=R,exits=exits,stops=stops,crossings=crossings,retail=shops,green=green,stations=stations,source='https://download.bbbike.org/osm/bbbike/Seoul/Seoul.osm.pbf',sha256=hashlib.sha256(source.read_bytes()).hexdigest())
Path('hongdae.json').write_text(json.dumps(data,ensure_ascii=False,separators=(',',':')))
