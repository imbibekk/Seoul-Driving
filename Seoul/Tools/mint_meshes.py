"""Convert the CC0 glTF primitives into the same metric stream as the road.
No remeshing or external textures are needed by the engine importer."""
from detail import surfaces
source=root/'Reference/Models'
people=['korean-man-in-casual-clothes','korean-woman-in-casual-clothes','woman-with-shopping-bags','tourist-with-camera','realistic-young-man-in-hoodie','woman-in-winter-coat','walking-pedestrian-man','walking-pedestrian-woman']
cars=['four-door-fastback-sedan','silver-sedan-car','orange-sedan-car']
def addmodel(name,slug,size,auto):
 b=(source/(slug+'.glb')).read_bytes()
 k=struct.unpack_from('<I',b,12)[0];doc=json.loads(b[20:20+k]);raw=memoryview(b)[28+k:]
 assert len(doc['nodes'])==1 and doc['nodes'][0].keys()<=set(['mesh','name'])
 def view(i):
  v=doc['bufferViews'][i];a=v.get('byteOffset',0);return raw[a:a+v['byteLength']]
 def attr(j,n):
  v=doc['accessors'][j];return np.frombuffer(view(v['bufferView']),{5126:'<f4',5123:'<u2',5125:'<u4'}[v['componentType']],v['count']*n,offset=v.get('byteOffset',0)).reshape(-1,n)
 a=doc['meshes'][0]['primitives'][0]
 verts=attr(a['attributes']['POSITION'],3)
 coords=verts[:,[2,0,1]].copy();coords[:,1]*=-1
 coords[:,2]-=coords[:,2].min()
 coords*=size/np.ptp(coords[:,0 if auto else 2])
 uvs=attr(a['attributes']['TEXCOORD_0'],2)
 faces=attr(a['indices'],1).reshape(-1,3)[:,[0,2,1]]
 combined=np.column_stack([coords,uvs])[faces]
 assert np.isfinite(combined).all()
 mesh=meshes[name];mesh.clear();mesh[name].extend(combined.astype('<f4').tobytes())
 pbr=doc['materials'][0]['pbrMetallicRoughness']
 tex=doc['textures'][pbr['baseColorTexture']['index']]['source']
 filename=name+'.jpg'
 (root/'Content/Seoul/Data'/filename).write_bytes(view(doc['images'][tex]['bufferView']))
 mat(name,'ffffff',.23 if auto else .73,.39 if auto else 0,0,filename)
 mats[name]['surface']=surfaces(root/'Content/Seoul/Data',name,doc,view,combined,auto)
for i,slug in enumerate(people):addmodel('Local'+str(i),slug,[1.78,1.66,1.69,1.73,1.8,1.67,1.77,1.63][i],False)
exec((root/'Tools/coachwork.py').read_text())
for name,slug in zip(['CarPaint','CarWhite','CarTaxi'],cars):
 addmodel(name,slug,4.64,True)
 group=name
 if name=='CarTaxi':
  box('Rubber',.04,0,1.42,.292,.487,.045)
  box('BusLight',.04,0,1.461,.252,.472,.124)
  for s in [-1,1]:wall('TaxiSign',(.04+s*.129,-s*.231),(.04+s*.129,s*.231),1.466,1.578)
 for s in [-1,1]:
  box('Frame',s*2.309,0,.469,.057,.563,.165)
  wall('Plate20',(s*2.341,-s*.258),(s*2.341,s*.258),.485,.618)
 coachwork(name)
# Fixed pedestrian poses, placed in conversations and along the storefront edge.
def person(i,x,y,angle):
 objects.append(['Local'+str(i),x,y,elev(x,y)+.155,angle])
for row in [(1,-3.5,7.23,12),(2,-2.49,7.69,205),(2,4.8,5.94,13),(4,5.83,6.14,197),(7,10,7.97,98),(5,14,5.1,152),(7,2.83,6.72,-152),(0,-4.83,1.33,-44),(4,-15.3,6,-19),(3,-14.31,5.57,143),(1,21,8,96),(5,-.92,8.71,-81)]:person(*row)
rng.seed(102)
for side in [-1,1]:
 for j in range(117):
  x=rng.uniform(-211,225);y=rng.uniform(2.2,7.3) if side>0 else rng.uniform(-36.5,-31)
  if -21<x<26 and side>0 or 125<x<152 or abs(x+149)<18:continue
  if not pave.contains(sh.Point(x,y)):continue
  person(rng.randrange(8),x,y,choose([0,180])+rng.uniform(-29,29))
