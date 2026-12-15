"""Compile the attributed seoul-drive public geographic tiles to local little-endian Unreal streams. No services or credentials."""
from pathlib import Path
import sys,math,json,struct,zlib,collections
import numpy as np, mapbox_earcut as ear
from shapely.geometry import Polygon,Point
from shapely.prepared import prep
from PIL import Image,ImageDraw,ImageFont
D=Path(sys.argv[1])/'public/data/seoul'
R=Path(__file__).resolve().parents[1]
dst=R/'Content/Metro'; src=R/'Reference/Metro'
dst.mkdir(exist_ok=True);src.mkdir(exist_ok=True)
read=lambda k:json.loads((D/(k+'.json')).read_bytes())
M=read('manifest');T=read('terrain');P=read('bridge-profiles')
assert M['tileSize']==1000 and len(M['districts'])==25
h=np.array(T['values'],float).reshape(T['rows'],T['cols'])-T['baseline']
Y,X=np.indices(h.shape);X=X*50+T['x0'];Y=Y*50+T['z0']
blend=np.clip(np.maximum(abs(X)-700,abs(Y)-900)/300,0,1)
h*=blend*blend*(3-2*blend)
for _ in range(2):h=(h*4+np.roll(h,1,0)+np.roll(h,-1,0)+np.roll(h,1,1)+np.roll(h,-1,1))/8
def alt(x,y):
 u=(x-T['x0'])/50;v=(y-T['z0'])/50;i=int(u);j=int(v);u-=i;v-=j
 return (h[j,i]*(1-u)+h[j,i+1]*u)*(1-v)+(h[j+1,i]*(1-u)+h[j+1,i+1]*u)*v
def keynum(v):return str(int(v)) if v==int(v) else str(v)
S=collections.Counter();tiles=[];anchors=[];high=[];maproads=[]
districts=sorted(M['districts'],key=lambda d:d['name'])
focus={'Jongno-gu':(24,220),'Jung-gu':(120,890),'Gangnam-gu':(6980,7300),'Songpa-gu':(11047,6630),'Mapo-gu':(-4760,1900),'Yeongdeungpo-gu':(-4200,5350),'Yongsan-gu':(-620,4470),'Seocho-gu':(4400,8400)}
districtpoly=[prep(Polygon(d['ring']).buffer(0)) for d in districts]
border=prep(Polygon(M['boundary'][0]).buffer(0))
best=[(1e12,None) for d in districts];extra=[(0,220,'Gwanghwamun'),(11050,6620,'Jamsil'),(-3740,4420,'Mapo Bridge'),(970,2500,'Namsan'),(-4790,1999,'Hongik Univ.'),(5750,8200,'Teheran-ro'),(-3340,6028,'Yeouido')]
eb=[(1e12,None) for d in extra]
def put(fmt,*values):buf.extend(struct.pack('<'+fmt,*values))
def arr(v,dtype):buf.extend(np.asarray(v,dtype=dtype).tobytes())
# The web renderer deliberately omitted this rectangle and loaded it separately.
core=collections.defaultdict(list)
for b in json.loads((D.parent/'gwanghwamun.json').read_bytes())['buildings']:
 if b['id']==170199440 or len(b['ring'])<3:continue
 p=Polygon(b['ring']).representative_point()
 if abs(p.x)<650 and abs(p.y)<850:
  core[f'{math.floor(p.x/1000)}_{math.floor(p.y/1000)}'].append(b)
  S['central_buildings']+=1
features=collections.defaultdict(list)
for ident,kind,x,y,sub,*rest in json.loads((D.parent/'seoul-street-features.json').read_bytes()):
 key=f'{math.floor(x/1000)}_{math.floor(y/1000)}'
 if key in M['tiles']:
  features[key].append((x,y,{'crossing':1 if sub=='marked' else 2,'bus_stop':3,'traffic_signals':4,'street_lamp':5}[kind]))
  S[kind]+=1
