"""Check every baked stop and mast. With a game log also require all 25 bus trips and frames."""
from pathlib import Path
import sys,re,base64,bisect,zlib,json,math,struct,hashlib,shutil,collections
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro'
street=root/'Reference/Streets'
read=lambda f:json.loads(f.read_bytes())
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
bounds=read(root/'Reference/Atlas/Bounds.json')
data=read(street/'Boardings.json')
file=db/'Pulse/Boardings.bin'
assert sha(file)==data['packed']
raw=zlib.decompress(file.read_bytes()[4:])
assert struct.unpack_from('<II',raw)==(0x51425531,len(data['stops']))
assert len(raw)==8+2366*len(data['stops'])
glyph=read(root/'Reference/Metro/Shopfronts.json')['glyphs']
months=[0]*12;seen=set();byid={};positions=set()
display=[];calendar=bytearray()
def daily(v,days):return math.floor(v/days+.5)
for i,s in enumerate(data['stops']):
 code,ars,name,district,tile,slot,position,pin,gap,routes,month,hour,count,covered,kind,current=s
 k=8+i*2366
 node,pid,x,y,t=struct.unpack_from('<ii2fB',raw,k)
 assert (node,pid,x,y,t&127)==(code,int(ars),*position,district)
 assert bool(t&128)==(kind==current=='중앙차로')
 assert abs(math.dist(position,pin)-gap)<.001 and gap<=5
 xy=tuple(round(v*100) for v in position)
 assert code not in seen and xy not in positions
 seen.add(code);positions.add(xy)
 labels=[]
 for j in range(3):
  n,*g=struct.unpack_from('<B7H',raw,k+17+15*j)
  if n:labels.append(''.join(glyph[v] for v in g[:n]))
 assert labels==routes
 row=struct.unpack_from('<576I',raw,k+62)
 assert max(row[::2])==count==row[(month-1)*48+hour*2]
 for m in range(12):months[m]+=sum(row[m*48:m*48+48])
 may=[daily(v,31) for v in row[192:240]]
 assert max(row)<65536
 calendar.extend(struct.pack('<576H',*row))
 byid[node]=(s,may)
 display.append([round(pin[0],1),round(pin[1],1),district,ars,name,bool(t&128),routes])
assert months==[x[2] for x in data['months']]
assert [sum(r[3]==d for r in data['stops']) for d in range(25)]==data['counts']
legs=[r.split('|') for r in (db/'services.txt').read_text().splitlines()]
assert sha(db/'transit.bin')==data['graph'] and sha(db/'services.txt')==data['labels']
excluded={(code,line) for code,line,*_ in data['excluded']}
eligible={(int(r[3]),int(r[1])) for r in legs}
pairfile=db/'Pulse/PerRoute.bin'
assert sha(pairfile)==data['route_hash']
stored=pairfile.read_bytes()
pairs=zlib.decompress(stored[4:])
assert struct.unpack_from('<I',stored)[0]==len(pairs)==8+1160*data['pairs']
assert struct.unpack_from('<2I',pairs)==(0x4c494e31,data['pairs'])
riders={};totals=collections.defaultdict(collections.Counter)
for i in range(data['pairs']):
 node,line,*hourly=struct.unpack_from('<ii288I',pairs,8+1160*i)
 assert node in byid and (node,line) in eligible and (node,line) not in riders and sum(hourly)
 riders[node,line]=daily(hourly[4*24+8],31)
 totals[node].update(dict(enumerate(hourly)))
assert set(range(25))=={byid[node][0][3] for node,line in riders}
for i,s in enumerate(data['stops']):
 if s[0] in totals:
  row=struct.unpack_from('<576I',raw,8+i*2366+62)
  assert all(v<=row[2*j] for j,v in totals[s[0]].items())
