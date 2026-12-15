"""Test terrain cut, stair cadence, sign orientation and finish composition."""
from pathlib import Path
import numpy as np,json,sys,math,shapely as sh
root=Path(__file__).resolve().parents[1];ref=root/'Reference'
d=json.loads((ref/'scene.json').read_text())
data=np.fromfile(ref/'Hongdae.bin',dtype='<f4').reshape(-1,3,5)
def stream(group,mat):
 o,n=next((o,n) for m,o,n in d['groups'][group] if m==mat)
 return data[o//60:o//60+n].astype(float)
x,y=141.86,3.72
stairs=stream('Exit8','Granite')[:,:,:3]
def roofheight(tri,x,y):
 a,b,c=tri[:,0],tri[:,1],tri[:,2]
 normals=np.cross(b-a,c-a)
 cover=(normals[:,2]>1.e-7)&sh.intersects_xy(sh.polygons(tri[:,:,:2]),x,y)
 return max(a[cover,2]+((a[cover,:2]-[x,y])*normals[cover,:2]).sum(1)/normals[cover,2])
ground=np.concatenate([data[o//60:o//60+n,:,:3] for k,parts in d['groups'].items() if k.startswith('Ground_') for m,o,n in parts])
opening=sh.box(x-11.15,y-1.72,x-.12,y+1.72)
assert not np.any(sh.intersects(sh.polygons(ground[:,:,:2]),opening))
inner=np.array([roofheight(stairs,x-.149-.298*i,y+.312) for i in range(38)])
assert np.max(abs(inner[1:]-inner[:-1]+.152))<1.e-5
outer=[roofheight(stairs,x+1.84-.355*i,y+.312) for i in range(3)]
assert np.max(abs(np.diff(outer)-.154))<.0001 and abs(outer[-1]-inner[0])<.004
assert .125<outer[0]-roofheight(ground,x+2.12,y)<.18
sign=stream('Exit8','Mapo8').reshape(-1,5)
assert len(sign)==6 and np.ptp(sign[:,0])<.0001
assert np.corrcoef(sign[:,1],sign[:,3])[0,1]<-.999
assert np.corrcoef(sign[:,2],sign[:,4])[0,1]<-.999
assert abs(np.mean(sign[:,1])-y)<.01
movie=np.loadtxt(sys.argv[1])
assert movie.shape==(96,13)
assert np.all(np.isfinite(movie)) and (np.diff(movie[:,12])>=-.0001).all()
assert np.max(np.linalg.norm(np.diff(movie[:,7:10],axis=0),axis=1))<.36
assert movie[-1,12]==76 and movie[0,12]==70
def inside(eye,forward,fov):
 forward=forward/np.linalg.norm(forward)
 right=np.cross([0.,0.,1.],forward);right/=np.linalg.norm(right)
 up=np.cross(forward,right)
 rel=sign[:,:3]-eye
 depth=rel@forward
 assert (depth>0).all()
 uv=(rel@np.array([right,up]).T)/depth[:,None]/np.tan(np.deg2rad(fov*.5))*[1.,16/9]
 assert np.max(abs(uv))<.96,uv
for key in ['eight','eightSide']:
 _,eye,target,lens=d['cameras'][key]
 inside(eye,np.subtract(target,eye),math.degrees(2*math.atan(18/lens)))
for row in movie[-18:]:
 yaw,angle=row[10:12]
 inside(row[7:10],np.array([np.cos(yaw)*np.cos(angle),np.sin(yaw)*np.cos(angle),np.sin(angle)]),row[12])
# Conservative near-field test. Every triangle in the shared static scenery
# must be outside the bounding box of each inflated arm segment.
instanced={q[0] for q in d['objects']}
src=np.concatenate([data[o//60:o//60+n,:,:3] for key,parts in d['groups'].items() if key not in instanced for m,o,n in parts])
a=src.min(axis=1);b=src.max(axis=1)
region=(a[:,0]<154)&(b[:,0]>144)&(b[:,1]>1.24)&(a[:,1]<4.)&(b[:,2]>-1.95)&(a[:,2]<0.)
a=a[region];b=b[region]
for row in movie:
 origin=row[:3]+[0.,0.,1.29];eye=row[7:10]
 low=np.minimum(origin,eye)-.17;high=np.maximum(origin,eye)+.17
 assert not np.any(((a<high)&(b>low)).all(axis=1))
print('Exit 8 cutout, 3 approach and 38 descending steps, sign UVs, both station views and 96 camera arm positions passed')
