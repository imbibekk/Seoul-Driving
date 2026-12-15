"""Emit checked field replacements for all detail levels, street paint and the directed traffic network."""
from pathlib import Path
import sys,struct,zlib,json,math,hashlib,collections
import numpy as np
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';out=root/'Reference/Survey'
cache=Path(sys.argv[1]);raw=lambda f:zlib.decompress((db/f).read_bytes()[4:])
read=lambda f:json.loads(f.read_bytes())
buildings=read(out/'Buildings.json');roads=read(out/'Roads.json')
bb={(q['tile'],q['index']):q for q in buildings};rr={(q['tile'],q['index']):q for q in roads}
edits=collections.defaultdict(dict)
def change(f,data,offset,fmt,value):
 orig=data[offset:offset+struct.calcsize('<'+fmt)]
 dest=struct.pack('<'+fmt,value)
 if orig==dest:return
 assert offset>=0 and len(dest)==len(orig) and offset not in edits[f]
 edits[f][offset]=(orig,dest)
routes=raw('lanes.bin');_,nc,ac,sg=struct.unpack_from('<4i',routes)
node=np.frombuffer(routes,'<f4',5*nc,16).reshape(-1,5)
pos=16+nc*20;seg=collections.defaultdict(list)
def edgekey(u,v,way):
 a,b=(tuple(round(float(t)*10) for t in p[:2]) for p in [u,v]);return way,min(a,b),max(a,b)
ways={r['way'] for r in roads}
for a in range(nc):
 for _ in range(struct.unpack_from('<i',routes,16+20*a+12)[0]):
  b,w,s,flags,n,way=struct.unpack_from('<iffiiQ',routes,pos)
  if way in ways:seg[edgekey(node[a],node[b],way)].append(pos)
  pos+=28
assert pos+16*sg==len(routes)
world=(db/'world.bin').read_bytes();off=8+20*762;nt=struct.unpack_from('<i',world,off-4)[0]
sky={}
for j in range(nt):
 ptr=off+j*24;x,y,_,w,d,h=struct.unpack_from('<6f',world,ptr)
 sky[(round(x,1),round(y,1),round(h,1))]=ptr
log=collections.Counter();visited=set();extra=[];checks=[]
for key in sorted({k for k,_ in list(bb)+list(rr)}):
 f=key+'.bin';data=raw(f);pos=50816
 def take(fmt):
  global pos
  a=struct.unpack_from('<'+fmt,data,pos);pos+=struct.calcsize('<'+fmt);return a
 mid='Landscape/'+f;region=raw(mid);trees,nb=struct.unpack_from('<ii',region,12)
 footprints=np.frombuffer(region,'<f4',nb*7,24+262144+8*trees).reshape(-1,7)
 style='Styles/'+f
 styles=(db/style).read_bytes() if (db/style).exists() else b''
 for i in range(take('i')[0]):
  at=pos;h,kind,nr,nv,ni=take('fiiii');end=struct.unpack_from('<i',data,pos)[0]
  p=np.frombuffer(data,'<f4',2*nv,pos+4*nr).reshape(-1,2);pos+=nr*4+nv*8+ni*4
  if (key,i) not in bb:continue
  b=bb[key,i];assert abs(h-b['previous'])<.01
  height=b['height'];change(f,data,at,'f',height);log['close']+=1
  if b['floors']:change(style,styles,4*i,'B',b['floors'])
  x,y=(p.min(0)+p.max(0))*.5;w,d=p.max(0)-p.min(0)
  if h>39 and max(w,d)>7:
   address=sky.get((round(float(x),1),round(float(y),1),round(h,1)))
   assert address,(key,i,x,y,h)
   change('world.bin',world,address+20,'f',height);log['far']+=1
  elif height>39 and max(w,d)>7:extra.append([float(x),float(y),float(w),float(d),height])
  if nb:
   distance=np.linalg.norm(footprints[:,:2]-[x,y],axis=1)
   ii=np.flatnonzero((distance<max(w,d)*.3)&(np.abs(footprints[:,4]-h)<.01))
   if len(ii):
    k=int(ii[distance[ii].argmin()]);change(mid,region,24+262144+8*trees+28*k+16,'f',height);log['mid']+=1
 board='Boulevard/'+f;paint=(db/board).read_bytes();ptr=8
 for i in range(take('i')[0]):
  at=pos;w,flags,n,count=take('fiii');pts=np.frombuffer(data,'<f4',count*3,pos).reshape(-1,3);pos+=12*count
  orig,parts=struct.unpack_from('<ii',paint,ptr+8);lim=ptr+8;ptr+=16+8*parts
  if (key,i) not in rr:continue
  row=rr[key,i];ww,nn,ss=row['new'];assert abs(w-row['old'][0])<.01 and [n,orig]==row['old'][1:],(key,i,w,n,orig,row)
  change(f,data,at,'f',ww);change(f,data,at+8,'i',nn);change(board,paint,lim,'i',ss)
  log['roads']+=1
  for a,b in zip(pts,pts[1:]):
   for j in seg.get(edgekey(a,b,row['way']),[]):
    if j in visited:continue
    visited.add(j)
    _,ew,s,flags,lanes,way=struct.unpack_from('<iffiiQ',routes,j)
    if flags&2:continue
    if abs(ew-w)>.02 or lanes!=n:continue
    change('lanes.bin',routes,j+4,'f',ww);change('lanes.bin',routes,j+16,'i',nn)
    if ss and ss!=orig:
     change('lanes.bin',routes,j+8,'f',min(21,max(3.5,ss/3.6)));change('lanes.bin',routes,j+12,'i',flags|16)
    log['directed_links']+=1
 assert ptr==len(paint)
assert log['roads']==len(rr) and log['close']==len(bb)
# Heights for skyline proxies newly above the 39 m drawing threshold.
buf=bytearray(struct.pack('<3i',0x53565231,len(extra),len(edits)))
for vals in extra:buf+=struct.pack('<5f',*vals)
hashes={}
for file,changes in sorted(edits.items()):
 hashes[file]=hashlib.sha256((db/file).read_bytes()).hexdigest()
 buf+=struct.pack('<32si',file.encode(),len(changes))
 assert len(file)<32
 for offset,(old,new) in sorted(changes.items()):
  buf+=struct.pack('<ii4s4s',offset,len(old),old,new)
log['skyline_additions']=len(extra);log['fields']=sum(map(len,edits.values()))
print(log)
(db/'Survey/Corrections.bin').write_bytes(buf)
src=read(cache/'sources.json');src['south-korea.osm.pbf']=read(cache/'osm.json')['sha256']
(out/'Audit.json').write_text(json.dumps(dict(counts=log,inputs=src,original_files=hashes,corrections=hashlib.sha256(buf).hexdigest()),indent=1))
