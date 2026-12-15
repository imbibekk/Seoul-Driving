"""Check every serialized pad against its own compiled city polygon without using the fitter."""
import struct,zlib,json,hashlib,sys
from pathlib import Path
import shapely as g,numpy as np
from collections import Counter
root=Path(__file__).resolve().parents[1];dst=root/'Content/Metro'
ref=json.loads((root/'Reference/Heights/Roofs.json').read_bytes())
targets={(r['key'],r['index']):r for r in ref['sites']}
assert len(targets)==25 and len(set(r['district'] for r in ref['sites']))==25
assert len(ref['anchors'])==6
files=sorted((dst/'Heights').glob('*.bin'))
counts=Counter();sites=set();areas=0;buildings=0
assert len(files)==len(ref['tiles'])==762
for f in files:
 key=f.stem
 data=zlib.decompress((dst/f.name).read_bytes()[4:])
 n=struct.unpack_from('<i',data,50816)[0];p=50820;polys={}
 stream=f.read_bytes()
 assert hashlib.sha256(stream).hexdigest()==ref['tiles'][key]
 magic,num=struct.unpack_from('<ii',stream)
 assert magic==0x524f4632 and len(stream)==8+36*num
 mounts=list(struct.iter_unpack('<i4fiiif',stream[8:]));idx=[r[0] for r in mounts]
 assert idx==sorted(set(idx))
 lookup=set(idx);buildings+=n
 for i in range(n):
  h,k,nr,np_,nt=struct.unpack_from('<fiiii',data,p);p+=20+4*nr
  if i in lookup:
   assert h>=6.8 and k not in (3,4,5) and nr==1
   polys[i]=np.frombuffer(data,'<f4',np_*2,p).reshape(-1,2)
   if (key,i) in targets:
    t=targets[key,i]
    assert h==t['height'] and polys[i].tolist()==t['ring']
  p+=np_*8+nt*4
 if not mounts:continue
 assert len(polys)==num
 batches=list(polys.values())
 outline=g.polygons(g.linearrings(np.concatenate(batches),indices=np.repeat(np.arange(num),list(map(len,batches)))))
 pads=[]
 for i,x,y,u,v,tier,seed,ink,plant in mounts:
  assert abs(u*u+v*v-1)<.00001 and 0<=tier<=4
  assert (tier==4)==((key,i) in targets)
  if tier==4:
   sites.add((key,i))
   assert np.linalg.norm(np.array(targets[(key,i)]['at'])-[x,y])<.003
  w,d=[(4.5,3.7),(8.5,5.5),(14.8,9.8),(23,16),(23,16)][tier]
  pads.append([(x+u*a-v*b,y+v*a+u*b) for a,b in [(-w/2,-d/2),(w/2,-d/2),(w/2,d/2),(-w/2,d/2)]])
  counts[tier]+=1;areas+=w*d
 inside=g.contains_properly(outline,g.polygons(pads))
 assert np.all(inside),(key,np.flatnonzero(~inside))
assert sites==targets.keys() and {str(k):v for k,v in counts.items()}==ref['counts']
print('Tiles',len(files),'building records',buildings,'strictly contained roofs',sum(counts.values()),'square metres of pads',round(areas))
print('Tiers',sorted(counts.items()),'walkable sites',len(sites))