assert excluded.issubset(eligible) and not excluded.intersection(riders)
special={int(n) for n in read(root/'Reference/Field/Bus.json')['special']}
playable={(int(r[3]),int(r[1])) for r in legs if not special.intersection(map(int,r[3:5]))}
assert playable.issubset(eligible) and len(playable)>4200
print(len(playable.intersection(riders)),'observed playable route-stop pairs of',len(playable),'excluded',len(excluded&playable))
mastfile=db/'Pulse/Masts.bin'
masts=read(street/'Masts.json')
assert sha(db/'lanes.bin')==masts['network'] and sha(mastfile)==masts['packed']
b=mastfile.read_bytes()
assert struct.unpack_from('<ii',b)==(0x4d535431,len(masts['approaches']))
assert len(b)==8+28*len(masts['approaches'])
geo=zlib.decompress((db/'lanes.bin').read_bytes()[4:])
_,nn,nlinks,_=struct.unpack_from('<4I',geo)
seen=set();assigned=set()
for i,(link,way,gu,mgr,p,q,lenses,heads,along,edge,alignment) in enumerate(masts['approaches']):
 idx,x,y,u,v,col,h=struct.unpack_from('<i4fii',b,8+28*i)
 assert idx==link<nlinks and idx not in assigned and mgr not in seen
 assigned.add(idx);seen.add(mgr)
 assert struct.unpack_from('<Q',geo,16+20*nn+link*28+20)[0]==way
 assert math.dist(p,[x,y])<.003 and math.dist(q,[u,v])<.003 and 2.79<math.dist(p,q)<15.41
 assert (col,h)==(lenses,heads) and col in (3,4) and 1<=h<=4
 assert abs(along)<=12 and -.45<=edge<=4.5 and alignment>=.94
assert [sum(r[2]==d for r in masts['approaches']) for d in range(25)]==masts['counts']
assert min(masts['counts'])>0 and min(data['counts'])>0
print('Survey checks',len(byid),'stops,',len(seen),'masts,',sum(months),'recorded boarding and alighting events')
if len(sys.argv)==1:sys.exit()
from PIL import Image,ImageStat
log=Path(sys.argv[1]).read_text(errors='replace')
assert not re.search(r'COMMUTE_ERR|Fatal error|Ensure condition failed|Assertion failed|CITY_DATA_ERROR',log)
match=re.search(r'COMMUTE_END 25 masts (\d+) (.+)',log)
assert match and int(match[1])>0
src=Path(match[2].strip())
out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
frames={}
def grab(name):
 path=src/name
 with Image.open(path) as im:
  assert im.size==(1440,810)
  means=ImageStat.Stat(im.convert('RGB')).mean
  assert max(means)<218 and means[1]<max(means[0],means[2])*1.35+10,(name,means)
  region=im.crop((260,200,1100,680)).convert('L')
  assert ImageStat.Stat(region).stddev[0]>4 and region.getextrema()[1]>44,name
 frames[name]=sha(path)
 shutil.copyfile(path,out/name)
visits=[]
lineData=[tuple(map(int,r)) for r in re.findall(r'COMMUTE_LINE (\d+) (-?\d+) (\d+)',log)]
assert len(lineData)==25 and any(r[2] for r in lineData)
geometry=re.findall(r'COMMUTE_GEOMETRY (\d+) (\d+) (\d+) ([\d.]+)',log)
for row in re.findall(r'COMMUTE_SITE ([\d ]+)',log):
 n,code,ars,line,on,off,early,at,around,signals,heads=map(int,row.split())
 stop,h=byid[code]
 assert n==len(visits)==stop[3] and int(stop[1])==ars
 assert [on,off,early]==[h[16],h[17],h[6]] and on>early
 assert at<=around<=16 and signals<=heads
 slot,volume,extra=lineData[n]
 assert slot==n and riders[code,line]==volume and (not extra or volume>=28)
 g=geometry[n]
 assert int(g[0])==n
 if int(g[1]):assert int(g[2]) and abs(float(g[3])-.29)<.015 and at>0,(g,at)
 for shot in ['Wait','Window']:grab('Bus_%02d_%s.png'%(n,shot))
 visits.append(dict(district=bounds[n]['name'],node=code,ars=stop[1],name=stop[2],route=line,
                    volume=volume,extra=bool(extra),morning=on,alighting=off,overnight=early,platform=at,nearby=around,visibleMasts=signals,
                    assignedIndex=next(i for i,l in enumerate(display) if l[3]==stop[1] and l[2]==n and l[4]==stop[2])))
