"""Prove Unreal mesh boundaries neither lose nor repeat input, including material identity."""
from pathlib import Path
import json,numpy as np,ast
root=Path(__file__).resolve().parents[1]
scene=json.loads((root/'Reference/scene.json').read_text())
engine=json.loads((root/'Reference/Engine.json').read_text())['groups']
split=('Ssaep25','DonggyoStores','CrossStreet','ServicePoles')
batches=scene['groups']
buf=np.memmap(root/'Reference/Hongdae.bin',dtype='<f4',mode='r').reshape(-1,3,5)
parts=[]
for name,entries in engine.items():
 assert len(set(m for m,o,c in entries))==len(entries)
 if not name.startswith('Palace') and not any(name.startswith(g+'_') for g in split):assert entries==batches[name]
 for m,o,c in entries:
  assert o%60==0 and c>0
  parts.append((o,o+c*60,m,name))
cursor=0
ranges=iter(sorted((o,o+c*60,m,g)for g,entries in batches.items() for m,o,c in entries))
lo,hi,key,group=next(ranges)
for start,end,m,name in sorted(parts):
 if start==hi:lo,hi,key,group=next(ranges)
 assert cursor==start and lo<=start<end<=hi and key==m,(start,end,m,name)
 assert name==group or (group in split and name.startswith(group+'_')) or group in ('PalaceShop','PalaceShelves') and name.startswith('Palace')
 cursor=end
for key,count in zip(split,[4,4,4,15]):
 children=[k for k in engine if k.startswith(key+'_')]
 assert len(children)==count and key not in engine
 for child in children:
  if child.startswith(('ServicePoles_Post','DonggyoStores_','Ssaep25_')):
   xyz=np.concatenate([buf[o//60:o//60+n,:,:3] for _,o,n in engine[child]])
   assert np.ptp(xyz,axis=(0,1)).max()<27,child
assert cursor==buf.nbytes and next(ranges,None)==None
assert len([k for k in engine if k.startswith('Palace')])==36
assert all(k in engine for k in ('PalaceFloor','PalaceCeiling','PalaceRear','PalaceEnd_20','PalaceEnd_43','PalaceCheckout'))
assert sum(k.startswith('PalaceIsland_') for k in engine)==6
assert 'ShopGlass' in {m for m,o,n in engine['PalaceShop']}
print(len(engine),'Unreal groups map to',len(buf),'triangles exactly once with matching materials')
tree=ast.parse((root/'Tools/bake.py').read_text())
tree.body=[f for f in tree.body if isinstance(f,ast.FunctionDef) and f.name=='retail_fixture']
args={}
exec(compile(tree,'bake.py','exec'),args)
fixtures=[args['retail_fixture'](x,y,z) for x,y,z,*_ in scene['lights']]
positions=set(filter(None,fixtures))
assert len(positions)==sum(bool(f) for f in fixtures)==10
panels=np.concatenate([buf[o//60:o//60+n,:,:3] for m,o,n in engine['PalaceLighting'] if m=='DisplayStrip'])
for x,y,z in positions:
 ends=[]
 for dx in (-1.435,1.435):
  assert np.any(np.all((panels.min(1)-.0001<=[x+dx,y,z+.041])&(panels.max(1)+.0001>=[x+dx,y,z+.041]),axis=1))
print('Ten downward rectangular lights aligned with ceiling strips')
tree=ast.parse((root/'Tools/bake.py').read_text())
tree.body=[f for f in tree.body if isinstance(f,ast.FunctionDef) and f.name=='flagship_fixtures']
exec(compile(tree,'bake.py','exec'),args)
panels=np.concatenate([buf[o//60:o//60+n,:,:3] for m,o,n in engine['FlagFloor'] if m=='Rim151'])
apertures=panels.reshape(-1,12,3,3).reshape(-1,36,3)
assert apertures.shape[0]==3
used=set()
for label,(x,y,z,w,h),ids,flux in args['flagship_fixtures'](scene['lights']):
 candidates=[p for p in apertures if np.linalg.norm((p.min(0)+p.max(0))[:2]*.5-[x,y])<.0001]
 assert len(candidates)==1
 plate=candidates[0]
 assert abs(plate[:,2].min()-z-.03)<.001 and np.allclose(np.ptp(plate,axis=0)[:2],[w+.08,h+.08],atol=.0001)
 assert not used.intersection(ids)
 used.update(ids)
 assert all(scene['lights'][i][4]=='fff9f3' for i in ids)
 assert abs(flux-{'Table':4290,'Court':3978,'Door':1677}[label])<.05
assert len(used)==15
print('Three 151 area lights sit 3 cm below the ceiling panels. Each replaces the matching set of fills.')
tree=ast.parse((root/'Tools/bake.py').read_text())
tree.body=[f for f in tree.body if isinstance(f,ast.FunctionDef) and f.name=='station_fixture']
exec(compile(tree,'bake.py','exec'),args)
lamps=[args['station_fixture'](*q[:3]) for q in scene['lights']]
emitters=sorted(filter(None,lamps))
strips=np.concatenate([buf[o//60:o//60+n,:,:3] for m,o,n in engine['Exit9_LightStrip'] if m=='LED']).reshape(-1,36,3)
assert len(emitters)==len(strips)==4
for loc,verts in zip(emitters,sorted(strips,key=lambda v:v[:,0].mean())):
 assert np.allclose(np.ptp(verts,axis=0),[3.124,.073,.011],atol=.00001)
 assert np.allclose((verts.max(0)+verts.min(0))[:2]*.5,loc[:2],atol=.00001)
 assert abs(verts[:,2].min()-loc[2]-.024)<.00001
print('All four Exit 9 area lights match their canopy strips and clear the lens covers by 24 mm')
