"""Audit parked vehicle bodies against the original city and the compiled pedestrian network."""
from pathlib import Path
import hashlib,math,json,struct,sys
import numpy as np
import shapely as g
from collections import Counter
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';src=Path(sys.argv[1])/'public/data/seoul'
info=json.loads((root/'Reference/Metro/Kerb.json').read_bytes())
vehicles=[];streets=[];widths=[];by_id={};buildings=[];others=[];walks=[];areas=[]
digest=hashlib.sha256();tiles=hashlib.sha256()
files=sorted((db/'Kerb').glob('*.bin'));assert len(files)==762
for f in files:
 cell=tuple(map(int,f.stem.split('_')))
 data=f.read_bytes();digest.update(data);tag,n=struct.unpack_from('<ii',data)
 assert tag==0x4b524231 and len(data)==8+28*n
 for v in struct.iter_unpack('<4f3i',data[8:]):
  x,y,a,b,c,p,k=v
  assert cell==(math.floor(x/1000),math.floor(y/1000)) and abs(math.hypot(a,b)-1)<1e-5
  assert 0<=c<8 and 0<=p<19 and k in (0,1,2)
  vehicles.append(v)
 raw=(src/(f.stem+'.json')).read_bytes();tiles.update(raw);d=json.loads(raw)
 for r in d['roads']:
  if len(r['points'])<2:continue
  path=g.LineString([q[:2] for q in r['points']]);streets.append(path);widths.append(r['width']/2)
  by_id.setdefault(int(r['id']),[]).append((r.get('name') or '',path))
 for block in d['buildings']:
  if len(block['ring'])>=3:buildings.append(g.Polygon(block['ring']))
 areas.extend(g.Polygon(q['ring']) for q in d['areas'] if len(q['ring'])>=3)
 others.extend(q[:2] for q in d.get('streetTrees',[]))
 walks.extend(np.fromfile(db/'Pavements'/f.name,'<f4',offset=4).reshape(-1,2,2))
 b=(db/'Alleys'/f.name).read_bytes();k=8
 while k<len(b):
  x,y,u,v,_,seed,m,w=struct.unpack_from('<5f3i',b,k);k+=32+20*m+12*w
  others.append((x,y))
  if seed%5<2:others.append((x+.489*u,y+.489*v))
data=(db/'kerb.bin').read_bytes();digest.update(data)
assert tiles.hexdigest()==info['tiles_sha256'] and digest.hexdigest()==info['data_sha256']
assert len(vehicles)==info['cars'] and struct.unpack_from('<ii',data)==(0x504b5231,25)
a=np.array(vehicles);centres=a[:,:2];dir=a[:,2:4]
assert {str(k):v for k,v in Counter(map(int,a[:,4])).items()}==info['colours']
t=g.STRtree(g.points(centres))
districts={d['name']:g.Polygon(d['ring']) for d in json.loads((src/'manifest.json').read_bytes())['districts']}
for i,(x,y,u,v) in enumerate(struct.iter_unpack('<4f',data[8:])):
 r=info['sites'][i];s=np.array([x,y]);axis=np.array([u,v]);q=g.Point(s)
 assert districts[r['district']].covers(q) and math.dist([r['x'],r['y']],s)<.002
 assert any(label==r['road'] and abs(road.distance(q)-r['width']/2-1.59)<.01 for label,road in by_id[r['source_id']])
 for sign in [-1,1]:
  k=t.nearest(g.Point(s+axis*8.65*sign))
  assert a[k,6]==(1 if sign<0 else 2) and math.dist(s+axis*8.65*sign,centres[k])<.003
 assert np.min(np.linalg.norm(centres-s,axis=1))>=8.64
for x,y,a,b,_,depth,left,right,tag in np.fromfile(db/'crossings.bin','<f4',offset=8).reshape(-1,9):
 u=np.array([a,b]);v=np.array([-b,a]);p=np.array([x,y]);l,r=p-v*depth,p+v*depth
 walks.extend([[l+u*min(left,-2),l+u*max(left,2)],[r+u*min(right,-2),r+u*max(right,2)],[l,r]])
# A 4.8 m centre line, grown laterally by the half-width, encloses the full body.
rows=g.linestrings(np.stack((centres-dir*2.4,centres+dir*2.4),1))
for label,objects,d in [('footpaths',g.linestrings(np.array(walks)),1.61),('buildings',buildings,1.49),('tree or pole',g.points(others),2.04),('land cover',areas,1.39)]:
 z=g.STRtree(objects).query(rows,predicate='dwithin',distance=d)
 assert not z.size,(label,len(z[0]))
 print(label,'clear',flush=True)
i,j=g.STRtree(rows).query(rows,predicate='dwithin',distance=2.44)
assert (i==j).all()
rt=g.STRtree(streets);w=np.array(widths)
low=999.
for start in range(0,len(rows),4000):
 p=rows[start:start+4000];i,j=rt.query(p,predicate='dwithin',distance=max(w)+2.)
 low=min(low,min(g.distance(p[i],rt.geometries[j])-w[j]))
assert low>1.39,low
print('Verified',len(rows),'cars, 25 practice spaces and',len(streets),'road lines. Closest road edge to centreline',round(low,3),'m')
