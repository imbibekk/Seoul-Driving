from pathlib import Path
import sys,json,hashlib,numpy as np
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
import motors
dst=root/'Reference/Motors'
meta=json.loads((dst/'Engine.json').read_text())
raw=(dst/'Hongdae.bin').read_bytes()
assert hashlib.sha256(raw).hexdigest()==meta['sha256']
groups=meta['groups']
assert len(groups)==10
for name,slices in groups.items():
 assert (root/'Content/Seoul/Meshes'/('SM_'+name+'.uasset')).stat().st_size>1024
 parts={label:np.frombuffer(raw,'<f4',n*15,off).reshape(-1,3,5) for label,off,n in slices}
 points=np.concatenate(list(parts.values()))
 assert np.isfinite(points).all()
 if name=='DeliveryDrive':
  assert {'LED','Diode','FleetTyre','FleetCoat'}<=set(parts)
 elif name.endswith('Drive'):
  model=name[:-5]
  _,front,rear,track,radius,w=next(row for row in motors.cars if row[0]==model)
  centres=parts[model][:,:,:3].mean(1)
  for x in (front,rear):
   for s in (-1,1):
    p=motors.arch(x,s,radius)
    assert ((centres@p[:,:3].T+p[:,3]).max(axis=1)>-1e-5).all()
  assert {'LED','Diode'}<=set(parts)
 else:
  radius=dict(CarPaint=.344,CarWhite=.354,CarTaxi=.339,Crossover=.355,Hatch=.303,Delivery=.304)[name[7:]]
  assert abs(np.hypot(points[:,:,0],points[:,:,2]).max()-radius)<1e-6
  assert len(parts)>=3
 print(name,len(points))
# Regression check for the two Shift shortcuts on the free-drive input path.
tick=(root/'Source/Seoul/Private/MetroDriver.cpp').read_text().split('void AMetroDriver::Tick(')[1]
roof=tick.split('press(EKeys::F)')[1].split('press(EKeys::T)')[0]
photo=tick.split('press(EKeys::C)')[1].split('if(s.dispatch)')[0]
assert 's.goHeight(' in roof and 'changeLens' not in roof
assert 's.changeLens()' in photo and 's.enterLens()' in photo and 'LeftShift' in photo and 'RightShift' in photo
