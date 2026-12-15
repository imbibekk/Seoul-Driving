"""Generate geometry-only horizon and first-bounce transfer functions. All inputs are in the project."""
from pathlib import Path
import zlib,json,sys,hashlib,struct,gzip,subprocess
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro';out=db/'Light';ref=root/'Reference/Light';work=Path(sys.argv[1]).resolve()
for p in (out,ref,work):p.mkdir(exist_ok=True,parents=True)
def read(path):return json.loads((root/'Reference'/path).read_bytes())
def u(t):return list(map(int,t.split('_')))
tiles=sorted(p.stem for p in db.glob('*[0-9]_*[0-9].bin'));assert len(tiles)==762
heights={(r['tile'],r['index']):r['height'] for r in read('Survey/Buildings.json')}
heights.update({(r[0],r[1]):r[5] for r in read('Atlas/Heights.json')})
col={(r[0],r[1]):r[4] for r in read('Atlas/Materials.json') if r[4]}
with gzip.open(root/'Reference/Real/Applied.jsonl.gz','rt') as f:
 for line in f:
  r=json.loads(line)
  if r[7]:heights[r[0],r[1]]=r[7]
raw=lambda t:zlib.decompress((db/(t+'.bin')).read_bytes()[4:])
subprocess.run(['clang++','-O3','-std=c++20',str(root/'Tools/light_transport.cpp'),'-lz','-o',str(work/'transport')],check=True)
n=0
with (work/'basis').open('wb') as f:
 f.write(struct.pack('<i',len(tiles)))
 for t in tiles:f.write(struct.pack('<ii',*u(t))+raw(t)[12:40816])
 for t in tiles:
  data=raw(t);x,y=u(t);skin=(db/'Facades'/(t+'.bin')).read_bytes();grid=struct.unpack_from('<10201f',data,12)
  nb=struct.unpack_from('<i',data,50816)[0];p=50820
  for i in range(nb):
   h,k,r,v,m=struct.unpack_from('<fiiii',data,p);p+=20;begin=p
   p+=4*r
   a=struct.unpack_from('<'+'ff'*v,data,p);p+=8*v
   if k!=5:
    lo,hi=a[::2],a[1::2]
    gx=max(0,min(99,round((max(lo)+min(lo))*.05-100*x)))
    gy=max(0,min(99,round((max(hi)+min(hi))*.05-100*y)))
    z=grid[gx+101*gy]+heights.get((t,i),h)
    c=skin[8+12*i+8:8+12*i+11]
    if (t,i) in col:c=col[t,i].to_bytes(3,'big')
    f.write(struct.pack('<if',r,z)+c+b'\1'+data[begin:p]);n+=1
   p+=4*m
 f.write(bytes(4))
print('Rasterizing',n,'opaque blocks',flush=True)
subprocess.run([str(work/'transport'),str(work/'basis')],cwd=out,check=True)
from light_join import join
join(out,tiles)
summary=dict(buildings=n,probe_spacing_m=4,range_m=156,azimuths=16,receiver_height_m=1.2,model_sha256=hashlib.sha256((work/'basis').read_bytes()).hexdigest(),tiles={})
for t in tiles:
 payload=(out/(t+'.bin')).read_bytes()
 q=zlib.decompress(payload[4:]);assert len(q)==524288
 sky=q[3:262144:4]
 summary['tiles'][t]=[hashlib.sha256(payload).hexdigest(),min(sky),max(sky),round(sum(sky)/len(sky)/255,5),sum(q[262144:])]
(ref/'Transfer.json').write_text(json.dumps(summary,separators=(',',':')))