for i in [25,26,27]:grab('Extra_%d.png'%i)
assert len(visits)==25 and len(set(frames.values()))==53
rain=re.search(r'COMMUTE_RAIN (\d+) (\d+)',log)
assert rain and int(rain[1])>0
# Extract the exact playable leg rather than drawing a straight line between pins.
network=zlib.decompress((db/'transit.bin').read_bytes()[4:])
assert struct.unpack_from('<II',network)==(0x53425431,len(legs))
offset=8
selected={(v['node'],v['route']):v for v in visits}
offsets=[[] for _ in bounds]
for row in legs:
 n,m,a,b=struct.unpack_from('<iiff',network,offset)
 offset+=16
 playable_leg=not special.intersection(map(int,row[3:5]))
 visit=selected.get((int(row[3]),int(row[1]))) if playable_leg else None
 station=byid.get(int(row[3]))
 if station:
  points=[struct.unpack_from('<ff',network,offset+k*8) for k in range(n)]
  d=[0.]
  for p,q in zip(points,points[1:]):d.append(d[-1]+math.dist(p,q))
  assert 0<a<b<=d[-1]
  def position(x):
   k=bisect.bisect_left(d,x)
   t=(x-d[k-1])/(d[k]-d[k-1])
   return [p+(q-p)*t for p,q in zip(points[k-1],points[k])]
  pin=station[0][7]
  start=position(a)
  u,v=position(a-1.65),position(a+1.65)
  x,y=((r-l)/math.dist(u,v) for l,r in zip(u,v))
  landing=[start[0]+4.56*x-2.39*y,start[1]+4.56*y+2.39*x]
  gap=math.dist(pin,landing)
  pair=(int(row[3]),int(row[1]))
  if playable_leg and pair in riders:
   assert gap<13 and math.dist(station[0][6],landing)<13
   offsets[station[0][3]].append(gap)
 if visit:
  assert station and 'path' not in visit and gap<13
  path=[start]+[p for p,t in zip(points,d) if a<t<b]+[position(b)]
  visit.update(path=[[round(px,2),round(py,2)] for px,py in path],metres=round(b-a),
               destination=row[8],destArs=row[6],landingGap=round(math.dist(pin,landing),1))
 offset+=n*8+m*12
assert offset==len(network) and all('path' in v for v in visits)
def describe(distances):
 s=sorted(distances)
 return dict(matchedLegs=len(s),median_m=round(s[len(s)//2],2),p95_m=round(s[math.ceil(.95*len(s))-1],2),
             max_m=round(s[-1],2),within13_m=sum(x<13 for x in s))
coverage=[dict(district=bounds[i]['name'],stops=data['counts'][i],masts=masts['counts'][i],
               medianStops=sum(p[2]==i and p[5] for p in display),**describe(group))
          for i,group in enumerate(offsets)]
overall=describe([v for group in offsets for v in group])
print('Fitted landings vs official stop pins',overall)
assert all(item['matchedLegs']>0 for item in coverage)
# Compact single-copy street geometry, rounded to metre precision for the atlas.
nodes=[];ends=[]
for i in range(nn):
 x,y,z,k,g=struct.unpack_from('<fffii',geo,16+20*i)
 nodes.append((round(x),round(y)));ends.append(k)
assert sum(ends)==nlinks
roads=bytearray();seen=set();offset=16+nn*20
for i,num in enumerate(ends):
 for j in range(num):
  target,width=struct.unpack_from('<if',geo,offset)
  offset+=28
  edge=(min(target,i),max(target,i))
  if edge in seen:continue
  seen.add(edge)
  roads.extend(struct.pack('<4hB',*nodes[i],*nodes[target],min(255,round(width*4))))
summary=dict(landingQuality=overall,excluded=data["excluded"],coverage=coverage,visits=visits,frames=frames,rainStreaks=int(rain[1]),rainSplashes=int(rain[2]))
(out/'Checks.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2))
def emit(x):return json.dumps(x,ensure_ascii=False,separators=(',',':')).replace('<','\\u003c')
atlas=dict(calendar=base64.b64encode(calendar).decode(),coverage=coverage,roads=base64.b64encode(roads).decode(),points=display,regions=bounds,visits=visits,masts=masts['approaches'])
(out/'index.html').write_text((root/'Tools/commute.html').read_text().replace('__SEOUL_DATA__',emit(atlas)))
print('25 boarded. Unique captures',len(frames),out)
