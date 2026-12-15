"""Select level, road-facing cafe fronts from the compiled seoul-drive records."""
from pathlib import Path
import sys, json, math, zlib, struct, re, unicodedata
from collections import defaultdict
import numpy as np
import shapely as g
root=Path(__file__).resolve().parents[1]
data=root/'Content/Metro'
folder=root/'Reference/Cafes'
glyphs=json.loads((root/'Reference/Metro/Shopfronts.json').read_bytes())['glyphs']
districts=json.loads((folder/'Districts.json').read_bytes())['districts']
heights=np.frombuffer((data/'world.bin').read_bytes(),'<f4')[-721*841:].reshape(721,841)
def z(x,y):
 x,y=(x+21000)/50,(y+16500)/50
 i,j=int(x),int(y);x-=i;y-=j
 return (1-y)*((1-x)*float(heights[j,i])+x*float(heights[j,i+1]))+y*((1-x)*float(heights[j+1,i])+x*float(heights[j+1,i+1]))
def clean(s):
 s=unicodedata.normalize('NFC',s).strip()
 s=re.sub(r'\(주\)|주식회사|유한회사|㈜','',s)
 return ''.join(i for i in s if '가'<=i<='힣' or i in ' 0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ&+.-·').strip()[:14].strip()
records=defaultdict(list)
for f in sorted((Path(sys.argv[1])/'public/data/seoul-pois').glob('*_*.json')):
 for j,(x,y,label,k,floor) in enumerate(json.loads(f.read_bytes())):
  if k=='cafe' and floor in [0,1]:records[clean(label)].append((x,y,label,f.name,j,floor))
areas=[g.Polygon(d['ring']) for d in districts]
for p in areas:g.prepare(p)
sites=[[] for d in districts]
def scan(f):
 key=f.stem
 blob=f.read_bytes()
 count,stops=struct.unpack_from('<ii',blob)
 signs=[];off=8
 for idx in range(count):
  b,x,y,u,v,w,floor,k,n=struct.unpack_from('<i5fBBB',blob,off);off+=27
  if floor==1 and k==1 and w>=7.45 and n>1:
   label=''.join(glyphs[i] for i in struct.unpack_from('<%dH'%n,blob,off))
   if label in records:signs.append((idx,b,x,y,u,v,w,label))
  off+=2*n
 if not signs:return
 raw=zlib.decompress((data/f.name).read_bytes()[4:])
 off=50816
 def count():
  nonlocal off
  m=struct.unpack_from('<i',raw,off)[0];off+=4;return m
 blocks=[];polys=[]
 for _ in range(count()):
  h,k,nr,n,ni=struct.unpack_from('<fiiii',raw,off);off+=20
  ends=struct.unpack_from('<%di'%nr,raw,off);off+=nr*4
  pt=np.frombuffer(raw,'<f4',n*2,off).reshape(n,2);off+=8*n+4*ni
  rings=[pt[i:j] for i,j in zip((0,)+ends,ends)]
  polys.append(g.Polygon(rings[0],rings[1:]))
  blocks.append((h,k))
 tree=g.STRtree(polys)
 roads=[];widths=[]
 for _ in range(count()):
  w,k,l,n=struct.unpack_from('<fiii',raw,off);off+=16
  if not (k&2 or k&1):
   roads.append(g.LineString(np.frombuffer(raw,'<f4',3*n,off).reshape(n,3)[:,:2]));widths.append(w)
  off+=n*12
 street=g.STRtree(roads)
 for idx,b,x,y,u,v,w,label in signs:
  h,k=blocks[b];poly=polys[b]
  if h<4.5 or k in (3,4,5) or not poly.is_valid or min(x%1000,y%1000,1000-x%1000,1000-y%1000)<15:continue
  if not 2<=len(label)<=13:continue
  def point(a,d):return x+u*a-v*d,y+v*a+u*d
  def box(l,r,near,far):return g.Polygon([point(l,near),point(r,near),point(r,far),point(l,far)])
  room=box(-3.68,3.68,.018,6.7)
  if not poly.contains(room) or not poly.disjoint(box(-3.6,3.6,-.018,-4.6)):continue
  if any(j!=b for j in tree.query(box(-3.7,3.7,-5.,6.7),predicate='intersects')):continue
  samples=[z(*point(a,d)) for a in (-3.68,0,3.68) for d in (0,3.4,6.7)]
  ground=z(x,y)
  if max(samples)-min(samples)>.28 or max(samples)>ground+.18:continue
  edges=list(poly.exterior.coords)
  edge=next((i for i in range(len(edges)-1) if g.LineString([edges[i],edges[i+1]]).distance(g.Point(x,y))<.003 and min(math.dist((x,y),p) for p in edges[i:i+2])>3.72),None)
  if edge==None or not roads:continue
  rid=street.nearest(g.Point(x,y));road=roads[rid]
  gap=road.distance(g.Point(x,y))-widths[rid]*.5
  if not 2.8<gap<20:continue
  d=next((i for i,a in enumerate(areas) if g.contains_xy(a,x,y)),None)
  if d==None:continue
  rec=min(records[label],key=lambda r:math.dist(r[:2],(x,y)))
  distance=math.dist(rec[:2],(x,y))
  if distance>20 or poly.distance(g.Point(*rec[:2]))>6:continue
  score=abs(gap-6.3)+.22*distance+.15*abs(len(label)-6)+18*(max(samples)-min(samples))+.5*abs(w-8.54)+2*(not re.search('[가-힣]',label))
  sites[d].append(dict(district=districts[d]['name'],tile=key,block=b,sign=idx,edge=(edge+1)%(len(edges)-1),at=[x,y],axis=[u,v],width=w,label=label,source=dict(position=rec[:2],name=rec[2],file=rec[3],row=rec[4],floor=rec[5]),offset_m=round(distance,3),height_range_m=round(max(samples)-min(samples),4),gap=round(gap,3),score=round(score,4)))
for f in sorted((data/'Frontages').glob('*.bin')):scan(f)
for d,rows in enumerate(sites):
 rows.sort(key=lambda r:r['score'])
 print(d,districts[d]['name'],len(rows),[a['label'] for a in rows[:3]])
(folder/'Candidates.json').write_text(json.dumps([s[:8] for s in sites],indent=1,ensure_ascii=False)+'\n')
