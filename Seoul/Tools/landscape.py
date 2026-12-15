"""Compile woodland stands, distant buildings, bridge profiles and regional elevation."""
import json,math,sys,struct,zlib
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from collections import Counter
root=Path(__file__).resolve().parents[1];d=root/'Content/Metro';src=Path(sys.argv[1])/'public/data/seoul'
out=d/'Landscape';out.mkdir(exist_ok=True)
horizon=json.loads((src/'horizon.json').read_bytes())
grid=np.asarray(horizon['values'],dtype='<f4')-horizon['baseline']
assert grid.size==361*345 and np.isfinite(grid).all()
(d/'basin.bin').write_bytes(struct.pack('<5i',*(horizon[k] for k in ['x0','z0','step','cols','rows']))+grid.tobytes())
stats=Counter()
for seq,path in enumerate(sorted(d.glob('*[0-9]_*[0-9].bin'))):
 x,y=map(int,path.stem.split('_'));ox=x*1000;oy=y*1000
 rec=json.loads((src/(path.stem+'.json')).read_bytes())
 img=Image.new('L',(500,500));p=ImageDraw.Draw(img)
 for reg in rec['areas']:
  strength={'forest':255,'wood':255,'scrub':128,'park':75,'garden':61,'grass':12}.get(reg['kind'],0)
  if not strength:continue
  for i,r in enumerate([reg['ring']]+reg.get('holes',[])):
   if len(r)>=3:p.polygon([((a-ox)*.5,(b-oy)*.5)for a,b in r],fill=0 if i else strength)
 forest=np.asarray(img)
 mask=np.frombuffer(zlib.decompress((d/'Ground'/path.name).read_bytes()[4:]),'u1').reshape(1024,1024,4)
 # Match the ground shader UV. Four metres per texel plus a three-pixel skirt.
 coarse=((mask[0::4,0::4].astype('u2')+mask[0::4,3::4]+mask[3::4,0::4]+mask[3::4,3::4]+2)//4).astype('u1')
 rng=np.random.default_rng(5519+(x+28)*4096+y+24)
 iy,ix=np.indices((125,125))
 fx=ix.ravel()*8+rng.uniform(1.0,7.0,ix.size);fy=iy.ravel()*8+rng.uniform(1.0,7.0,iy.size)
 a=fx.astype(int);b=fy.astype(int)
 cover=forest[b//2,a//2]
 wall,water,green,road=mask[b+12,a+12].T
 keep=(green>128)&(water==0)&(wall>=96)&(road>=89)&(rng.uniform(0,255,len(a))<cover)
 keep&=(np.maximum(abs(fx+ox+13),abs(fy+oy-68))>285)
 fx=fx[keep];fy=fy[keep];k=cover[keep]
 height=rng.uniform(7.7,13.3,len(k))+np.where(k>200,1.1,-.6)
 pine=(np.sin((fx+ox)/62.)+np.cos((fy+oy)/71.)+rng.uniform(-1.2,1.2,len(k))>.32)&(k>120)
 trees=np.column_stack((fx*32,fy*32,height*1024,pine*32768+rng.integers(0,32768,len(k)))).astype('<u2')
 raw=zlib.decompress(path.read_bytes()[4:]);pos=50816
 def get(fmt):
  global pos
  row=struct.unpack_from('<'+fmt,raw,pos);pos+=struct.calcsize('<'+fmt);return row
 def coords(n,step):
  global pos
  q=np.frombuffer(raw,dtype='<f4',count=n*step,offset=pos).reshape(n,step)
  pos+=n*step*4;return q
 blocks=bytearray();nb=0
 total=get('i')[0]
 style=(d/'Styles'/path.name).read_bytes() if total else b''
 for j in range(total):
  h,kind,nr,npnt,ni=get('fiiii')
  n=get('i'*nr)[0];points=coords(npnt,2)[:n];pos+=ni*4
  if h<3.5 or kind==5:continue
  # A longest-wall oriented box retains a block's street alignment at distance.
  diff=np.roll(points,-1,axis=0)-points
  v=diff[(diff[:,0]**2+diff[:,1]**2).argmax()]
  angle=math.atan2(v[1],v[0]);c=math.cos(angle);s=math.sin(angle)
  rot=np.array([[c,-s],[s,c]])
  uv=points@rot
  lo,hi=uv.min(axis=0),uv.max(axis=0)
  cx,cy=(lo+hi)*.5@rot.T;w,l=hi-lo
  if w<2.75 or l<2.75 or w*l<36:continue
  floors,year,structure,seed=style[j*4:j*4+4]
  business=kind==2 or kind==1 and (h>22 or seed%3!=0) or (structure==1 and kind not in (3,6))
  design=(4+(0 if year and year<194 else seed%4)) if business else ((2 if seed%3==2 else 0) if structure==0 else (1 if seed%2 else 3) if kind==3 else (0 if seed%2 else 3) if year and year<194 else seed%4)
  blocks+=struct.pack('<ffffffi',cx,cy,w*.96,l*.96,h,angle,design+8*seed)
  nb+=1
 bridges=bytearray()
 for _ in range(get('i')[0]):
  w,flags,lanes,n=get('fiii');q=coords(n,3)
  if not(flags&2):continue
  for a,b in zip(q,q[1:]):
   if a[2]<-999 or b[2]<-999 or np.linalg.norm(a[:2]-b[:2])<.1:continue
   bridges+=struct.pack('<7f',*a,*b,w)
 count=len(bridges)//28
 payload=struct.pack('<Iiiiii',0x53554d31,x,y,len(trees),nb,count)+coarse.tobytes()+trees.tobytes()+blocks+bridges
 (out/path.name).write_bytes(struct.pack('<I',len(payload))+zlib.compress(payload,4))
 stats.update(tiles=1,trees=len(k),pine=int(pine.sum()),buildings=nb,bridge_spans=count)
 if seq%100==0:print(seq,stats,flush=True)
assert stats['tiles']==762
print(stats)
(root/'Reference/Metro/Landscape.json').write_text(json.dumps(dict(stats,regional_grid=[361,345],spacing_m=250,source=horizon['source']),indent=2)+'\n')
