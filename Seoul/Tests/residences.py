"""Read the final game streams independently. Check text, footprint registration, roof fit, district and camera tables."""
from collections import Counter,defaultdict
from pathlib import Path
import json,struct,hashlib,zlib,math
from shapely.geometry import Polygon,Point
import shapely as sh
from PIL import Image
import numpy as np
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';ref=root/'Reference/Residences'
census=json.loads((ref/'Census.json').read_bytes());alphabet=census['glyphs']
expected=json.loads((ref/'Blocks.json').read_bytes())
views=json.loads((ref/'Visits.json').read_bytes())
tiles=defaultdict(dict)
for home in expected:
 place=tiles[home['tile']]
 assert home['index'] not in place
 place[home['index']]=home
with Image.open(root/'Content/Seoul/Data/BlockInk.png') as tex:
 assert tex.size==(4096,4096)
 for i,ch in list(enumerate(alphabet))+[(4095,'동')]:
  area=tex.crop(((i%64)*64,(i//64)*64,(i%64+1)*64,(i//64+1)*64))
  assert (area.getbbox() is None)==ch.isspace(),ch
zones=[];f=(db/'districts.bin').read_bytes();p=0
while p<len(f):
 n=struct.unpack_from('<I',f,p)[0];p+=4
 zones.append(Polygon(np.frombuffer(f,'<f4',n*2,p).reshape(n,2)).buffer(0));p+=8*n
assert p==len(f) and len(zones)==25
for z in zones:sh.prepare(z)
stats=Counter();byZone=Counter();digest=hashlib.sha256()
for file in sorted((db/'Residences').glob('*.bin')):
 data=file.read_bytes();digest.update(data)
 prefix,n=struct.unpack_from('<II',data)
 assert prefix==0x484f4d45 and n==len(tiles[file.stem])
 p=8;records={};last=-1
 for j in range(n):
  idx,col,nw,nr,nn,nl=struct.unpack_from('<iIBBBB',data,p);p+=12
  assert idx>last and nw<=2 and nr<=4 and nn<=4 and nl<=14
  last=idx;record=tiles[file.stem][idx]
  walls=struct.unpack_from('<%di'%nw,data,p);p+=nw*4
  shafts=list(struct.iter_unpack('<6f',data[p:p+24*nr]));p+=24*nr
  text=''.join(alphabet[i] for i in struct.unpack_from('<%dH'%(nn+nl),data,p));p+=2*(nn+nl)
  assert text[:nn]==record['number'] and text[nn:]==record['label']
  assert list(walls)==[q[0] for q in record['walls']] and len(shafts)==len(record['roofs'])
  assert not nn or text[:nn] in record['name' if record['source']=='name' else 'register']
  if nw:
   assert nn+nl>0
   stats['labelled']+=1;byZone[record['d']]+=1
   stats['labelled_number']+=int(nn>0);stats['labelled_name']+=int(nl>0)
  stats['faces']+=nw;stats['roof_sites']+=int(nr>0);stats['roof_structures']+=nr
  records[idx]=(record,shafts)
 assert p==len(data)
 raw=zlib.decompress((db/file.name).read_bytes()[4:])
 count=struct.unpack_from('<I',raw,50816)[0];pos=50820
 stats['footprints']+=count;assert last<count
 for j in range(count):
  height,kind,nr,nv,ni=struct.unpack_from('<f4i',raw,pos);pos+=20
  ends=[0,*struct.unpack_from('<%dI'%nr,raw,pos)];pos+=4*nr
  off=pos;pos+=nv*8+ni*4
  stats['apartments']+=int(kind==3)
  if j not in records:continue
  rec,units=records[j]
  assert kind==3 and abs(height-rec['height'])<.001
  v=np.frombuffer(raw,'<f4',nv*2,off).reshape(-1,2).astype(float)
  poly=Polygon(v[:ends[1]],[v[a:b] for a,b in zip(ends[1:],ends[2:])])
  assert poly.is_valid and not poly.is_empty
  for k,x,y,nx,ny,w in rec['walls']:
   assert 0<=k<ends[1]
   a,b=v[(k-1)%ends[1]],v[k]
   assert math.dist((a+b)/2,(x,y))<.003 and abs(math.dist(a,b)-w)<.004
   assert abs(nx*nx+ny*ny-1.)<1e-6
  for x,y,u,t,sx,sy in units:
   # Verify the widest coping, not only the centre. Include a further 20 cm clearance.
   corners=[(x+u*a-t*b,y+t*a+u*b) for a,b in [(i*(sx/2+.38),j*(sy/2+.38)) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]]]
   assert poly.contains(Polygon(corners)),(file,rec['id'])
  if rec['d']>=0:assert zones[rec['d']].intersects(poly)
 stats['tiles']+=1
assert stats.pop('tiles')==762
for k,v in stats.items():assert census['stats'][k]==v,(k,v)
assert len(views)==25
for i,entry in enumerate(views):
 b=entry['sample']
 assert entry['district']==census['districts'][i]['name'] and byZone[i]==census['districts'][i]['count']
 assert b==tiles[b['tile']][b['index']] and len(b['walls'])>entry['wall'] and b['d']==i
 assert entry['gap']<30 and b['roofs'] and b['number'] and b['label']
print('762 tiles, all addresses and roof bounds checked',dict(stats))
print('Labelled buildings within city',sum(byZone[i] for i in range(25)),'surrounding areas',byZone[-1])
print('Tile stream SHA256',digest.hexdigest())
