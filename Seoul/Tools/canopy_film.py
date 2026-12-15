"""Render a moving comparison from two sidewalks. Leaves share UE offsets."""
import importlib.util
module=importlib.util.spec_from_file_location('breeze',root/'Tools/breeze.py')
wind=importlib.util.module_from_spec(module)
module.loader.exec_module(wind)
tour='hotelfilm' in arg
if tour:
 track=np.loadtxt(root.parent/'hoteltrack.txt')
 assert track.shape==(193,7)
folder=root.parent/(('hoteltest' if 'test' in arg else 'hotelfilm') if tour else ('treetest' if 'test' in arg else 'treefilm'))
commuters='commuters' in arg
if commuters:
 folder=root.parent/('peoplecheck' if 'test' in arg else 'peoplefilm')
 sidewalk=np.loadtxt(root.parent/'peopletrack.txt')
 assert sidewalk.shape==(96,7)
if 'lanefilm' in arg:
 commuters=True
 folder=root.parent/('lanetest' if 'test' in arg else 'lanefilm')
 sidewalk=np.loadtxt(root.parent/'lane16.txt')
 assert sidewalk.shape==(145,7)
folder.mkdir(exist_ok=True)
sc.render.use_persistent_data=True
pieces=[]
for ob in list(sc.objects):
 if ob.type!='MESH' or not ob.name.startswith('Tree'):continue
 x,y,z=ob.location;x=float(x);y=float(y)
 if tour:
  if not (-182<x<-70 and -41<y<2):continue
 elif min(math.hypot(x+10,y),math.hypot(x-43,y+94))>25:continue
 ob.data=ob.data.copy()
 mesh=ob.data;verts=np.empty(len(mesh.vertices)*3,'f4')
 mesh.vertices.foreach_get('co',verts)
 verts=verts.reshape(-1,3)
 uv=np.empty(len(mesh.loops)*2,'f4')
 mesh.uv_layers[0].data.foreach_get('uv',uv);uv=uv.reshape(-1,2);uv[:,1]=1-uv[:,1]
 slots=np.zeros(len(mesh.polygons),np.int32)
 mesh.polygons.foreach_get('material_index',slots)
 take=np.repeat(np.isin(slots,[i for i,m in enumerate(mesh.materials) if m.name in ['Bud','Shade','Sun']]),3)
 assert len(verts)==len(uv) and take.any()
 r=ob.rotation_euler.z
 world=np.array([[math.cos(r),-math.sin(r),0],[-math.sin(r),-math.cos(r),0],[0,0,1]])
 points=verts[take]@world.T+[x,-y,z]
 pieces.append((mesh,verts,take,points,world,uv[take],verts[take].copy()))
print('Animated trees',len(pieces))
slides=np.loadtxt(root.parent/'panels.txt',dtype=int)
assert slides.shape==(240,4)
screens=[]
for key in ['H1Screen','Vega151','Nine152','Scarlet148']:
 slot=next(s for s in bpy.data.objects[key].material_slots if s.material==mats['TrackAd0' if key=='Scarlet148' else 'NineAd0' if key=='Nine152' else 'Media0'])
 slot.link='OBJECT'
 screens.append(slot)
for k in range(*map(int,arg[3:6])):
 animate(k)
 for j,(slot,ad) in enumerate(zip(screens,slides[k])):slot.material=mats[('TrackAd%d' if j==3 else 'NineAd%d' if j==2 else 'Media%d')%ad]
 for mesh,verts,take,points,rotation,uv,initial in pieces:
  verts[take]=initial+wind.breeze(points,uv,k/24.,city['materials']['Bud']['breeze'])@rotation
  mesh.vertices.foreach_set('co',verts.ravel())
  mesh.update()
 if commuters:eye,look,lens=sidewalk[k,:3],sidewalk[k,3:6],sidewalk[k,6]
 elif tour:eye,look,lens=track[k,:3],track[k,3:6],track[k,6]
 else:eye,look,lens=wind.dolly(city['cameras'],k)
 cam.location=Vector((eye[0],-eye[1],eye[2]));cam.data.lens=lens
 cam.rotation_euler=(Vector((look[0],-look[1],look[2]))-cam.location).to_track_quat('-Z','Y').to_euler()
 sc.render.filepath=str(folder/('%04d.png'%k));bpy.ops.render.render(write_still=True)
