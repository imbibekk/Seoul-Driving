"""Merge verified native overlays into matching browser tiles. Only derived geometry goes to the web."""
import collections, csv, gzip, hashlib, json, math, struct, sys, itertools
from pathlib import Path
S,B,A=map(lambda x:Path(x).resolve(),sys.argv[1:4])
sys.path[:0]=[str(S/'Tools'),str(S/'Tests')]
from pilot_city_fittings import Fittings
import footways
M=S/'Content/Metro';R=S/'Reference';D=Path('public/data');W=B/'public/data'
def read(p):return json.loads(p.read_bytes())
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def encode(data):return json.dumps(data,separators=(',',':'),ensure_ascii=False,allow_nan=False).encode()
def xy(x,y):return f'{math.floor(x/1000)}_{math.floor(y/1000)}'
def groups(name):
 for k,g in itertools.groupby(map(json.loads,(A/name).open()),lambda r:r[0]):yield k,list(g)
atlas=read(W/'seoul/manifest.json')
assert atlas['sha256']==read(R/'Metro/data.json')['sha256']
assert digest(A/'blocks.jsonl')==read(R/'Pilot/Footprints.json')['blocks_sha256']
assert set(atlas['tiles'])==set(read(A/'tiles.json'))
fit=Fittings();stats=collections.Counter();core=read(W/'gwanghwamun.json')
near={str(b['id']):b for b in core['buildings']}
walks=collections.defaultdict(list);cross=collections.defaultdict(list)
for i,k,_,_,b in footways.routes():
 v=list(struct.iter_unpack('<fff',b))
 for j,((x,y,r),(xx,yy,rr)) in enumerate(zip(v,v[1:])):
  length=math.hypot(x-xx,y-yy)
  if length<6 or min(r,rr)<.21:continue
  n=math.ceil(length/48)
  for n0 in range(n):
   def point(t):return [round(x+(xx-x)*t/n,2),round(y+(yy-y)*t/n,2)]
   a,c=point(n0),point(n0+1)
   t=xy(*point(n0+.5))
   if t in atlas['tiles']:
    walks[t].append([*a,*c,i*1009+j*13+n0])
    stats['walkSegments']+=1
 stats['walkRoutes']+=1
for row in csv.DictReader((R/'Footways/CrossingAssignments.csv').open()):
 a=[round(float(row[k]),4) for k in ['east','south','dx','dy','length','width']]
 cross[xy(*a[:2])].append(a)
 stats['crossings']+=1
geo=read(R/'Atlas/Coverage.json')['streams']
known={(t,i) for t,i,*_ in read(R/'Atlas/Heights.json')}
roads=iter(groups('roads.jsonl'));blocks=iter(groups('blocks.jsonl'))
br=next(roads,None);bb=next(blocks,None)
for t in sorted(atlas['tiles']):
 tile=read(W/'seoul'/f'{t}.json')
 stats['tiles']+=1
 heightfile=M/'Atlas'/f'{t}.bin'
 assert digest(heightfile)==geo[t]['sha256']
 buf=heightfile.read_bytes()
 adjust={}
 for n in range(struct.unpack_from('<i',buf,4)[0]):
  i,old,h=struct.unpack_from('<iff',buf,44+n*12)
  adjust[i]=(old,h)
 byid={str(b['id']):b for b in tile['buildings']}
 extra=[];omit=set()
 if bb and bb[0]==t:
  for _,i,tag,h,kind,levels,reported,name,typ,ring,holes in bb[1]:
   key=f'b:{t}:{i}'
   dest=byid.get(str(tag)) or near.get(str(tag))
   if not dest:
    stats['missing']+=1;continue
   if i in adjust:
    old,h2=adjust[i];assert abs(old-h)<.02;h=round(h2,2);stats['heightUpdates']+=1
   name,typ,h,src,ring,holes=fit.fix(t,i,tag,name,typ,h,2 if (t,i) in known else int(reported),ring,holes)
   if key in fit.passages:
    # The browser has a dedicated non-blocking deck mesh for elevated stations.
    if dest['type']=='train_station' and dest['height']<=12:
     dest['overpass']=True;stats['stationDecks']+=1
    else:omit.add(str(tag))
    stats['openGround']+=1;continue
   dest.update(height=h,heightKnown=bool(src))
   if key in fit.shapes:
    dest.update(ring=ring,holes=holes)
    for j,(shell,voids) in enumerate(fit.coverage[t,i]):extra.append(dict(dest,id=f'{tag}-part{j}',ring=shell,holes=voids))
   stats['buildingMatches']+=1
  bb=next(blocks,None)
 tile['buildings']=[b for b in tile['buildings'] if str(b['id']) not in omit]+extra
 if omit:core['buildings']=[b for b in core['buildings'] if str(b['id']) not in omit]
 if br and br[0]==t:
  for _,i,way,w,lanes,speed,flags,kind,name,pts in br[1]:
   dst=tile['roads'][i]
   assert dst['id']==way,(t,i,dst['id'],way)
   axis,borders=fit.road(t,i,way,pts)
   if borders:dst['points']=axis
   dst.update(width=w)
   if speed>0:dst['maxspeed']=speed
   stats['roadMatches']+=1
  br=next(roads,None)
 tile['walks']=walks[t];tile['zebras']=cross[t]
 target=D/'seoul'/f'{t}.json';packed=encode(tile)
 target.write_bytes(packed);atlas['tiles'][t].update(bytes=len(packed),buildings=len(tile['buildings']))
assert not br and not bb
atlas['counts']['buildings']=sum(tile['buildings'] for tile in atlas['tiles'].values())
stats.update(fit.check())
(D/'gwanghwamun.json').write_bytes(encode(core))
(D/'seoul/manifest.json').write_bytes(encode(atlas))
(D/'edition.json').write_bytes(encode(dict(stats)))
print(stats)
