"""Match previously estimated OSM blocks to individual registered buildings. Cross-check order against the actual game bytes."""
import math,sys,struct,json,collections,zlib,hashlib
from pathlib import Path
import numpy as np,shapely as g
from shapely.geometry import Polygon
src,cache=map(Path,sys.argv[1:3]);src=src/'public/data'
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';out=root/'Reference/Survey'
osm=json.loads((cache/'osm.json').read_bytes());reg=[];geoms=[]
for line in (cache/'buildings.jsonl').open():
 i,row,poly=json.loads(line);geoms.append(poly);reg.append((i,row))
geom=g.from_wkb(geoms);del geoms
invalid=~g.is_valid(geom);geom[invalid]=g.buffer(geom[invalid],0)
tree=g.STRtree(geom)
print('Footprints with usable attributes',len(reg),flush=True)
core=collections.defaultdict(list)
for b in json.loads((src/'gwanghwamun.json').read_bytes())['buildings']:
 if b['id']==170199440 or len(b['ring'])<3:continue
 p=Polygon(b['ring']).representative_point()
 if abs(p.x)<650 and abs(p.y)<850:core[f'{math.floor(p.x/1000)}_{math.floor(p.y/1000)}'].append(b)
matches=[];roads=[];counts=collections.Counter()
for path in sorted(db.glob('*[0-9]_*[0-9].bin')):
 key=path.stem;tile=json.loads((src/'seoul'/(key+'.json')).read_bytes())
 data=zlib.decompress(path.read_bytes()[4:]);pos=50816
 def fetch(fmt):
  global pos
  a=struct.unpack_from('<'+fmt,data,pos);pos+=struct.calcsize('<'+fmt);return a
 nb=fetch('i')[0];index=0
 for b in tile['buildings']+core[key]:
  tag=str(b['id'])
  if tag in ('w914963586-0','w64989671-0','r16474080-0'):continue
  old,kind,nr,nv,nt=fetch('fiiii');pos+=nr*4
  i=index;index+=1
  vertices=pos;pos+=nv*8+nt*4
  if tag.startswith('g') or kind in (4,5) or b.get('palace') or b['type']=='city_gate':continue
  assert abs(old-b['height'])<.01 and math.dist(struct.unpack_from('<ff',data,vertices),b['ring'][0])<.01,(key,i,tag,old,b['height'])
  coreblock=type(b['id'])==int
  raw=osm['buildings'].get(tag.split('-')[0],{})
  # These central records have mapped heights which disagree with the register.
  # Require a named, manually checked building and matching shape record to override them.
  anchors={'141957171':3725,'141957176':3738,'196076050':3466,'142096702':3747,'196077510':4502,'141957150':4416}
  if (coreblock and b['heightKnown'] and tag not in anchors) or 'height' in raw or 'min_height' in raw or 'building:min_level' in raw:continue
  if tag not in anchors and b['heightKnown'] and not str(raw.get('building:levels','')).isdigit():continue
  counts['eligible']+=1
  p=Polygon(b['ring'],b.get('holes') or [])
  if not p.is_valid:p=p.buffer(0)
  if p.area<15:continue
  candidates=tree.query(p)
  if not len(candidates):continue
  overlap=g.area(g.intersection(geom[candidates],p));best=overlap.argmax();ix=candidates[best]
  rowid,(a0,use,approved,metres,label,floors)=reg[ix];metres=float(metres or 0);floors=int(floors or 0)
  ratioA=overlap[best]/p.area;ratioB=overlap[best]/max(.001,geom[ix].area)
  if min(ratioA,ratioB)<.72 or overlap.sum()-overlap[best]>.14*p.area:continue
  if tag in anchors:assert rowid==anchors[tag] and min(ratioA,ratioB)>.76
  if kind==3 and use!='공동주택':continue
  level=int(raw.get('building:levels',0) or 0) if str(raw.get('building:levels',0)).isdigit() else 0
  if level and floors and abs(level-floors)>1:continue
  if level and not floors:floors=level
  if floors<0 or floors>99:continue
  exact=2.9<=metres<=390 and (2.4<=metres/max(1,floors)<=6.8 if floors else 4<=metres<=95)
  if not exact and not(1<=floors<=45 and not b['heightKnown'] and metres<=0):continue
  new=round(metres if exact else floors*3.25,2)
  if abs(old-new)<.19:continue
  if b['heightKnown'] and not .67<new/old<1.6:continue
  x,y=p.centroid.coords[0]
  if 28<x<125 and 275<y<410:continue
  matches.append(dict(tile=key,index=i,feature=tag,pos=[round(x,2),round(y,2)],district_core=coreblock,name=b.get('name') or label or '',area=round(p.area,1),previous=round(old,2),height=new,floors=floors,method='register' if exact else 'storeys',record=rowid,source_id=a0,use=use,overlap=[round(ratioA,4),round(ratioB,4)]))
 assert index==nb
 rr=[r for r in tile['roads'] if len(r['points'])>=2]
 assert fetch('i')[0]==len(rr)
 for i,r in enumerate(rr):
  w,flags,lanes,n=fetch('fiii');pos+=n*12
  if flags&3 or r.get('layer',0) or r['kind'] not in ['motorway','trunk','primary','secondary','tertiary','residential','unclassified','living_street','service','motorway_link','trunk_link','primary_link','secondary_link','tertiary_link']:continue
  roads.append([key,i,round(w,3),lanes,r])
ids=collections.Counter(row['record'] for row in matches)
result=[m for m in matches if ids[m['record']]==1]
print(counts,len(result),collections.Counter((row['district_core'],row['method']) for row in result),len(roads))
(out/'Buildings.json').write_text(json.dumps(result,ensure_ascii=False,separators=(',',':')))
(cache/'roadlist.json').write_text(json.dumps(roads,ensure_ascii=False))