buf=bytearray()
for d in districts:
 put('i',len(d['ring']));arr(d['ring'],'<f4')
(dst/'districts.bin').write_bytes(buf)
(dst/'Styles').mkdir(exist_ok=True)
for n,key in enumerate(M['tiles']):
 j=read(key);ix,iy=map(int,key.split('_'));x0=1000*ix;y0=1000*iy
 buf=bytearray();put('3i',0x4d545232,ix,iy)
 grid=np.array([[alt(x0+a,y0+b) for a in range(0,1001,10)] for b in range(0,1001,10)],dtype='<f4')
 masks=Image.new('L',(100,100));draw=ImageDraw.Draw(masks)
 for a in sorted(j['areas'],key=lambda a:a['kind']=='water'):
  k=2 if a['kind']=='water' else 1 if a['kind'] in ('park','forest','wood','garden','grass','scrub') else 0
  if not k:continue
  for l,r in enumerate([a['ring']]+a.get('holes',[])):
   if len(r)>=3:draw.polygon([((x-x0)/10,(y-y0)/10) for x,y in r],0 if l else k)
 mask=np.asarray(masks);arr(grid,'<f4');arr(mask,'u1')
 S['water_cells']+=int((mask==2).sum());S['green_cells']+=int((mask==1).sum())
 start=len(buf);put('i',0);nb=0
 styles=bytearray()
 bld=j['buildings']+core[key]
 for b in bld:
  rings=[r for r in [b['ring']]+b.get('holes',[]) if len(r)>2]
  if not rings:continue
  vs=np.array(sum(rings,[]),dtype='<f4');ends=np.cumsum([len(r) for r in rings],dtype='<u4')
  tris=ear.triangulate_float32(vs,ends)
  if not len(tris):S['degenerate']+=1;continue
  a0,b0=vs.min(axis=0);a1,b1=vs.max(axis=0);x,y=float((a0+a1)/2),float((b0+b1)/2)
  H=max(2.8,min(600,float(b['height'])));style=0
  # Two records overlap at 63 Building. Keep the larger complex as an
  # estimated podium under the separate 252 m tower model.
  if b['id']=='g7367-13':H=18.5
  if b.get('palace'):style=4
  elif b['type']=='apartments':style=3
  elif b['type'] in ('commercial','retail','office','hotel') or H>55:style=2 if H>33 else 1
  elif b['type'] in ('roof','shelter'):style=5
  elif b['type'] in ('house','residential','detached','terrace'):style=6
  if b['id'] in ('w914963586-0','w64989671-0') or math.hypot(x-11086.77,y-6841.65)<34 or math.hypot(x-992.27,y-2525.45)<13:continue
  structure=b.get('structure','')
  year=int(b.get('year') or 0);floors=int(b.get('floors') or 0)
  seed=zlib.crc32(str((b.get('name') if b['type']=='apartments' else '') or b['id']).encode())
  material=0 if structure in ('brick','block') else 1 if structure=='steel' else 2 if structure=='wood' else 3
  if structure:S['structure_known']+=1
  if year:S['year_known']+=1
  if floors:S['floors_known']+=1
  styles.extend(struct.pack('<BBBB',min(150,max(0,floors)),min(255,max(0,year-1800)),material,seed%11))
  if H>39 and max(a1-a0,b1-b0)>7:high.append((x,y,alt(x,y),float(a1-a0),float(b1-b0),H))
  put('fi3i',H,style,len(rings),len(vs),len(tris));arr(ends,'<i4');arr(vs,'<f4');arr(tris,'<i4')
  nb+=1;S['tagged_height_or_floors']+=int(bool(b.get('heightKnown')));S['roof_triangles']+=len(tris)//3
 struct.pack_into('<i',buf,start,nb);S['buildings']+=nb
 roads=[r for r in j['roads'] if len(r['points'])>1];put('i',len(roads));S['road_fragments']+=len(roads)
 near=[(i,*focus.get(d['name'],d['center'])) for i,d in enumerate(districts) if math.dist(focus.get(d['name'],d['center']),(x0+500,y0+500))<3600]
 more=[(i,x,y) for i,(x,y,name) in enumerate(extra) if math.dist((x,y),(x0+500,y0+500))<2400]
 for r in roads:
  pts=r['points'];k=r['kind'];major=k in ('motorway','trunk','primary','secondary','tertiary');walk=k in ('footway','path','pedestrian','cycleway','steps','track','bridleway')
  w=max(1.2,min(36,r['width']));deck=int(r['bridge'] and not walk)
  if deck:S['bridge_fragments']+=1
  lanes=int(r.get('lanes') or max(1,round(w/3.35)));lanes=min(lanes,8)
  prof=P.get('/'.join(map(keynum,[r['id'],*pts[0],*pts[-1]]))) if deck else None
  flags=(1 if walk else 0)+2*deck+4*major+8*int(r['oneway'])
  nodes=[];idx=0
  for (x,y),(xx,yy) in zip(pts,pts[1:]):
   L=math.hypot(xx-x,yy-y);num=max(1,math.ceil(L/10)) if deck else 1
   if (major or w>=6) and not walk and k!='motorway' and L>6:
    ax,ay=(x+xx)/2,(y+yy)/2;angle=math.atan2(yy-y,xx-x);a=(ax,ay,angle)
    if not deck:
     for i,cx,cy in near:
      score=math.hypot(ax-cx,ay-cy)+max(0,13-w)*23+max(0,25-L)*3
      if score<best[i][0] and districtpoly[i].contains(Point(ax,ay)):best[i]=(score,a)
    for i,cx,cy in more:
     if i==2 and not deck or i!=2 and deck:continue
     score=math.hypot(ax-cx,ay-cy)+max(0,11-w)*10
     if score<eb[i][0]:eb[i]=(score,a)
   for t in range(num):
    u=t/num;nodes.append((x+(xx-x)*u,y+(yy-y)*u,prof[idx] if prof and idx<len(prof) else -5000.));idx+=1
  nodes.append((*pts[-1],prof[-1] if prof else -5000.))
  if prof:S['bridge_profiles']+=1
  put('fiii',w,flags,lanes,len(nodes));arr(nodes,'<f4')
 trees=j.get('streetTrees',[]);S['street_trees']+=len(trees);put('i',len(trees));arr(trees,'<f4')
 put('i',len(features[key]));arr(features[key],'<f4')
 (dst/'Styles'/(key+'.bin')).write_bytes(styles)
 blob=zlib.compress(buf,2);(dst/(key+'.bin')).write_bytes(struct.pack('<I',len(buf))+blob)
 tiles.append([ix,iy,nb,len(roads),len(trees)])
 if n%100==0:print(n,key,S['buildings'],flush=True)
print('anchors',best,eb)
assert all(a for _,a in best+eb)
with open(dst/'index.txt','w') as fp:
 for d,(_,a) in zip(districts,best):print(d['name'],*a,sep='|',file=fp)
 for (x,y,name),(_,a) in zip(extra,eb):print(name,*a,sep='|',file=fp)
buf=bytearray();put('i',len(tiles));arr(tiles,'<i4');put('i',len(high));arr(high,'<f4')
borderpts=M['boundary'][0];put('i',len(borderpts));arr(borderpts,'<f4')
put('iiiii',T['x0'],T['z0'],50,T['cols'],T['rows']);arr(h,'<f4');(dst/'world.bin').write_bytes(buf)
print(S)
(src/'data.json').write_text(json.dumps(dict(stats=S,tiles=tiles,districts=[dict(name=d['name'],start=a) for d,(_,a) in zip(districts,best)],projection=[37.574,126.977],sha256=M['sha256'],source=M['source'],sourceURL=M['sourceURL'],terrain=T['source'],buildings=M['buildingSource'],streets=M['roadSource'],trees=M['streetTreeSource']),indent=1,ensure_ascii=False))
