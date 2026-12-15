"""Check controller, wheels, hinge sweeps and the platform movie."""
from pathlib import Path
import json,sys,csv
import numpy as np
root=Path(__file__).resolve().parents[1]
s=json.loads((root/'Reference/scene.json').read_text())
data=root/'Content/StreetData'
cam=np.loadtxt(sys.argv[1])
walk=np.loadtxt(sys.argv[2]).reshape(240,100,7)
rig=np.loadtxt(sys.argv[2]+'.bus').reshape(240,2,2)
assert cam.shape==(144,11)
k=cam[:,7].astype(int)
assert np.array_equal(k,np.r_[0:48,108:204])
assert np.max(abs(walk[k,88,1]-cam[:,8]))<1e-5
assert np.max(abs(rig[k,1,::-1]-cam[:,9:11]))<1e-8
assert (rig[:,0,1]==0.).all()
assert len(s['bus_parts'])==8
assert [[m,*map(float,p)] for m,*p in csv.reader((data/'bus.csv').open())]==s['bus_parts']
buf=np.fromfile(root/'Reference/Hongdae.bin','<f4').reshape(-1,3,5)
def points(key):
 return np.concatenate([buf[o//60:o//60+n,:,:3].reshape(-1,3) for m,o,n in s['groups'][key]])
bus=points('Bus')
assert abs(bus[:,0]).max()<5.38 and abs(bus[:,1]).max()<1.59
for key,x,y,z,side in s['bus_parts']:
 p=points(key)
 if side==0:
  assert abs(np.hypot(p[:,0],p[:,2]).max()-z)<1.e-6
  assert abs(y+p[:,1]).max()<1.31
  continue
 assert side in (-1,1)
 for t in np.radians(np.linspace(0,87,88))*side:
  X=x+p[:,0]*np.cos(t)-p[:,1]*np.sin(t)
  Y=y+p[:,0]*np.sin(t)+p[:,1]*np.cos(t)
  center=4.56 if x>2. else 0.
  assert Y.max()<1.25 and Y.min()>.64
  # Inner grab bars sweep behind the jamb, on the cabin side of the frame.
  assert np.min(side*(X-center))>-.001
  assert (abs(X-center)<.62).all() and ((abs(X-center)<.59)|(Y<1.17)).all()
x,y=cam[:,:2].T
for m,a,b,*_ in s['objects']:
 if m.startswith('Local'):assert np.hypot(x-a,y-b).min()>.5
assert np.min(abs(y+16.08))>1.95
assert np.all((x>170.5)&(x<213.5)&(y>-19.2)&(y<-18.14))
print('Route 271 matched all 144 shots to the replay, with paired doors, wheel radii and platform camera clearances checked')
