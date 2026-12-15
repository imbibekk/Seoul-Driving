"""Check metric dimensions, UV crops and projection of the station sightline."""
from pathlib import Path
import numpy as np, json, math
from PIL import Image
root=Path(__file__).resolve().parents[1]
d=json.loads((root/'Reference/scene.json').read_text())
raw=np.memmap(root/'Reference/Hongdae.bin',dtype='<f4',mode='r').reshape(-1,3,5)
def vertices(group,mat):
 start,n=next((o,c) for m,o,c in d['groups'][group] if m==mat)
 return raw[start//60:start//60+n].reshape(-1,5).astype(float)
def project(camera,points):
 _,eye,look,mm=d['cameras'][camera]
 f=np.subtract(look,eye)
 f=f/np.linalg.norm(f)
 r=np.cross([0,0,1],f)
 r=r/np.linalg.norm(r)
 u=np.cross(f,r)
 relative=points-np.array(eye)
 depth=relative@f
 assert depth.min()>0
 return np.stack([.5+mm*(relative@r)/depth/36,.5-mm*(relative@u)/depth/20.25],axis=-1)
def rect(points):
 return np.array([*points.min(0),*points.max(0)])
def covers(p):
 x,y,X,Y=p
 return x>.006 and y>.006 and X<.994 and Y<.994
atlases=[]
for i in range(3):
 desc=d['materials']['Media'+str(i)]
 assert desc['glow']>0
 with Image.open(root/'Content/Seoul/Data'/desc['tex']) as im:
  assert im.size==(2048,2048)
  atlases.append(np.asarray(im.convert('RGB')).astype(np.int16))
facing=vertices('Exit9','Metro')
front=facing[facing[:,1]>4.95,:3]
assert len(front)==6
station=rect(project('side',front))
assert covers(station)
boxes=[]
for key,w,h in [('Vega151',13.1,14.9),('H1Screen',11.8,19.)]:
 a=vertices(key,'Media0')
 assert len(a)==6
 assert np.allclose(np.ptp(a[:,:3],axis=0),[w,0,h],atol=.0001)
 assert np.corrcoef(a[:,0],a[:,3])[0,1]>.999 and np.corrcoef(a[:,2],a[:,4])[0,1]<-.999
 u,v,U,V=(rect(a[:,3:])*2048).astype(int)
 for i,im in enumerate(atlases):
  assert np.abs((im-atlases[i-1])[v:V,u:U]).mean()>24
 box=rect(project('duo',a[:,:3]))
 assert covers(box)
 boxes.append(box)
 side=rect(project('side',a[:,:3]))
 assert side[1]<station[1]-.06
 print(key,'metres',w,h,'duo image bounds',box.round(3),'canopy image bounds',side.round(3))
assert boxes[1][0]-boxes[0][2]>.1
assert 'ShopGlass' in {m for m,o,n in d['groups']['Exit9']}
# Check complete triangles, separating by lateral distance or vertical
# clearance. A high mirror can project over a low post on the median.
bus=np.concatenate([vertices('Bus',m) for m,o,n in d['groups']['Bus']]).reshape(-1,3,5)
posts=np.concatenate([vertices('CentrePosts',m) for m,o,n in d['groups']['CentrePosts']])
grade=np.fromfile(root/'Content/StreetData/grade.bin',dtype='<f4').reshape(501,601)
ybus=sorted({y for name,x,y,*_ in d['objects'] if name=='Bus'})
assert len(ybus)==2
for y in ybus:
 xs=np.arange(math.floor(posts[:,0].min()/2)-4,math.ceil(posts[:,0].max()/2)+5)
 elevations=grade[250+round(y/2),300+xs]
 # Allow extra room for the road slope on the 11 m bus body.
 slope=abs(np.diff(elevations)).max()/2
 clearance=np.full(len(bus),np.inf)
 for x in np.unique(np.round((posts[:,0]+38.25)/2.5)*2.5-38.25):
  top=posts[abs(posts[:,0]-x)<.2,2].max()
  floor=elevations[abs(xs*2-x)<7.5].min()
  clearance=np.minimum(clearance,bus[:,:,2].min(axis=1)+floor-6*slope-top)
 lateral=abs(posts[:,1]-y).min()-abs(bus[:,:,1]).max(axis=1)
 assert (np.maximum(clearance,lateral)>.1).all()
 print('Median clearance, body and overhead mirrors in metres',round(lateral[clearance<=0].min(),3),round(clearance[lateral<=.1].min(),3))
print('Exit 9 sign and both full panels in framing, all six posters distinct')
# At 153 verify the faces in the shared review lenses. Tests/mall.py checks the two
# wider K walking views. Test opaque fixed architecture independently of
# passing vehicles, plants, people and glass transparency.
instances={row[0] for row in d['objects']} | set(d['wear'].values())
solid=np.concatenate([raw[o//60:o//60+n,:,:3] for group,parts in d['groups'].items()
 if group not in instances and not group.startswith(('Stroll','Wear','Car','Local','Tree','Bus'))
 for m,o,n in parts if 'opacity' not in d['materials'][m] and 'cutout' not in d['materials'][m]])
lo,hi=solid.min(1),solid.max(1)
def readable(camera,patch,east=False,north=False):
 _,eye,_,_=d['cameras'][camera]
 eye=np.array(eye,dtype=float)
 p=patch[:,:3]
 assert covers(rect(project(camera,p)))
 assert np.corrcoef(-p[:,1] if east else -p[:,0] if north else p[:,0],patch[:,3])[0,1]>.999 and np.corrcoef(p[:,2],patch[:,4])[0,1]<-.999
 limit=np.minimum(eye,p.min(0));cap=np.maximum(eye,p.max(0))
 a,b,c=solid[((hi>=limit)&(lo<=cap)).all(1)].astype(float).transpose(1,0,2)
 e,f=b-a,c-a
 t=eye-a;q=np.cross(t,e)
 def dot(x,y):return np.sum(x*y,axis=1)
 clear=0
 for i in range(5):
  for j in range(3):
   dest=p.min(0)+(p.max(0)-p.min(0))*[.5 if east else (i+.5)/5,(i+.5)/5 if east else .5,(j+.5)/3]
   segment=dest-eye
   h=np.cross(segment,f)
   det=dot(e,h)
   inv=np.divide(1.,det,out=np.zeros(len(det)),where=abs(det)>1e-10)
   u=dot(t,h)*inv;v=dot(segment,q)*inv
   distance=dot(f,q)*inv
   clear+=int(not np.any((u>=0)&(v>=0)&(u+v<=1)&(distance>.0001)&(distance<.999986)))
 return clear
for camera,g,m in [('stripe','H1Screen','Media0'),('stripe','ElandPodium','Street153'),('duo','ElandPodium','Street153'),('sneakers','Shoopen','Entrance153'),('escalator','MallLink','Entrance153')]:
 for patch in vertices(g,m).reshape(-1,6,5):
  n=readable(camera,patch)
  print(camera,g,'clear samples',n,'/ 15')
  # The rear line guide descends behind the near right pillar. The
  # hanging exit number and outer subway sign must remain wholly visible.
  rear=(g=='MallLink' and patch[:,1].mean()<-44.)
  if rear:assert n>=9,(camera,g,n)
  elif camera=='duo':assert n>=13,(camera,g,n)
  else:assert n==15,(camera,g,n)
# NINE faces the walking street (+X) and its two companion stores share
# that direction. Test game cameras as well as the editorial lenses.
import sys
from shapely import Polygon,Point
osm=json.loads((root/'Reference/hongdae.json').read_text())
def local(q):
 x=q[0]+51.09;y=q[1]+59.9
 return (.73*x-.683*y,.683*x+.73*y)
shapes={i:Polygon(list(map(local,pts))) for pts,n,i,k in osm['buildings'] if i in (299767126,299767125)}
assert len(shapes)==2 and d['tower_heights']['299767126'][1]==30
assert shapes[299767126].contains(Point(*json.loads((root/'Reference/frontage.json').read_text())['10172773817']['local']))
panel=vertices('Nine152','NineAd0')
assert panel.shape==(6,5)
assert np.allclose(np.ptp(panel[:,:3],axis=0),[0,10.97,14.8],atol=.0001)
assert 1.05<panel[0,0]-shapes[299767126].bounds[2]<1.2
assert np.all(np.cross(panel[1::3,:3]-panel[::3,:3],panel[2::3,:3]-panel[::3,:3])[:,0]>0)
ads=[]
for j in range(3):
 desc=d['materials']['NineAd%d'%j]
 assert desc['glow']>1.
 with Image.open(root/'Content/Seoul/Data'/desc['tex']) as im:
  assert im.size==(1056,1440)
  ads.append(np.array(im,dtype=np.int16))
for j in range(3):assert abs(ads[j]-ads[j-1]).mean()>23
eyes=[]
if len(sys.argv)>1:
 stops=np.loadtxt(sys.argv[1])
 assert stops.shape==(7,5)
 for i,(x,y,u,v,pitch) in enumerate(stops):
  ref=['duo','nineled','row152','shoedoor','scarlet','tracks','bend'][i]
  assert np.allclose([x,y],d['cameras'][ref][1][:2])
  # First person is a 78 degree lens, so re-aim the two store views.
  if i<2:assert np.allclose([u,v],d['cameras'][ref][2][:2])
  z=grade[250+round(.5*y),300+round(.5*x)]+1.802
  label='walk'+str(i)
  d['cameras'][label]=[label,[x,y,z],[u,v,z+math.hypot(u-x,v-y)*math.tan(math.radians(pitch))],18/math.tan(math.radians(39))]
  # Test pavement at each stop and fixed geometry within the player's radius.
  if not i:continue
  near=(hi[:,0]>x-.27)&(lo[:,0]<x+.27)&(hi[:,1]>y-.27)&(lo[:,1]<y+.27)&(hi[:,2]>z-1.44)&(lo[:,2]<z+.24)
  obstacles=solid[near]
  # Clip against the player's vertical interval before testing distance.
  # A sloping pavement triangle can rise above the feet several metres away.
  for tri in obstacles:
   points=list(tri.astype(float))
   for level,direction in [(z-1.44,1),(z+.24,-1)]:
    clipped=[]
    for a,b in zip(points,points[1:]+points[:1]):
     if (a[2]-level)*direction>=0:clipped.append(a)
     if (a[2]-level)*(b[2]-level)<0:clipped.append(a+(b-a)*(level-a[2])/(b[2]-a[2]))
    points=clipped
   if points:
    from shapely import MultiPoint
    assert MultiPoint([p[:2] for p in points]).convex_hull.distance(Point(x,y))>=.26,(ref,tri)
  assert min(math.hypot(x-a,y-b) for name,a,b,*_ in d['objects'] if name.startswith(('Tree','Local')))>.69
  eyes.append(label)
 states=np.loadtxt(sys.argv[2],dtype=int)
 assert states.shape==(240,4)
 assert np.array_equal(states[:,2],states[:,3])
 assert np.array_equal(np.flatnonzero(np.diff(states[:,2]))+1,[54,126,198])
 assert list(states[[24,87,159],2])==[0,1,2]
for view in ['nineled','avenue']+eyes[:1]:
 bounds=rect(project(view,panel[:,:3]))
 print(view,'NINE',bounds.round(3))
 assert readable(view,panel,True)==15
for way in [299767126,299767125]:
 sign=vertices('Frontage_'+str(way),'Letter152')[:6]
 assert abs(sign[0,0]-shapes[way].bounds[2])<.56
 for view in ['row152']+eyes[1:(3 if way==299767126 else 2)]:
  print(view,way,rect(project(view,sign[:,:3])).round(3))
  assert readable(view,sign,True)>=13
print('NINE and both shop signs face the square. Three original posters, display schedule, sightlines and J camera clearances passed.')
# Relative to 152, the display at 148 faces the boulevard, towards -Y.
model=d['topline']
assert model['way']==842095634 and model['floors']==7
outline=next(Polygon([local(p) for p in pts]) for pts,n,i,k in osm['buildings'] if i==842095634)
assert Polygon(model['outline']).symmetric_difference(outline).area<.001
assert abs(vertices('Topline148','Stone')[:,2].max()-model['base']-32.45)<.0001
board=vertices('Scarlet148','TrackAd0')
assert board.shape==(6,5)
assert np.allclose(np.ptp(board[:,:3],axis=0),[12.8,0,16.6],atol=.0001)
assert np.all(np.cross(board[1::3,:3]-board[::3,:3],board[2::3,:3]-board[::3,:3])[:,1]<0)
assert abs(board[:,1].mean()-outline.bounds[1])<1.15
assert abs(board[:,2].max()-model['base']-32.45)<4.15
for name in ['SportSign','ScarletScreen']:
 m=d['materials'][name]
 assert 'breeze' not in m
 with Image.open(root/'Content/Seoul/Data'/m['cutout']) as im:
  f=(np.array(im)[:,:,0]>.36*255).mean()
  assert .14<f<.87,(name,f)
  print(name,'mask coverage',round(f,3))
skin=vertices('Topline148','ScarletScreen')
assert len(skin)==34*8*6
p=skin.reshape((34,8,6,5))[:,0,0,:2]
assert abs(np.linalg.norm(p[20:33]-[-42.04,14.325],axis=1)-3.588).max()<.0001
masks=[]
for i in range(3):
 name='TrackAd%d'%i
 desc=d['materials'][name]
 assert desc['glow']>1 and desc['tex']==d['materials']['TrackPrint%d'%i]['tex']
 with Image.open(root/'Content/Seoul/Data'/desc['tex']) as im:
  assert im.size==(1560,2040)
  masks.append(np.array(im.resize((156,204)),dtype=np.int16))
assert min(abs(m-masks[i-1]).mean() for i,m in enumerate(masks))>23
for patch,cams in ((board,['scarlet','mirror']+eyes[3:4]),(vertices('Sport148','SportSign'),['tracks','bend']+eyes[4:])):
 for view in cams:
  loc=rect(project(view,patch[:,:3]))
  print(view,'148',loc.round(3))
  good=readable(view,patch,north=True)
  assert good==15,(view,good)
print('Topline curved screen, three ads, full lettering, 148 signage sightlines and J stops verified')
if len(sys.argv)>3:
 cues=np.loadtxt(sys.argv[3],dtype=int).reshape(2,3,3)
 for k,xy in enumerate([[-13.147,13.19],[-59,8.28]]):
  lights=[entry for entry in d['lights'] if entry[:2]==xy]
  assert len(lights)==1
  assert bytes.fromhex(lights[0][4])==bytes(cues[k,0].astype('uint8'))
  assert min(np.linalg.norm(cues[k,i]-cues[k,i-1]) for i in range(3))>62
 print('Both billboard fills start on the baked colour and follow three distinct cues')
