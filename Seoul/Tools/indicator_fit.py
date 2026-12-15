"""Calculate the lamp strips against the existing LED and diode sections in local vehicle space."""
from pathlib import Path
import numpy as np,json
root=Path(__file__).resolve().parents[1]
out=[]
for id,name in enumerate(['CarPaint','FleetCrossover','FleetHatch','FleetDelivery','CarWhite','CarTaxi']):
 src=root/'Reference'/('Fleet' if name.startswith('Fleet') else '')
 groups=json.loads((src/'Engine.json').read_text())['groups'][name]
 strips=[]
 for sign in (-1,1):
  for mat in ['LED','Diode']:
   _,off,n=next(r for r in groups if r[0]==mat)
   q=np.fromfile(src/'Hongdae.bin','<f4',count=n*15,offset=off).reshape(-1,5)[:,:3]
   end=1 if mat=='LED' else -1
   q=q[(q[:,1]*sign>0)&(q[:,0]*end>(1.88 if id==2 else 2))&(q[:,2]<1)]
   y=q[:,1]*sign
   rim=y.max()-(.044 if end==1 and 1<=id<=3 else .012)
   points=[]
   for v in np.linspace(rim-.183,rim,9):
    if id in (0,4,5):
     z=.606+(v-.394)*.025/.269 if end==1 else .757+(v-.361)*.018/.367
     # Pick nearest LED surface vertices on either side of this position.
     low=q[np.argsort((y-v)**2+.45*(q[:,2]-z)**2)[:12]]
     A=np.column_stack([low[:,1]*sign-v,low[:,2]-z,np.ones(len(low))])
     x=np.linalg.lstsq(A,low[:,0],rcond=None)[0][-1]+end*.009
     if abs(x)<1.95:x=low[:,0].mean()+end*.009
     z-=.032
    else:
     x=end*((q[:,0]*end).max()+.005);z=q[:,2].min()-.019 if end<0 else q[:,2].max()-.066
    points.append('{%.5f,%.5f,%.5f}'%(x,v*sign,z))
   strips.append(' {'+','.join(points)+'}')
 out.append(' {\n'+',\n'.join(strips)+'\n }')
(root/'Source/Seoul/Private/MetroBlinkers.inl').write_text(',\n'.join(out)+'\n')
