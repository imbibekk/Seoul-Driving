"""Match each compiled building to the supplied facade profiles. Run with the trusted seoul-drive source."""
from pathlib import Path
from collections import Counter,defaultdict
from shapely.geometry import Polygon
from PIL import Image,ImageDraw
import json,zlib,hashlib,tempfile,subprocess,sys,math,struct
import numpy as np
root=Path(__file__).resolve().parents[1];ref=Path(sys.argv[1]).resolve()
city=ref/'public/data/seoul';db=root/'Content/Metro';out=db/'Facades';out.mkdir(exist_ok=True)
source=ref/'src/facade-profile.ts'
dem=json.loads((city/'terrain.json').read_text())
grid=np.array(dem['values'],float).reshape(dem['rows'],dem['cols'])-dem['baseline']
y,x=np.indices(grid.shape);x=x*50+dem['x0'];y=y*50+dem['z0']
q=np.clip(np.maximum(abs(x)-700,abs(y)-900)/300,0,1)
grid*=q*q*(3-2*q)
for _ in range(2):grid=(grid*4+sum(np.roll(grid,d,axis=a) for d in [1,-1] for a in [0,1]))/8
def ground(x,y):
 u=(x-dem['x0'])/50;v=(y-dem['z0'])/50;i=int(u);j=int(v);u-=i;v-=j
 return (grid[j,i]*(1-u)+grid[j,i+1]*u)*(1-v)+(grid[j+1,i]*(1-u)+grid[j+1,i+1]*u)*v
extra=defaultdict(list)
for b in json.loads((city.parent/'gwanghwamun.json').read_bytes())['buildings']:
 if b['id']==170199440 or len(b['ring'])<3:continue
 p=Polygon(b['ring']).representative_point()
 if abs(p.x)<650 and abs(p.y)<850:extra[f'{math.floor(p.x/1000)}_{math.floor(p.y/1000)}'].append(b)
kinds=['curtain','stone-office','civic','retail','brick','residential']
coverage=Counter();families=Counter();anchors={};keyhash=hashlib.sha256();sha=hashlib.sha256()
sz=8192
rows=[[] for _ in range(256)]
with tempfile.TemporaryDirectory() as temp:
 ts=Path(temp)/'source.mts';ts.write_bytes(source.read_bytes())
 worker=subprocess.Popen(['node','--experimental-strip-types',str(root/'Tools/facade.mjs'),str(ts)],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
 for i,tile in enumerate(sorted(db.glob('*[0-9]_*[0-9].bin'))):
  original=(city/(tile.stem+'.json')).read_bytes()
  sha.update(original);blds=json.loads(original)['buildings']+extra[tile.stem]
  raw=zlib.decompress(tile.read_bytes()[4:]);nb=struct.unpack_from('<i',raw,50816)[0];o=50820
  records=[]
  for b in blds:
   if len(b['ring'])<3:continue
   pts=b['ring'];a=min(v[0] for v in pts);c=max(v[0] for v in pts);d=min(v[1] for v in pts);e=max(v[1] for v in pts)
   x=(a+c)/2;y=(d+e)/2
   if b['id'] in ('w914963586-0','w64989671-0') or math.hypot(x-11086.77,y-6841.65)<34 or math.hypot(x-992.27,y-2525.45)<13:continue
   height,usage,r,n,m=struct.unpack_from('<fiiii',raw,o);o+=20
   first=struct.unpack_from('<i',raw,o)[0];o+=r*4
   assert first==len(pts) and raw[o:o+first*8]==np.asarray(pts,'<f4').tobytes(),(tile,b['id'])
   o+=n*8+m*4
   records.append(b)
   if usage!=5:
    # Nonlinear single-channel heights, reserving zero for open sky.
    enc=min(255,max(1,round(255*math.sqrt(max(.05,height+ground(x,y)+40)/720))))
    rows[enc].append([round((p[0]+20000)*sz/40000-.5) if j==0 else round((p[1]+19000)*sz/40000-.5) for p in pts for j in (0,1)])
   coverage['special_uses']+=usage in (4,5)
  assert len(records)==nb,(tile,nb,len(records))
  worker.stdin.write(json.dumps(records,separators=(',',':'),ensure_ascii=False).encode()+b'\n');worker.stdin.flush()
  codes=json.loads(worker.stdout.readline());assert len(codes)==nb
  buf=bytearray(struct.pack('<ii',0x46524e54,nb))
  for b,(kind,col,bay,win,floor,brick,label,local,fallback) in zip(records,codes):
   key=str(b['id']);seed=zlib.crc32(key.encode())&65535
   if label:anchors[key]=[label,kinds[kind]]
   families[kinds[kind]]+=1
   coverage['repaired_color']+=fallback;coverage['profiles']+=1;coverage['brick_face']+=brick;coverage['seongsu_brick']+=brick*local
   coverage['storeys_recorded']+=bool(b.get('floors'))
   buf+=struct.pack('<BBBBHBB',kind,bay,win,floor,seed,brick,bool(label))+bytes.fromhex(col)+bytes([int(b.get('type')=='apartments')])
  assert len(buf)==8+12*nb
  (out/tile.name).write_bytes(buf);keyhash.update(buf);coverage['tiles']+=1
  if i%130==0:print(i,coverage,flush=True)
 worker.stdin.close();assert worker.wait()==0
assert coverage['tiles']==762 and coverage['profiles']==708822
raster=Image.new('L',(sz,sz));draw=ImageDraw.Draw(raster)
for enc,rings in enumerate(rows):
 for pts in rings:draw.polygon(pts,fill=enc)
field=root/'Content/Seoul/Data/CitySilhouette.png'
raster.save(field)
report=dict(source='seoul-drive/src/facade-profile.ts',source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),tiles_sha256=sha.hexdigest(),profiles_sha256=keyhash.hexdigest(),roof_field_sha256=hashlib.sha256(field.read_bytes()).hexdigest(),coverage=coverage,families=families,anchors=anchors,limits='Profiles are architectural interpretations. Special landmarks, shelters, palace roofs and short walls retain dedicated meshes or treatments. Height field is for distant reflections only, sampling exterior footprints about every 4.88 metres.')
(root/'Reference/Metro/Facades.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
print(coverage,families,anchors)
