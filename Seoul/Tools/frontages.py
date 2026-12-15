"""Attach reference business records to outward-facing facade bays. No network."""
from pathlib import Path
from collections import defaultdict,Counter
import numpy as np,shapely as g
import json,sys,zlib,math,struct,re,unicodedata
from PIL import Image,ImageFont,ImageDraw
base=Path(__file__).resolve().parents[1]
d=base/'Content/Metro'
out=d/'Frontages';out.mkdir(exist_ok=True)
raw=Path(sys.argv[1])/'public/data'
ref=base/'Reference/Metro'
layers=['food','cafe','shop','convenience','pharmacy','clinic','bank','fashion','beauty','academy','realestate','service','leisure','bar','market','motel','civic']
def clean(s):
 s=unicodedata.normalize('NFC',s).strip()
 s=re.sub(r'\(주\)|주식회사|유한회사|㈜','',s)
 return ''.join(i for i in s if '가'<=i<='힣' or i in ' 0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ&+.-·').strip()[:14].strip()
records=[];labels=set('버스서울시내광화문역출구정류장약국카페편의점시청로길가방면종로세종대로홍대입구교차사거리성수강남올림픽대로북한산잠실한강대교남산서초0123456789BUSTAXI→←')
for f in sorted((raw/'seoul-pois').glob('*_*.json')):
 for x,y,s,kind,k in json.loads(f.read_bytes()):
  s=clean(s)
  if not s or kind not in layers or k<0 or k>7:continue
  records.append((x,y,s,layers.index(kind),max(1,k)))
  labels.update(s)
stops=defaultdict(list)
for ident,kind,x,y,sub,name,meta,*more in json.loads((raw/'seoul-street-features.json').read_bytes()):
 if kind=='bus_stop':
  name=clean(name);labels.update(name)
  stops[f'{math.floor(x/1000)}_{math.floor(y/1000)}'].append((x,y,name,int(meta=='yes')))
glyphs=''.join(sorted(labels))
assert len(glyphs)<=4096
lut={s:i for i,s in enumerate(glyphs)}
# Rasterized Hangul and shop typography for the procedural sign material.
font=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',55,index=6)
sheet=Image.new('L',(4096,4096));draw=ImageDraw.Draw(sheet)
for i,c in enumerate(glyphs):
 l,t,r,b=font.getbbox(c)
 draw.text((64*(i%64)+32-(l+r)/2,64*(i//64)+32-(t+b)/2),c,font=font,fill=255)
sheet.convert('RGB').save(ref/'MetroHangul.png')
poly=[];owners=[];height=[];routes=[];roadwidth=[]
keys=sorted(f.stem for f in d.glob('*[0-9]_*[0-9].bin'))
for key in keys:
 buf=zlib.decompress((d/(key+'.bin')).read_bytes()[4:])
 n=50816
 def get(fmt):
  global n
  vals=struct.unpack_from('<'+fmt,buf,n);n+=struct.calcsize('<'+fmt);return vals
 for i in range(get('i')[0]):
  h,kind,nr,npnt,ni=get('fiiii')
  end=get('i')[0];n+=4*(nr-1)
  if h>2.95 and kind not in (4,5) and end>=3:
   points=np.frombuffer(buf,dtype='<f4',offset=n,count=end*2).reshape(-1,2)
   poly.append(g.Polygon(points));owners.append((key,i));height.append(h)
  n+=8*npnt+4*ni
 for i in range(get('i')[0]):
  w,flags,lanes,count=get('fiii')
  if not flags&2 and (not flags&1 or w>=3):
   pts=np.frombuffer(buf,dtype='<f4',offset=n,count=count*3).reshape(-1,3)[:,:2]
   routes.append(g.LineString(pts));roadwidth.append(w)
  n+=12*count
print('Read',len(poly),'buildings and',len(records),'public places',flush=True)
# Only assign addresses in or very close to a footprint. Registered locations
# are often near the middle of the parcel, not at the actual door.
tree=g.STRtree(poly)
points=g.points(np.array([i[:2] for i in records]))
rows,ids=tree.query_nearest(points,max_distance=10.,all_matches=False)
del tree
matched=defaultdict(lambda:defaultdict(list))
for row,i in zip(rows,ids):
 x,y,s,kind,k=records[row]
 if height[i]<k*3.-.23:continue
 matched[i][k].append((kind,s))
print('Matched',len(ids),'records near',len(matched),'buildings',flush=True)
roads=g.STRtree(routes)
front=defaultdict(list)
stats=Counter()
ordered=sorted(matched)
for m in range(0,len(ordered),4000):
 # Prefer wide unobstructed edges that face a nearby road.
 candidates=[];mid=[]
 for i in ordered[m:m+4000]:
  ring=poly[i].exterior;v=list(ring.coords)
  if not ring.is_ccw:v.reverse()
  for a,b in zip(v,v[1:]):
   w=math.dist(a,b)
   if w<2.54:continue
   x=(a[0]+b[0])*.5;y=(a[1]+b[1])*.5
   u=(b[0]-a[0])/w;v2=(b[1]-a[1])/w
   mid.append((x+v2*2.,y-u*2.))
   candidates.append((i,x,y,u,v2,w))
 if not candidates:continue
 q=g.points(np.array(mid))
 rr=roads.nearest(q)
 nearest=g.get_coordinates(g.get_point(g.shortest_line(roads.geometries[rr],q),0))
 options=defaultdict(list)
 for (i,x,y,u,v,w),(rx,ry),j in zip(candidates,nearest,rr):
  dist=math.hypot(rx-x,ry-y)
  facing=((rx-x)*v-(ry-y)*u)/max(.01,dist)
  if dist>39 or facing<.28:continue
  score=dist-.48*min(24,roadwidth[j])+13*(1-facing)-.37*min(w,20)
  options[i].append((score,x,y,u,v,w))
 for i,choices in options.items():
  key,block=owners[i]
  floors=matched[i]
  for floor,values in floors.items():
   names=sorted(set(values),key=lambda kv:(kv[0] not in [0,1,3,4,6,12,13],len(kv[1]),kv[1]))
   for score,x,y,u,v,w in sorted(choices)[:3]:
    if not names:break
    count=min(len(names),max(1,int(w/4.35)),9)
    width=min(8.7,w/count)
    for k in range(count):
     category,label=names.pop(0)
     off=(k-(count-1)/2)*width
     front[key].append((block,x+u*off,y+v*off,u,v,width-.16,floor,category,label))
     stats['ground' if floor==1 else 'upper']+=1
     stats['characters']+=len(label)
  stats['facades']+=1
 if m%40000==0:print(m,stats,flush=True)
def chars(label):
 return struct.pack('<B'+'H'*len(label),len(label),*[lut[c] for c in label])
for key in keys:
 buf=bytearray(struct.pack('<ii',len(front[key]),len(stops[key])))
 for i,x,y,u,v,w,floor,kind,s in front[key]:
  buf+=struct.pack('<i5fBB',i,x,y,u,v,w,floor,kind)+chars(s)
 for x,y,name,canopy in stops[key]:
  buf+=struct.pack('<ffB',x,y,canopy)+chars(name)
  stats['stops']+=1;stats['shelters']+=canopy
 (out/(key+'.bin')).write_bytes(buf)
stats['eligible']=len(records);stats['nearby']=len(ids)
(ref/'Shopfronts.json').write_text(json.dumps(dict(stats=stats,categories=layers,glyphs=glyphs),ensure_ascii=False,indent=2))
print(stats,flush=True)
