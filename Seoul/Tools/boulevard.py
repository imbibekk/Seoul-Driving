"""Construct lane paint runs for every city tile using the seoul-drive snapshot."""
from pathlib import Path
from collections import Counter,defaultdict
import json,sys,math,struct,zlib,hashlib
import numpy as np
import shapely as g
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro'
ref=Path(sys.argv[1])/'public/data/seoul'
out=db/'Boulevard';out.mkdir(exist_ok=True)
stats=Counter()
files={};pieces=[];start=defaultdict(list);sourcehash=hashlib.sha256()
def vertex(p):return tuple(round(float(v)*8) for v in p)
for f in sorted(db.glob('*[0-9]_*[0-9].bin')):
 data=zlib.decompress(f.read_bytes()[4:]);offset=50816
 def take(fmt):
  global offset
  x=struct.unpack_from('<'+fmt,data,offset);offset+=struct.calcsize('<'+fmt);return x
 for _ in range(take('i')[0]):
  _,_,n,v,t=take('fiiii');offset+=n*4+v*8+t*4
 tile=(ref/(f.stem+'.json')).read_bytes();sourcehash.update(tile)
 roads=[r for r in json.loads(tile)['roads'] if len(r['points'])>1]
 assert len(roads)==take('i')[0]
 files[f.name]=[]
 for r in roads:
  w,flags,lanes,n=take('fiii')
  p=np.frombuffer(data,'<f4',n*3,offset).reshape(-1,3)[:,:2].astype(float);offset+=12*n
  sel=np.r_[True,np.hypot(*np.diff(p,axis=0).T)>.08];p=p[sel]
  if flags&1 or len(p)<2:
   files[f.name].append(-1);continue
  road=g.LineString(p);index=len(pieces)
  id_=r['id'];layer=r.get('layer',0) or 0
  try:speed=int(r.get('maxspeed') or 0)
  except (TypeError,ValueError):speed=0
  if speed not in range(10,111,5):speed=0
  stats['speed_from_source']+=bool(speed)
  stats['lanes_from_source']+=int(bool(r.get('lanes')))
  stats['motor_fragments']+=1
  if w>=5.5:stats['marked_fragments']+=1
  files[f.name].append(index)
  pieces.append((road,w,flags,lanes,id_,layer,speed,vertex(p[-1])))
  start[id_,vertex(p[0])].append(index)
print('read',stats,len(files),flush=True)
lines=np.array([r[0] for r in pieces]);W=np.array([r[1] for r in pieces])
flags=np.array([r[2] for r in pieces]);levels=np.array([r[5] for r in pieces]);ids=np.array([r[4] for r in pieces])
length=g.length(lines);tr=g.STRtree(lines)
blocked=defaultdict(list)
def block(i,s,t):
 if t>0 and s<length[i]:blocked[int(i)].append((max(0.,s),min(length[i],t)))
# Resolve crossing angles from the local tangent instead of the end-to-end chord.
a,b=tr.query(lines,predicate='intersects')
take=(a<b)&(ids[a]!=ids[b])&(levels[a]==levels[b])&((flags[a]&2)==(flags[b]&2))&((W[a]>=5.5)|(W[b]>=5.5))
a=a[take];b=b[take]
contacts,j=g.get_parts(g.intersection(lines[a],lines[b]),return_index=True)
mask=g.get_type_id(contacts)==0;contacts=contacts[mask];j=j[mask];a=a[j];b=b[j]
def align(index):
 l=lines[index];u=g.line_locate_point(l,contacts)
 d=g.get_coordinates(g.line_interpolate_point(l,u+3))-g.get_coordinates(g.line_interpolate_point(l,np.maximum(0.,u-3)))
 return u,d/np.maximum(.0001,np.hypot(*d.T))[:,None]
u,A=align(a);v,B=align(b)
c=np.abs(np.sum(A*B,axis=1));sin=np.sqrt(np.clip(1-c*c,0,1))
for i,k,s,t,ang,cs in zip(a,b,u,v,sin,c):
 if ang<.22 and (s<.3 or length[i]-s<.3) and (t<.3 or length[k]-t<.3):continue
 if ang<.12:continue
 stats['junction_pairs']+=1
 for left,right,d,y in [(i,k,s,t),(k,i,t,s)]:
  if W[left]<5.5:continue
  # A minor driveway joining an arterial does not break the arterial lanes.
  if d>4. and length[left]-d>4. and min(y,length[right]-y)<1. and W[left]>W[right]*1.5:continue
  gap=min(21.,(W[right]*.5+W[left]*cs*.29)/max(.4,ang)+.82)
  block(left,d-gap,d+gap)
# Registered pedestrian crossings interrupt lane paint. Keep all markings level-specific.
crossings=json.loads((ref.parent/'seoul-street-features.json').read_bytes())
print('features',Counter(q[1] for q in crossings),flush=True)
zebra=[q[2:4] for q in crossings if q[1] in ('crossing','crosswalk','crossing_signals','crossing_signal','crossing_uncontrolled')]
if zebra:
 pts=g.points(zebra)
 i,j=tr.query(pts,predicate='dwithin',distance=15.)
 sel=(W[j]>=5.5)&((flags[j]&2)==0)&(g.distance(lines[j],pts[i])<=W[j]*.5+.3)
 j=j[sel];i=i[sel]
 dist=g.line_locate_point(lines[j],pts[i])
 for k,d in zip(j,dist):block(k,d-2.43,d+2.43)
 stats['crossing_cuts']=len(j)
# Carry paint phase through tile splits of the same source way.
phases={};following={};prior=set()
for i,(_,_,_,_,name,_,_,end) in enumerate(pieces):
 hits=[k for k in start.get((name,end),[]) if k!=i]
 if len(hits)==1:following[i]=hits[0];prior.add(hits[0])
for i in sorted(range(len(pieces)),key=lambda q:q in prior):
 s=(int(pieces[i][4])%180)*.05
 while i not in phases:
  phases[i]=s;s=(s+length[i])%180.
  if i not in following:break
  i=following[i];stats['linked_fragments']+=1
audit=[];sum_m=0.;total_m=0.
for file,index in files.items():
 payload=bytearray(struct.pack('<ii',0x424c5631,len(index)))
 for slot,i in enumerate(index):
  if i<0:
   payload+=struct.pack('<ffii',0.,0.,0,0);continue
  line,w,flag,lanes,name,_,speed,_=pieces[i]
  runs=[];d=0.;l=length[i]
  if w>=5.5:
   total_m+=l
   for left,right in sorted(blocked[i])+[(l,l)]:
    if left>d+3.25:runs.append((d,left))
    d=max(d,right)
  payload+=struct.pack('<ffii',l,phases[i],speed,len(runs))
  for s,t in runs:
   payload+=struct.pack('<ff',s,t)
   span=t-s;sum_m+=span;stats['paint_runs']+=1
   if span>=24:stats['arrow_runs']+=1
   if speed and span>=42:stats['speed_runs']+=1
   if span>=42 and speed and len(audit)<500:
    audit.append([file,slot,name,w,lanes,speed,round(s,3),round(t,3)])
 (out/file).write_bytes(payload)
stats.update(tiles=len(files),eligible_km=round(total_m*.001,3),painted_km=round(sum_m*.001,3))
print(stats)
(root/'Reference/Metro/Boulevard.json').write_text(json.dumps(dict(source='seoul-drive public/data/seoul, public/data/seoul-street-features.json',tiles_sha256=sourcehash.hexdigest(),stats=stats,examples=audit),indent=1)+'\n')
