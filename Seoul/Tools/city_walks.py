"""Assemble continuous walks from walkways.py outputs (metres east and south).
Requires numpy, shapely 2, ../Views/Districts.json from Districts.py for scouting.
"""
import numpy as np,struct,shapely as g,zlib,json
from pathlib import Path
base=Path(__file__).resolve().parents[1]
root=base/'Content/Metro'
files=sorted((root/'Pavements').glob('*.bin'))
paths=np.vstack([np.fromfile(f,dtype='<f4',offset=4).reshape(-1,2,2) for f in files]).astype(float)
p=paths.reshape(-1,2)
def length(a):return np.linalg.norm(a,axis=-1)
def dot(a,b):return (a*b).sum(-1)
u=p-p[np.arange(len(p))^1];u/=length(u)[:,None]
pts=g.points(p)
i,j=g.STRtree(pts).query(pts,predicate='dwithin',distance=8.25)
k=i<j;i,j=i[k],j[k]
# Leave two metres each side of the join to let the curve take a corner.
a=p[i]-2*u[i];b=p[j]-2*u[j]
d=b-a;size=length(d);cosine=-dot(u[i],u[j])
k=(cosine>-.48)&(dot(u[i],d)>.12*size)&(dot(-u[j],d)>.12*size)&(size>2.45)
i,j,a,b,size,cosine=(q[k] for q in (i,j,a,b,size,cosine))
h=size[:,None]*np.clip(.35+.13*(1-cosine[:,None]),.35,.52)
t=np.linspace(0,1,11)[None,:,None];v=1-t
curve=a[:,None,:]*v**3+3*v**2*t*(a+h*u[i])[:,None,:]+3*v*t**2*(b+h*u[j])[:,None,:]+b[:,None,:]*t**3
ds=np.diff(curve,axis=1);direction=ds/length(ds)[:,:,None]
ok=(dot(direction[:,1:],direction[:,:-1]).min(1)>.92)&(length(ds).min(1)>.10)
joins=g.linestrings(curve);straight=g.linestrings(paths)
print(len(files),len(paths),len(joins),flush=True)
# Validate full straights and curved connectors, including across file seams.
lines=np.r_[straight,joins];lookup=g.STRtree(lines);good=np.r_[np.ones(len(paths),bool),ok]
for fi,file in enumerate(files):
 buf=zlib.decompress((root/file.name).read_bytes()[4:]);n=50816;obstacles=[];roads=[];radii=[]
 def get(fmt):
  global n
  vals=struct.unpack_from('<'+fmt,buf,n);n+=struct.calcsize('<'+fmt);return vals
 for _ in range(get('i')[0]):
  height,kind,nr,npnt,ni=get('fiiii')
  end=get('i')[0];n+=4*(nr-1)
  obstacles.append(g.Polygon(np.frombuffer(buf,dtype='<f4',offset=n,count=end*2).reshape(-1,2)))
  n+=8*npnt+4*ni
 for _ in range(get('i')[0]):
  w,flags,lanes,count=get('fiii')
  road=np.frombuffer(buf,dtype='<f4',offset=n,count=count*3).reshape(-1,3)[:,:2]
  n+=12*count
  if flags&3:continue
  roads.append(g.LineString(road));radii.append(w/2+.34)
 trees=get('i')[0]
 if trees:obstacles.extend(g.points(np.frombuffer(buf,dtype='<f4',offset=n,count=trees*3).reshape(-1,2+1)[:,:2]))
 if obstacles:good[lookup.query(obstacles,predicate='dwithin',distance=.60)[1]]=False
 if roads:good[lookup.query(roads,predicate='dwithin',distance=radii)[1]]=False
 if fi%150==0:print(fi,good.sum(),flush=True)
kept=good[:len(paths)]
valid=good[len(paths):]&kept[i//2]&kept[j//2]
matching={}
for ix in np.argsort(size+2*(1-cosine),kind='stable'):
 if valid[ix] and i[ix] not in matching and j[ix] not in matching:
  matching[i[ix]]=(j[ix],ix,1)
  matching[j[ix]]=(i[ix],ix,-1)
used=set();chains=[];scouts=[];nloops=0;distances=[];tilejoins=0
for entry in [x for x in range(len(p)) if x not in matching]+list(range(len(p))):
 if entry//2 in used or not kept[entry//2]:continue
 start=entry;loop=start in matching;nloops+=loop
 points=[p[start]-u[start]*(2 if loop else 0)];d0=0
 while True:
  used.add(entry//2);tip=entry^1
  if tip not in matching:points.append(p[tip]);break
  nxt,ix,step=matching[tip]
  tilejoins+=int(np.any(np.floor(p[tip]/1000)!=np.floor(p[nxt]/1000)))
  arc=curve[ix,::step];before=length(arc[0]-points[-1]);arcsize=length(np.diff(arc,axis=0)).sum()
  if before>9 and length(p[nxt^1]-p[nxt])>13 and cosine[ix]<.55:
   scouts.append([len(chains),d0+before,d0+before+arcsize,*arc[5],cosine[ix]])
  d0+=before+arcsize;points.extend(arc);entry=nxt
  if entry==start:break
  assert entry//2 not in used
 arr=np.asarray(points,dtype='<f4');s=length(np.diff(arr.astype(float),axis=0))
 assert s.min()>.08
 distances.append(s.sum());chains.append((loop,arr))
assert len(used)==kept.sum()
with (root/'walknet.bin').open('wb') as f:
 f.write(struct.pack('<ii',0x534C5731,len(chains)))
 for loop,arr in chains:
  f.write(struct.pack('<i',-len(arr) if loop else len(arr)));f.write(arr.tobytes())
out=base/'Reference'/'Walks';out.mkdir(exist_ok=True)
stats=dict(tiles=len(files),input_spans=len(paths),retained=int(kept.sum()),links=len(matching)//2,across_tile_edges=tilejoins,routes=len(chains),loops=nloops,km=round(sum(distances)/1000,2),longest_m=round(max(distances),2),turn_candidates=len(scouts))
(out/'Network.json').write_text(json.dumps(stats,indent=2)+'\n')
print(stats)
np.savetxt(out/'Corners.csv',scouts,fmt=['%d']+['%.4f']*5,delimiter=',',header='path,enter,leave,east,south,cosine')
