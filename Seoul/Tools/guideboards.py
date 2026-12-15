"""Place free-standing overhead road identifiers for selected mapped corridors.
The board text is a game romanization, not a survey of sign locations."""
import sys,json,math,struct,collections,zlib
from pathlib import Path
import numpy as np
from functools import lru_cache
root=Path(__file__).resolve().parents[1]
ref=Path(sys.argv[1])/'public/data/seoul';db=root/'Content/Metro'
names=[row.split('\t') for row in (root/'Tools/arterials.tsv').read_text().splitlines()]
lookup={name:i for i,(name,en) in enumerate(names)}
starts=[(float(x),float(y),math.cos(float(z)),math.sin(float(z))) for n,x,y,z in (r.split('|') for r in (db/'index.txt').read_text().splitlines())]
@lru_cache(72)
def ground(key):
 tile=db/'Ground'/key
 if tile.is_file():return np.frombuffer(zlib.decompress(tile.read_bytes()[4:]),'u1').reshape(1024,1024,4)
def available(x,y):
 ix,iy=math.floor(x),math.floor(y)
 image=ground(f'{ix//1000}_{iy//1000}.bin')
 if image is None:return False
 wall,water,g,road=image[12+iy%1000,12+ix%1000]
 return water<10 and wall>=30 and road>0
candidates=[]
alltiles=sorted((db/'Boulevard').glob('*.bin'))
for file in alltiles:
 tile=json.loads((ref/(file.stem+'.json')).read_bytes())
 data=file.read_bytes();magic,n=struct.unpack_from('<ii',data);o=8
 roads=[r for r in tile['roads'] if len(r['points'])>=2]
 assert len(roads)==n
 ix,iy=map(int,file.stem.split('_'))
 nearby=[p for p in starts if abs(p[0]-ix*1000-500)<610 and abs(p[1]-iy*1000-500)<610]
 for k,r in enumerate(roads):
  length,phase,limit,count=struct.unpack_from('<ffii',data,o);o+=16
  runs=np.frombuffer(data,'<f4',count=count*2,offset=o).reshape(-1,2).tolist();o+=8*count
  idx=lookup.get(r['name'])
  if idx is None or r['width']<8.8 or r['bridge'] or not count:continue
  half=r['width']*.5
  s=0
  for (x,y),(u,v) in zip(r['points'],r['points'][1:]):
   d=math.hypot(u-x,v-y);prior=s;s+=d
   if d<9:continue
   dx,dy=(u-x)/d,(v-y)/d
   for a,b in runs:
    l=max(3.,a-prior+5.2);h=min(d-3.,b-prior-5.2)
    if h<l or b-a<20:continue
    for t in np.linspace(l,h,math.ceil((h-l)/8)+1).tolist():
     X=x+t*dx;Y=y+t*dy
     for sign in ([1] if r['oneway'] else [1,-1]):
      fx,fy=dx*sign,dy*sign
      bonus=0
      for px,py,m,n in nearby:
       da=(X-px)*fx+(Y-py)*fy;dbank=abs((X-px)*fy-(Y-py)*fx)
       if dbank<2.5 and fx*m+fy*n>.93 and 28.<da<96.:
        bonus=max(bonus,300.-abs(da-53.)*3.)
      if idx==0 and abs(X-24.5)<5 and abs(Y-151)<6 and fy<-.93:bonus=500.-abs(Y-151)
      bank=half+1.37
      if not all(available(X-fy*bank+fx*q,Y+fx*bank+fy*q) for q in [-.75,0,.75]):continue
      rating=bonus+min(36.,b-a)*.31+min(28.,t,d-t)*.37+math.sin(X*1.33+Y*.19)
      candidates.append((rating,file.name,k,idx,X,Y,fx,fy,half,1 if r['oneway'] else 0,r['id']))
 assert o==len(data)
bycell=collections.defaultdict(list);tiles=collections.defaultdict(list);audit=[]
for score,key,slot,idx,x,y,fx,fy,w,one,way in sorted(candidates,reverse=True):
 i,j=math.floor(x/410),math.floor(y/410)
 if any(math.hypot(px-x,py-y)<(390 if q==idx and fx*ux+fy*uy>.2 else 111 if q==idx else 84) for k in range(i-1,i+2) for l in range(j-1,j+2) for px,py,ux,uy,q in bycell[k,l]):continue
 bycell[i,j].append((x,y,fx,fy,idx))
 tiles[key].append(struct.pack('<5fii',x,y,fx,fy,w,one,idx))
 audit.append([key,slot,way,idx,round(x,3),round(y,3),round(fx,5),round(fy,5)])
out=db/'Guideboards';out.mkdir(exist_ok=True)
for f in alltiles:(out/f.name).write_bytes(struct.pack('<i',len(tiles[f.name]))+b''.join(tiles[f.name]))
report=dict(source='seoul-drive/public/data/seoul',count=len(audit),distinct=len(set(r[3] for r in audit)),labels=names,columns=['tile','index','way','label','east_m','south_m','dx','dy'],placements=audit)
(root/'Reference/Metro/Guideboards.json').write_text(json.dumps(report,ensure_ascii=False,separators=(',',':')))
print(report['count'],report['distinct'],[n for i,n in enumerate(names) if not any(r[3]==i for r in audit)])
print(audit[:5])
