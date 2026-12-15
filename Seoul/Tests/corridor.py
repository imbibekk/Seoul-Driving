"""Check the scripted player's Red Road route against the imported scenery."""
from pathlib import Path
import numpy as np, shapely as sh,json,sys
root=Path(__file__).resolve().parents[1]
d=json.loads((root/'Reference/scene.json').read_text())
mesh=np.fromfile(root/'Reference/Hongdae.bin','<f4').reshape(-1,3,5)
grade=np.fromfile(root/'Content/StreetData/grade.bin','<f4').reshape(501,601)
replay=np.loadtxt(sys.argv[1])
rates=np.unique(replay[:,0])
assert set(rates)=={10,15,30,60,144}
samples=[]
arrival="entrance" in sys.argv
for rate in rates:
 coords=replay[replay[:,0]==rate,1:]
 line=sh.LineString(coords)
 if arrival:
  assert 21<line.length<26 and np.linalg.norm(coords[-1]-[144.83,3.72])<.15
 else:assert 93<line.length<100 and np.linalg.norm(coords[-1]-[-5.28,99.44])<.225
 for name,x,y,*_ in d['objects']:
  if name.startswith(('Tree','Local')):assert line.distance(sh.Point(x,y))>.75,(name,x,y)
 samples.append(sh.get_coordinates(sh.line_interpolate_point(line,np.arange(0,line.length,.06))))
xy=np.concatenate(samples)
pts=sh.points(xy)
ground=grade[250+np.rint(xy[:,1]*.5).astype(int),300+np.rint(xy[:,0]*.5).astype(int)]
instanced={obj[0] for obj in d['objects']+[d['reviewPlayer']]}
for group,parts in d['groups'].items():
 if group in instanced:continue
 src=np.concatenate([mesh[o//60:o//60+n,:,:3] for m,o,n in parts])
 keep=(src[:,:,0].min(1)<1)&(src[:,:,0].max(1)>-14)&(src[:,:,1].max(1)>3)&(src[:,:,1].min(1)<102)
 if arrival:
  keep=(src[:,:,0].min(1)<148)&(src[:,:,0].max(1)>134)&(src[:,:,1].min(1)<5)&(src[:,:,1].max(1)>-5)
 if not any(keep):continue
 src=src[keep]
 tree=sh.STRtree(sh.polygons(src[:,:,:2]))
 p,t=tree.query(pts,predicate='dwithin',distance=.44)
 if not len(p):continue
 if group.startswith('Ground_'):
  # The triangles may extend several metres up a hill. Evaluate the highest
  # point on their plane within the swept box instead of using remote vertices.
  a,b,c=src[t,0],src[t,1],src[t,2]
  normal=np.cross(b-a,c-a)
  slope=-normal[:,:2]/normal[:,2,None]
  height=a[:,2]+np.sum(slope*(xy[p]-a[:,:2]),axis=1)-ground[p]
  assert np.max(height+.44*np.linalg.norm(slope,axis=1))<.39,(group,height.max())
  continue
 heights=src[t,:,2]-ground[p,None]
 overlaps=(heights.max(1)>.38)&(heights.min(1)<1.42)
 assert not any(overlaps),(group,xy[p[overlaps][0]],src[t[overlaps][0]])
print(len(xy),'Exit 8' if arrival else 'Red Road','scripted approach samples clear of scenery at five frame rates')
