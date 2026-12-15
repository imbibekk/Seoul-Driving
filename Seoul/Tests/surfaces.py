"""Verify material data, channel alignment and wardrobe assignment on disk."""
from pathlib import Path
from PIL import Image
import numpy as np, json
root=Path(__file__).resolve().parents[1]
d=json.loads((root/'Reference/scene.json').read_text())
src=np.fromfile(root/'Reference/Hongdae.bin',dtype='<f4').reshape(-1,3,5)
data=root/'Content/Seoul/Data'
weather={k:o['weather'] for k,o in d['materials'].items() if 'weather' in o}
assert set(weather)=={'Asphalt','Pavers','R2','RedRoad'}
assert {o['tex'] for o in weather.values()}=={'Pavement_Masks.png'}
with Image.open(data/'Pavement_Masks.png') as f:
 assert f.mode=='RGB' and f.size==(1536,1536)
 a=np.array(f,dtype=float)/255.
 r,n,b=a.transpose(2,0,1)
 assert np.mean(n<.12)>.04 and np.mean(n>.94)>.1
 assert r.min()>.12 and b.min()>.59
 assert np.corrcoef(n.ravel(),r.ravel())[0,1]>.95
 for j in [0,1]:
  edge=np.abs(a.take(0,axis=j)-a.take(-1,axis=j)).mean()
  assert edge<np.abs(np.diff(a,axis=j)).mean()*1.25
seen=set()
for group,parts in d['groups'].items():
 if not group.startswith('Ground_'):continue
 for key,offset,count in parts:
  if key not in weather:continue
  tri=src[offset//60:offset//60+count]
  uv=tri[:,:,3:]*weather[key]['scale']
  assert np.max(abs(uv-tri[:,:,:2]/19.2))<.00001
  seen.add(key)
assert seen==set(weather)
print('Seamless 19.2 m shading field aligned across all four ground materials')
outfits=d['outfits'];wardrobe=set();walk=[]
for i,(key,*_) in enumerate(d['objects']):
 if not key.startswith(('Stroll','Local')):
  assert str(i) not in outfits
  continue
 style=outfits[str(i)]
 model='Local'+(key[6] if key.startswith('Stroll') else key[5])
 assert style.split('_')[0]==model and d['materials'][style]['tex']==model+'.jpg'
 variant=int(style.split('_')[1]) if '_' in style else 0
 if key.startswith('Stroll'):walk.append(variant)
 if not variant:continue
 cloth=d['materials'][style]['cloth']
 assert cloth['mask']==model+'_Fabric_Masks.png'
 if model in wardrobe:continue
 with Image.open(data/cloth['mask']) as image:
  mask=np.array(image)[:,:,0]
 assert mask.max()==255 and mask.min()==0
 _,off,n=d['groups'][model][0]
 prims=src[off//60:off//60+n]
 center=prims.mean(1)
 uv=np.clip((center[:,3:]*1024).astype(int),0,1023)
 weight=mask[uv[:,1],uv[:,0]]
 height=center[:,2]/prims[:,:,2].max()
 assert (weight>127).mean()>.025,model
 assert np.mean(weight[height>.91]>127)<.01,model
 assert np.mean(weight[height<.23]>127)<.01,model
 wardrobe.add(model)
assert len(wardrobe)==8 and len(walk)==80 and set(walk)==set(range(5))
assert walk==list(map(int,(root/'Content/StreetData/outfits.csv').read_text().splitlines()))
print(len(outfits),'character assignments including 80 matching runtime, editor and preview outfits')
# Normal maps are stored in the glTF convention, with one green-channel
# inversion applied by Unreal. The packed masks are read as linear values.
for name in ['Local'+str(i) for i in range(8)]+['CarPaint','CarWhite','CarTaxi']:
 surface=d['materials'][name]['surface']
 assert surface==dict(normal=name+'_nor_gl.jpg',packed=name+'_Surface_Masks.jpg')
 if name.startswith('Local'):
  assert all(d['materials'][name+'_'+str(i)]['surface']==surface for i in range(1,5))
 def samples(tag):
  with Image.open(data/surface[tag]) as img:
   assert img.size==(2048,2048) and img.mode=='RGB'
   return np.asarray(img)[::5,::5].astype('f')/255.
 xyz=samples('normal')*2-1
 assert np.mean(abs(np.linalg.norm(xyz,axis=2)-1))<.03
 assert np.std(xyz[:,:,:2])>.01 and xyz[:,:,2].mean()>.8
 packed=samples('packed')
 assert packed[:,:,0].mean()>.93 and packed[:,:,1].std()>.028
 assert (packed[:,:,1].mean()>.54)==name.startswith('Local')
 assert (packed[:,:,2].mean()<.024)==name.startswith('Local')
print('22 linear maps cover 43 car and pedestrian materials. Normal lengths and channel ranges checked.')
