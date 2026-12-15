"""Validate the metric meshes, display winding and cooked-source asset references."""
from pathlib import Path
import numpy as np,json
root=Path(__file__).resolve().parents[1]
src=root/'Reference/Cockpit'
data=(src/'Hongdae.bin').read_bytes()
groups=json.loads((src/'Engine.json').read_text())['groups']
assert set(groups)=={'Cockpit','CarSteering','CarBonnet','WindscreenArm'}
end=0
for part,sections in groups.items():
 assert (root/f'Content/Seoul/Meshes/SM_{part}.uasset').stat().st_size>500
 for name,offset,n in sections:
  assert offset==end and n>0
  assert (root/f'Content/Seoul/Materials/M_{name}.uasset').stat().st_size>500
  tri=np.frombuffer(data,'<f4',n*15,offset).reshape(-1,3,5)
  assert np.isfinite(tri).all()
  assert abs(tri[:,:,:3]).max()<2.6
  a,b,c=tri[:,:,:3].transpose(1,0,2)
  normal=np.cross(b-a,c-a)
  assert np.min(np.linalg.norm(normal,axis=1))>1e-11
  if name in ('DashMirror','DashWing','DashCluster','DashMap','DashRain'):
   assert n==2 and (normal[:,0]<0).all() and (b[:,2]>=a[:,2]).all()
   assert np.allclose(tri[:,:,-2:],[[[0,1],[0,0],[1,0]],[[0,1],[1,0],[1,1]]])
  end+=n*60
assert len(data)==end
print('Validated',end//60,'triangles and',len(groups),'driver meshes')
