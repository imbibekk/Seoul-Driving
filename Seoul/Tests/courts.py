"""Validate source outlines, ordered City IDs and the actual geometry consumed on Mac."""
from pathlib import Path
import sys,math,json,struct,zlib,hashlib,collections
import numpy as np
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
from court_sites import records
ref=root/'Reference/Courts';city=root/'Content/Metro'
def read(p):return json.loads((ref/p).read_text())
def sha(raw):return hashlib.sha256(raw).hexdigest()
source=read('Sites.json');models=read('Models.json')
if len(sys.argv)>1:
 for k,digest in source['sources'].items():assert sha((Path(sys.argv[1])/'public/data'/k).read_bytes())==digest
assert len(models['sites'])==len(source['sites'])==181
assert sum(m['palace'] for m in source['sites'])==76
assert len(models['tiles'])==7 and len(models['views'])==12
lookup={};count=0;faces=0
for tile in models['tiles']:
 key=tile['key'];data=(city/'Courts'/(key+'.bin')).read_bytes()
 assert sha(data)==tile['sha256']
 rows={n:(h,k,r) for n,h,k,r in records(key)}
 tag,n=struct.unpack_from('<ii',data)
 assert tag==0x47574731 and n==tile['count']
 cursor=8;prev=-1
 for k in range(n):
  slot,num,x,y,top,recorded,bx,by=struct.unpack_from('<ii6f',data,cursor);cursor+=32
  assert prev<slot and 0<num<100000;prev=slot
  m=models['sites'][count];s=source['sites'][count];count+=1
  assert slot==m['index']==s['index'] and key==m['key']==s['key']
  assert m['id']==s['id'] and num==m['triangles'] and abs(top-m['model_top'])<.006
  h,kind,ring=rows[slot]
  assert h==recorded==s['height'] and kind==s['kind'] and (kind==4)==s['palace']
  assert ring==np.array(s['outline'],dtype='<f4').tobytes()
  assert math.dist([x,y],s['center'])<.001 and math.dist([bx,by],np.array(s['outline']).min(axis=0))<.001
  triangles=np.frombuffer(data,dtype=[('color','<u4'),('vertices','<f4',(3,3))],count=num,offset=cursor)
  cursor+=40*num;faces+=num
  p=triangles['vertices'].astype(float)
  assert np.isfinite(p).all() and p[:,:,2].max()<=top+.05 and p[:,:,2].min()>-2
  assert np.max(abs(p[:,:,:2]-[x,y]))<130 and len(np.unique(triangles['color']))>=5
  assert abs(np.linalg.norm(m['u'])-1)<1.e-5
  lookup[key,slot]=m
 assert cursor==len(data)
assert len(lookup)==count==181
for v in models['views']:
 m=lookup[v['key'],v['index']]
 assert v['name']==m['name'] and math.dist(v['aim'][:2],m['center'])<.002
assert len({v['name'] for v in models['views']})==12
print(count,'matched buildings,',faces,'triangles,',len(models['tiles']),'City tiles, 12 distinct cameras')
print(collections.Counter(m['roof'] for m in lookup.values()))
