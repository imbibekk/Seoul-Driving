"""Check the storefront, landing, stop framing and clear pedestrian route."""
import json, math, sys
import numpy as np
from pathlib import Path
import shapely as sh
from PIL import Image
root=Path(__file__).resolve().parents[1]
d=json.loads((root/'Reference/scene.json').read_text())
buf=np.memmap(root/'Reference/Hongdae.bin',dtype='<f4',mode='r').reshape(-1,3,5)
def mesh(group,material=None):
 return np.concatenate([buf[start//60:start//60+n] for m,start,n in d['groups'][group] if material is None or m==material])
base,height=d['tower_heights']['691166536']
assert height==57
tower=mesh('Eland153','Fins')
assert abs(tower[:,:,2].max()-base-height)<.12
assert np.ptp(tower[:,:,0])>12
assert np.ptp(mesh('ElandPodium','Glaze153')[:,:,0])>23
with Image.open(root/'Content/Seoul/Data/ElandStreet.png') as im:
 assert im.mode=='RGB' and im.size==(2048,2048)
for g in ['ElandPodium','Shoopen','ShoeDisplays','MallLink']:
 for m,start,n in d['groups'][g]:
  if m in ('Street153','Entrance153','Print153'):
   uv=buf[start//60:start//60+n,:,3:]
   assert uv.min()>0 and uv.max()<1
display=mesh('ShoeDisplays')
assert display[:,:,0].min()>1.33 and display[:,:,0].max()<19.38
assert display[:,:,1].max()< -40.06
shoes=mesh("ShoeDisplays","Sole")
assert shoes[:,:,0].min()>1.66 and shoes[:,:,1].max()< -40.4
assert mesh('MallLink')[:,:,2].min()<base-2.56
assert np.ptp(mesh('MallLink','Yellow')[:,:,0])>4
floor=np.concatenate([buf[start//60:start//60+n,:,:2] for g,items in d['groups'].items() if g.startswith('Ground_') for m,start,n in items if m=='Pavers'])
tile=sh.polygons(floor)
well=sh.box(20.006,-47.99,24.99,-40.66)
assert not np.any(sh.intersects(tile,well))
poses=np.loadtxt(sys.argv[1])
assert poses.shape==(2,4)
for key,(x,y,heading,pitch) in zip(['sneakers','escalator'],poses):
 name,(u,v,z),(a,b,c),mm=d['cameras'][key]
 assert math.hypot(x-u,y-v)<1e-5
 assert abs(math.atan2(b-v,a-u)-heading)<1e-6
 assert abs(math.degrees(math.atan2(c-z,math.hypot(a-u,b-v)))-pitch)<1e-5
 assert min(math.hypot(x-r,y-s) for _,r,s,*_ in d['objects'])>1.05
# A clear run along the sidewalk links the two starting points.
strip=sh.LineString(poses[:,:2]).buffer(.51)
assert sh.union_all(tile[sh.intersects(tile,strip)]).covers(strip)
for key in ['MallLink','Shoopen','ShoeDisplays','ElandPodium','Eland153','Street']:
 p=mesh(key)[:,:,:3]
 assert not np.any(sh.intersects(sh.polygons(p[:,:,:2]),strip)),key
print('153 Yanghwa-ro checked tower height, fascia, merchandise, well and both walking starts')
# The wider gameplay lens should still contain the public-facing signs.
for (x,y,yaw,pitch),key,group in zip(poses,['sneakers','escalator'],['Shoopen','MallLink']):
 _,eye,*_=d['cameras'][key]
 origin=np.array([x,y,eye[2]+(1.802-(1.73 if key=='sneakers' else 1.86))])
 theta=math.radians(pitch)
 direction=np.array([math.cos(yaw)*math.cos(theta),math.sin(yaw)*math.cos(theta),math.sin(theta)])
 right=np.array([-math.sin(yaw),math.cos(yaw),0])
 up=np.cross(direction,right)
 faces=mesh(group,'Entrance153')[:,:,:3].reshape(-1,3)
 delta=faces-origin
 width=delta@direction*math.tan(math.radians(39))
 assert width.min()>0 and (abs(delta@right)<width).all() and (abs(delta@up)<.5625*width).all()
