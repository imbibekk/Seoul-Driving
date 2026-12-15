"""Cross-check apartment names against the compiled city and fit roof structures inside mapped footprints."""
from pathlib import Path
from collections import Counter,defaultdict
from PIL import Image,ImageFont,ImageDraw
import numpy as np
import shapely as sh
from shapely.geometry import Polygon,Point
import sys,json,struct,hashlib,zlib,re,math,unicodedata
root=Path(__file__).resolve().parents[1]
city=Path(sys.argv[1])/'public/data/seoul'
db=root/'Content/Metro';out=db/'Residences';out.mkdir(exist_ok=True)
ref=root/'Reference/Residences';ref.mkdir(exist_ok=True)
manifest=json.loads((city/'manifest.json').read_bytes())
districts=sorted(manifest['districts'],key=lambda b:b['name'])
zones=[Polygon(d['ring']).buffer(0) for d in districts]
tree=sh.STRtree(zones)
extra=defaultdict(list)
for b in json.loads((city.parent/'gwanghwamun.json').read_bytes())['buildings']:
 if b['id']==170199440 or len(b['ring'])<3:continue
 p=Polygon(b['ring']).representative_point()
 if abs(p.x)<650 and abs(p.y)<850:extra[f'{math.floor(p.x/1000)}_{math.floor(p.y/1000)}'].append(b)
clean=lambda x:unicodedata.normalize('NFC',x or '').strip()
def apartment(b):
 text=clean(b.get('name'));raw=clean(b.get('complex'))
 m=re.fullmatch(r'(?:제\s*)?([0-9]{1,4}|[A-Z가-힣])\s*동|([0-9]{3,4})',text)
 num=(m[1] or m[2]) if m else ''
 source='name' if num else ''
 if not num:
  m=re.search(r'(?:^|\s|아파트)(?:제\s*)?([0-9]{1,4})\s*동$',raw)
  if m:num=m[1];source='complex'
 label=re.sub(r'\([^)]*\)|\[[^]]*\]','',raw)
 label=re.sub(r'(?:제\s*)?[0-9]{1,4}\s*동$','',label.strip())
 label=re.sub(r'\s*(?:아파트|APT)\s*$','',label.strip(),flags=re.I).strip()
 if not re.fullmatch(r'[가-힣a-zA-Z0-9 ·.\-]{2,14}',label) or not re.search(r'[가-힣a-zA-Z]',label):label=''
 if label.replace(' ','') in {'연립주택','단독주택','공동주택','다세대주택','다가구주택','근린생활시설','주택','다세대','상가','빌라','오피스텔','근린생활시설및다세대주택'}:label=''
 return num,source,label
