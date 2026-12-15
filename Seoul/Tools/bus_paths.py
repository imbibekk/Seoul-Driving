"""Build game legs. Source stop order is fixed. Road alignments between them are approximations."""
from pathlib import Path
from collections import Counter
import struct,json,zlib,sys,math
import numpy as np
import shapely as g
from crosswalks import tile
D=Path(sys.argv[1]);base=Path(__file__).resolve().parents[1]
db=base/'Content/Metro';ref=base/'Reference/Metro'
rows=json.loads((D/'stops.json').read_bytes());source=json.loads((D/'source.json').read_bytes())
districts=sorted(source.pop('districts'),key=lambda q:q['name'])
raw=(D/'draft.bin').read_bytes();off=0;arcs=[];pts=[];ends=[];clearance=[]
while off<len(raw):
 route,line,seq,first,last,a,b,n,light=struct.unpack_from('<5i2f2i',raw,off);off+=36
 p=np.frombuffer(raw,'<f4',n*2,off).reshape(-1,2);off+=8*n;signals=raw[off:off+12*light];off+=12*light
 length=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
 def sample(s):return np.array([np.interp(s,length,i) for i in p.T])
 def pose(s):
  u=sample(s+1.65)-sample(s-1.65);u/=np.linalg.norm(u);v=np.array([-u[1],u[0]])
  return sample(s)+u*4.56+v*2.39,u,v
 q,u,v=pose(a);r,w,t=pose(b)
 ends.append([q,r])
 clearance.append([q,r,q+v*.53,r+t*.53,q-u*4.56,r-w*4.56,q+u*1.4,r+w*1.4])
 pts.append(p)
 arcs.append((route,line,seq,first,last,a,b,n,light,signals,p,length,np.array([q,r])))
def mask(p):
 shape=p.shape[:-1]
 p=p.reshape(-1,2)
 coords=np.floor(p).astype(np.int32)
 keys=coords//1000
 idx=keys[:,0]*100+keys[:,1];s=idx.argsort()
 dest=np.zeros((len(idx),4),dtype='u1')
 for group in np.split(s,np.where(np.diff(idx[s]))[0]+1):
  i,j=keys[group[0]]
  file=db/'Ground'/f'{i}_{j}.bin'
  if not file.exists():continue
  data=np.frombuffer(zlib.decompress(file.read_bytes()[4:]),np.uint8).reshape(1024,1024,4)
  u,v=(coords[group]%1000+12).T
  dest[group]=data[v,u]
 return dest.reshape(*shape,4)
road=mask(np.concatenate(pts))
platform=mask(np.array(clearance))
gaps=np.array(ends)
clear=(platform[:,:,0].min(1)>19)&(platform[:,:,1].max(1)==0)
counts=np.cumsum([len(p) for p in pts])
ok=(road[:,0]>=46)&(road[:,1]==0)&(road[:,3]<=35)
usable=np.minimum.reduceat(ok,np.r_[0,counts[:-1]])
print('Path clearance',usable.sum(),'stop clearance',clear.sum(),'both',(usable&clear).sum())
candidates=usable&clear
trees=[]
for f in db.glob('*[0-9]_*[0-9].bin'):
 if not f.stem.startswith(('Styles','META')):trees.append(tile(f)[3])
tr=np.concatenate(trees)
# Reject boarding positions close to a mapped tree.
tree=g.STRtree(g.points(tr))
dist=tree.query(g.points(gaps.reshape(-1,2)),predicate='dwithin',distance=1.16)
candidates[dist[0]//2]=False
town=np.full((len(arcs),2),-1)
for i,d in enumerate(districts):
 town[g.contains_xy(g.Polygon(d['ring']).buffer(0),gaps[:,:,0],gaps[:,:,1])]=i
candidates &= (town>=0).all(1)
def field(s):
 return s.replace('|',' ').replace('\n',' ')
def text(n):return str(n)
lines=[];bin=bytearray();delta=[];towns=Counter();services=Counter();nodes=set()
for k in np.flatnonzero(candidates):
 route,line,seq,first,last,a,b,n,light,signals,p,length,stands=arcs[k]
 left,right=rows[str(first)],rows[str(last)]
 offsets=np.linalg.norm(stands-np.array([left[2:],right[2:]]),axis=1)
 if max(offsets)>10.:continue
 nodes.update([first,last]);delta.extend(offsets)
 towns[int(town[k,0])]+=1;services[line]+=1
 lines.append('|'.join(map(str,[route,line,seq,first,last,left[0],right[0],field(left[1]),field(right[1]),town[k,0],town[k,1]])))
 bin+=struct.pack('<iiff',n,light,a,b)+p.tobytes()+signals
 if line in [271,708,601] and ('광화문' in str(left)+str(right) or '홍대' in str(left)+str(right)):
  print(len(lines)-1,line,seq,left[:2],right[:2],int(b-a))
assert len(towns)==25
(db/'services.txt').write_text('\n'.join(lines)+'\n')
buf=struct.pack('<ii',0x53425431,len(lines))+bin
(db/'transit.bin').write_bytes(struct.pack('<i',len(buf))+zlib.compress(buf,5))
meta=dict(source=source,draft=len(arcs),legs=len(lines),lines=len(services),distinct_stops=len(nodes),districts={d['name']:towns[i] for i,d in enumerate(districts)},offsets_m=dict(zip(['median','p95','max'],np.round(np.percentile(delta,[50,95,100]),3))),services=dict(sorted(services.items())))
(ref/'Transit.json').write_text(json.dumps(meta,indent=2,ensure_ascii=False)+'\n')
print({k:v for k,v in meta.items() if k not in ('services','source')})
