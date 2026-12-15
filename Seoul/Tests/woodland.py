"""Check authored geometry, the landscape inventory, path references and C++ spawn table."""
from pathlib import Path
import json,struct,math,zlib,sys,re
import numpy as np
from shapely.geometry import LineString,Polygon
root=Path(__file__).resolve().parents[1]
folder=root/'Reference/Metro/Woodland'
paths=json.loads((folder/'Selected.json').read_bytes())
inventory=json.loads((root/'Reference/Metro/Landscape.json').read_bytes())
models=json.loads((folder/'Engine.json').read_bytes())['groups']
raw=(folder/'Hongdae.bin').read_bytes()
for kind in ('Oak','Pine'):
 for variant in ('A','B'):
  name='Wild'+kind+variant
  assert (root/f'Content/Seoul/Meshes/SM_{name}.uasset').stat().st_size>10000
  sizes=[sum(n for _,_,n in models[name+s]) for s in ('','1','2')]
  assert sizes[0]>sizes[1]>sizes[2]==134
for name,sections in models.items():
 for slot,start,n in sections:
  faces=np.frombuffer(raw,offset=start,count=n*15,dtype='<f4').reshape(n,3,5)
  assert np.isfinite(faces).all()
  a,b,c=faces[:,:,:3].transpose(1,0,2)
  assert (np.linalg.norm(np.cross(b-a,c-a),axis=1)>1e-8).all()
  if slot=='Annual':
   assert faces[:,:,3:].min()>0 and faces[:,:,3:].max()<1
   assert np.all(np.ptp(np.floor(faces[:,:,3:]*4),axis=1)==0)
print('Verified triangles and UVs across',len(models),'mesh levels and ground cover')
count=total=pine=0
for f in sorted((root/'Content/Metro/Landscape').glob('*.bin')):
 raw=zlib.decompress(f.read_bytes()[4:])
 tag,x,y,n,blocks,spans=struct.unpack_from('<Iiiiii',raw)
 assert tag==0x53554d31 and f.stem==f'{x}_{y}' and len(raw)==24+256*256*4+n*8+28*(blocks+spans)
 stems=np.frombuffer(raw,dtype='<u2',count=n*4,offset=24+256*256*4).reshape(n,4)
 assert (stems[:,:2]<32000).all()
 assert (stems[:,2]>7000).all()
 count+=1;total+=n;pine+=int(np.sum(stems[:,3]>>15))
assert (count,total,pine)==(inventory['tiles'],inventory['trees'],inventory['pine'])
print(count,'tiles',total,'inferred seeds including',pine,'pine')
assert len(paths)==len({a['district'] for a in paths})==25
table=(root/'Source/Seoul/Private/MetroParkList.inl').read_text().splitlines()
assert len(table)==25
for row,p in zip(table,paths):
 assert list(map(float,re.findall(r'-?\d+\.\d+',row)))==p['origin']+[p['heading']]
 a,b=p['segment'];x,y=p['origin'];r=p['heading']
 trail=LineString([(x,y),(x+15*math.cos(r),y+15*math.sin(r))])
 assert LineString([a,b]).buffer(.0001).covers(trail)
 if len(sys.argv)>1:
  doc=json.loads((Path(sys.argv[1])/('public/data/seoul/'+p['tile']+'.json')).read_bytes())
  assert any(t['id']==p['path'] and t['kind']==p['kind'] and any([a,b] in ([i,j],[j,i]) for i,j in zip(t['points'],t['points'][1:])) for t in doc['roads'])
  assert any(t['id']==p['area'] and t['name']==p['name'] and Polygon(t['ring'],t.get('holes',[])).buffer(0).covers(trail) for t in doc['areas'])
print('Verified all 25 path starts', 'against original tiles' if len(sys.argv)>1 else 'against stored segments')