def fit_roof(poly,longest,alt):
 # Sample parallel access housings along the long axis, with corner and hole containment.
 if poly.is_empty or not poly.is_valid or poly.area<48:return []
 a,b=longest
 ux,uy=(b[0]-a[0])/math.dist(a,b),(b[1]-a[1])/math.dist(a,b)
 cx,cy=poly.centroid.coords[0]
 def rel(x,y):return ((x-cx)*ux+(y-cy)*uy,(y-cy)*ux-(x-cx)*uy)
 def local(r):return [rel(x,y) for x,y in r.coords]
 p=Polygon(local(poly.exterior),[local(r) for r in poly.interiors])
 l,t,r,d=p.bounds;w,h=r-l,d-t
 if w<4 or h<4:return []
 sh.prepare(p)
 choices=[*([((l+r)*.5,(t+d)*.5)] if w<33 else []),*[(l+w*j,t+h*k) for k in [.5,.36,.64,.23,.77] for j in (.25,.75,.5,.125,.875,.375,.625)]]
 result=[]
 for sx,sy in ((6.1,5.),(4.,3.65),(2.65,2.45)):
  if result:break
  for x,y in choices:
   if any(math.dist((x,y),q)<15.5 for q in result):continue
   if p.contains(sh.box(x-sx/2-.55,y-sy/2-.55,x+sx/2+.55,y+sy/2+.55)):result.append((x,y))
   if len(result)>=min(4,1+int(w//31)):break
  if result:
   return [[cx+ux*x-uy*y,cy+uy*x+ux*y,ux,uy,sx,sy] for x,y in result]
 return []
def wall_set(pts,poly):
 e=[]
 area=sum(a[0]*b[1]-b[0]*a[1] for a,b in zip(pts[-1:]+pts[:-1],pts))
 for j,(a,b) in enumerate(zip(pts[-1:]+pts[:-1],pts)):
  if area<0:a,b=b,a
  length=math.dist(a,b)
  if length<4.7 or length>27:continue
  ux,uy=(b[0]-a[0])/length,(b[1]-a[1])/length
  x,y=(a[0]+b[0])/2,(a[1]+b[1])/2
  if poly.contains(Point(x+uy*3,y-ux*3)):continue
  score=abs(length-12.2)+max(0.,length-17)*2
  if poly.contains(Point(x+uy*12,y-ux*12)):score+=45
  e.append((score,j,x,y,uy,-ux,length))
 if not e:return []
 one=min(e)
 others=[v for v in e if v[4]*one[4]+v[5]*one[5]<-.59]
 return [list(v[1:]) for v in [one]+([min(others)] if others else [])]
stats=Counter();records=[];tiles={};digest=hashlib.sha256();districtCounts=Counter()
for tile in sorted(db.glob('*[0-9]_*[0-9].bin')):
 source=(city/(tile.stem+'.json')).read_bytes();digest.update(source)
 data=json.loads(source)['buildings']+extra[tile.stem]
 r=zlib.decompress(tile.read_bytes()[4:]);nb=struct.unpack_from('<i',r,50816)[0];o=50820
 tiles[tile.stem]=[];slot=0
 for b in data:
  pts=b['ring']
  if len(pts)<3:continue
  if tile.stem in ['11_6','0_2'] or b['id'] in ('w914963586-0','w64989671-0'):
   x=(min(p[0] for p in pts)+max(p[0] for p in pts))/2;y=(min(p[1] for p in pts)+max(p[1] for p in pts))/2
   if b['id'] in ('w914963586-0','w64989671-0') or math.hypot(x-11086.77,y-6841.65)<34 or math.hypot(x-992.27,y-2525.45)<13:continue
  h,use,rings,n,ni=struct.unpack_from('<fiiii',r,o);o+=20
  count=struct.unpack_from('<i',r,o)[0];o+=4*rings
  start=o;o+=n*8+ni*4;slot+=1
  assert count==len(pts),(tile,slot,b['id'])
  if use!=3:continue
  stats['apartments']+=1
  assert b['type']=='apartments' and np.asarray(pts,dtype='<f4').tobytes()==r[start:start+count*8]
  num,sourceField,label=apartment(b)
  stats['numbered']+=bool(num);stats['register_names']+=bool(label)
  if h<12:continue
  polygon=Polygon(pts,[q for q in b.get('holes',[]) if len(q)>2])
  if not polygon.is_valid or polygon.area<40:continue
  longest=max(zip(pts[-1:]+pts[:-1],pts),key=lambda pair:math.dist(*pair))
  houses=fit_roof(polygon,longest,h)
  walls=wall_set(pts,polygon) if (label or num) else []
  if not (houses or walls):continue
  p=polygon.representative_point()
  hits=tree.query(p,predicate='within')
  district=int(hits[0]) if len(hits) else -1
  if walls:districtCounts[district]+=1
  stats['roof_structures']+=len(houses);stats['roof_sites']+=bool(houses)
  stats['labelled']+=bool(walls);stats['labelled_number']+=bool(walls and num)
  stats['labelled_name']+=bool(walls and label);stats['faces']+=len(walls)
  item=dict(id=str(b['id']),tile=tile.stem,index=slot-1,name=clean(b.get('name')),register=clean(b.get('complex')),source=sourceField,number=num,label=label,year=b.get('year',0),height=round(h,3),known=b.get('heightKnown',False),d=district,walls=walls,roofs=houses)
  records.append(item);tiles[tile.stem].append(item)
 assert slot==nb,(tile,slot,nb)
 stats['footprints']+=slot
 if len(tiles)%160==0:print(len(tiles),stats,flush=True)
assert len(tiles)==762 and stats['footprints']==708822 and all(districtCounts[k] for k in range(25))
glyphs=''.join(sorted(set('동'+''.join(r['number']+r['label'] for r in records))))
print(len(glyphs),stats,flush=True)
assert len(glyphs)<4096
summary=dict(source='Supplied seoul-drive public/data/seoul and gwanghwamun.json. OSM names and MOLIT complex records. Locations of paint and roof equipment are modeled.',tiles_sha256=digest.hexdigest(),stats=stats,districts=[dict(name=d['name'],count=districtCounts[i]) for i,d in enumerate(districts)],glyphs=glyphs)
(ref/'Census.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2))
(ref/'Blocks.json').write_text(json.dumps(records,ensure_ascii=False,separators=(',',':')))
for stem,items in tiles.items():
 buf=bytearray(struct.pack('<ii',0x484f4d45,len(items)))
 for r in items:
  paint=r['label'] or r['id']
  buf+=struct.pack('<iIBBBB',r['index'],zlib.crc32(paint.encode()),len(r['walls']),len(r['roofs']),len(r['number']),len(r['label']))
  for w in r['walls']:buf+=struct.pack('<i',w[0])
  for q in r['roofs']:buf+=struct.pack('<6f',*q)
  for ch in r['number']+r['label']:buf+=struct.pack('<H',glyphs.index(ch))
 (out/(stem+'.bin')).write_bytes(buf)
# Padded 64 by 64 cells. Char 4095 is reserved for the small suffix.
font=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',58,index=7)
img=Image.new('L',(4096,4096));draw=ImageDraw.Draw(img)
for j,c in list(enumerate(glyphs))+[(4095,'동')]:
 l,t,r,d=draw.textbbox((0,0),c,font=font)
 draw.text(((j%64)*64+32-(l+r)/2,(j//64)*64+32-(d+t)/2),c,font=font,fill=255)
img.save(root/'Content/Seoul/Data/BlockInk.png')
