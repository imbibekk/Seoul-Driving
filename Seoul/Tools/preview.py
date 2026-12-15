import bpy,math,sys,json,numpy as np
from pathlib import Path
from mathutils import Vector
root=Path(__file__).resolve().parents[1];ref=root/'Reference';data=root/'Content/Seoul/Data'
arg=sys.argv[sys.argv.index('--')+1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene;city=json.loads((ref/'scene.json').read_text())
sc.render.engine='CYCLES'
sc.cycles.samples=int(arg[1]);sc.cycles.use_denoising=True
sc.cycles.max_bounces=6;sc.cycles.diffuse_bounces=3;sc.cycles.glossy_bounces=3
sc.render.resolution_x=int(arg[0]);sc.render.resolution_y=round(int(arg[0])*.5625)
sc.render.resolution_percentage=100
sc.render.image_settings.file_format='PNG'
sc.view_settings.view_transform='AgX';sc.view_settings.look='AgX - Medium High Contrast'
sc.view_settings.exposure=.15
try:
 prefs=bpy.context.preferences.addons['cycles'].preferences
 prefs.compute_device_type='METAL';prefs.get_devices()
 if 'plain' not in arg and any(q.type=='METAL' for q in prefs.devices):
  for device in prefs.devices:device.use=device.type=='METAL'
  sc.cycles.device='GPU'
except Exception as ex:print(ex)
def color(s):return tuple((v/255.)**2.2 for v in bytes.fromhex(s))
def texture(t,name,raw=False):
 node=t.nodes.new('ShaderNodeTexImage')
 node.image=bpy.data.images.load(str(data/name),check_existing=True)
 if raw:node.image.colorspace_settings.name='Non-Color'
 return node.outputs[0]
if 'follow' in arg or 'fitting' in arg:city['materials'].update(json.loads((ref/'courier.json').read_text()))
mats={}
for name,desc in city['materials'].items():
 m=mats[name]=bpy.data.materials.new(name);m.use_nodes=True;t=m.node_tree;link=t.links.new
 bs=t.nodes.get('Principled BSDF');p=bs.inputs
 p['Roughness'].default_value=desc['rough'];p['Metallic'].default_value=desc['metal']
 col=(*color(desc['color']),1);p['Base Color'].default_value=col
 if 'cutout' in desc:
  alpha=t.nodes.new('ShaderNodeMath');alpha.operation='GREATER_THAN';alpha.inputs[1].default_value=.36
  link(texture(t,desc['cutout'],True),alpha.inputs[0]);link(alpha.outputs[0],p['Alpha'])
 if 'opacity' in desc:
  p['Alpha'].default_value=desc['opacity']
 if desc['tex']:
  tex=texture(t,desc['tex'])
  mul=t.nodes.new('ShaderNodeMixRGB');mul.blend_type='MULTIPLY';mul.inputs[0].default_value=1
  link(tex,mul.inputs[1]);mul.inputs[2].default_value=col;link(mul.outputs[0],p['Base Color'])
 if desc['glow']:
  p['Emission Strength'].default_value=desc['glow']
  if desc['tex']:link(mul.outputs[0] if 'cutout' in desc else tex,p['Emission Color'])
  else:p['Emission Color'].default_value=col
 if desc['pbr']:
  n=t.nodes.new('ShaderNodeNormalMap');n.inputs[0].default_value=.62
  link(texture(t,desc['pbr']+'_nor_gl.jpg',True),n.inputs[1]);link(n.outputs[0],p['Normal'])
  r=t.nodes.new('ShaderNodeMath');r.operation='MULTIPLY';r.inputs[1].default_value=desc['rough']*1.33
  link(texture(t,desc['pbr']+'_Rough.jpg',True),r.inputs[0]);link(r.outputs[0],p['Roughness'])
 if 'surface' in desc:
  maps=desc['surface']
  n=t.nodes.new('ShaderNodeNormalMap')
  link(texture(t,maps['normal'],True),n.inputs[1]);link(n.outputs[0],p['Normal'])
  split=t.nodes.new('ShaderNodeSeparateColor')
  link(texture(t,maps['packed'],True),split.inputs[0])
  link(split.outputs[1],p['Roughness']);link(split.outputs[2],p['Metallic'])
 if desc.get('cloth'):
  cloth=desc['cloth']
  mono=t.nodes.new('ShaderNodeRGBToBW');link(mul.outputs[0],mono.inputs[0])
  tint=t.nodes.new('ShaderNodeMixRGB');tint.blend_type='MULTIPLY';tint.inputs[0].default_value=1.
  tint.inputs[1].default_value=(*[q*cloth['gain'] for q in color(cloth['tint'])],1.)
  link(mono.outputs[0],tint.inputs[2])
  amount=t.nodes.new('ShaderNodeMath');amount.operation='MULTIPLY';amount.inputs[1].default_value=cloth['value']
  link(texture(t,cloth['mask'],True),amount.inputs[0])
  mix=t.nodes.new('ShaderNodeMixRGB');link(amount.outputs[0],mix.inputs[0])
  link(mul.outputs[0],mix.inputs[1]);link(tint.outputs[0],mix.inputs[2]);link(mix.outputs[0],p['Base Color'])
 if desc.get('weather'):
  # The stored mesh V coordinate is inverted for Blender, so undo the
  # origin offset once before sampling the metre-scale moisture field.
  wet=desc['weather'];s=wet['scale']
  uv=t.nodes.new('ShaderNodeTexCoord')
  scale=t.nodes.new('ShaderNodeVectorMath');scale.operation='MULTIPLY_ADD'
  link(uv.outputs['UV'],scale.inputs[0]);scale.inputs[1].default_value=(s,s,1.)
  scale.inputs[2].default_value=(0.,1.-s,0.)
  mask=texture(t,wet['tex'],True);link(scale.outputs[0],mask.node.inputs['Vector'])
  channels=t.nodes.new('ShaderNodeSeparateColor');link(mask,channels.inputs[0])
  for pin,out_index in [('Roughness',0),('Base Color',2)]:
   old=p[pin].links[0].from_socket
   mod=t.nodes.new('ShaderNodeMixRGB');mod.blend_type='MULTIPLY';mod.inputs[0].default_value=1.
   link(old,mod.inputs[1]);link(channels.outputs[out_index],mod.inputs[2]);link(mod.outputs[0],p[pin])
  link(channels.outputs[1],n.inputs['Strength'])
def new(name,data):
 o=bpy.data.objects.new(name,data);sc.collection.objects.link(o);return o
raw=np.fromfile(ref/'Hongdae.bin',dtype='<f4').reshape(-1,3,5)
def mesh(name,parts):
 a=np.concatenate([raw[offset//60:offset//60+n] for _,offset,n in parts])[:,[0,2,1],:].reshape(-1,5)
 a[:,1]*=-1;a[:,4]=1-a[:,4]
 me=bpy.data.meshes.new(name)
 N=len(a);me.vertices.add(N);me.vertices.foreach_set('co',a[:,:3].copy().ravel())
 me.loops.add(N);me.loops.foreach_set('vertex_index',np.arange(N,dtype=np.int32))
 me.polygons.add(N//3);me.polygons.foreach_set('loop_start',np.arange(0,N,3,dtype=np.int32))
 for m,_,n in parts:me.materials.append(mats[m])
 me.polygons.foreach_set('material_index',np.repeat(np.arange(len(parts),dtype=np.int32),[p[2] for p in parts]))
 me.update()
 me.uv_layers.new(name='UVMap').data.foreach_set('uv',a[:,3:].copy().ravel());me.update()
 if name=='Bus' or name.startswith(('Car','Local','Stroll','Wear')):
  import bmesh
  bm=bmesh.new();bm.from_mesh(me);bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=.00001)
  for f in bm.faces:f.smooth=name!='Bus' or me.materials[f.material_index].name.startswith('Local')
  bm.to_mesh(me);bm.free()
 me.update()
 return me
vehicles={}
instanced={obj[0] for obj in city['objects']+[city['reviewPlayer']]}|set(city['wear'].values())
instanced.update(p[0] for p in city['bus_parts'])
bus_rigs=[]
for name,parts in city['groups'].items():
 me=mesh(name,parts)
 if name in instanced:vehicles[name]=me
 else:new(name,me)
motion='motion' in arg
traffic=[]
for slot,(name,x,y,z,yaw) in enumerate(city['objects']+[city['reviewPlayer']]):
 if motion and (name.startswith('Stroll') or slot==7):continue
 ob=new(name,vehicles[name]);ob.location=(x,-y,z);ob.rotation_euler.z=-math.radians(yaw)
 gear=city['wear'].get(str(slot))
 if gear:
  accessory=new(gear,vehicles[gear]);accessory.location=ob.location;accessory.rotation_euler=ob.rotation_euler
 if str(slot) in city['outfits']:
  ob.material_slots[0].link='OBJECT';ob.material_slots[0].material=mats[city['outfits'][str(slot)]]
 if name.startswith(("Bus","Car")):
  face=next(slot for slot in ob.material_slots if slot.material==mats['Plate20'])
  face.link='OBJECT';face.material=mats['Plate%02d'%len(traffic)]
  traffic.append(ob)
  if name=='Bus':
   rig=[]
   for key,dx,dy,dz,hinge in city['bus_parts']:
    part=new(key,vehicles[key]);part.parent=ob
    part.location=(dx,-dy,dz);rig.append((part,hinge))
   bus_rigs.append(rig)
exec((root/'Tools/motor_lights.py').read_text())
spill={}
for j,(x,y,z,pow,col,r,reach) in enumerate(city['lights']):
 light=bpy.data.lights.new('Local','POINT');light.energy=pow;light.color=color(col);light.shadow_soft_size=r
 ob=new('Local',light);ob.location=(x,-y,z)
 if (x,y)==(-13.147,13.19):spill[2]=light
 if (x,y)==(-59,8.28):spill[3]=light
w=sc.world=bpy.data.worlds.new('Evening')
w.use_nodes=True;t=w.node_tree
h=t.nodes.new('ShaderNodeTexEnvironment');h.image=bpy.data.images.load(str(data/'modern_evening_street_hdri.hdr'))
t.links.new(h.outputs[0],t.nodes['Background'].inputs[0]);t.nodes['Background'].inputs[1].default_value=.6
# Use the street HDR for indirect light only. A blue hour sky is visible to the lens.
bg=t.nodes['Background'];sky=t.nodes.new('ShaderNodeBackground')
sky.inputs[0].default_value=(.17,.26,.47,1);sky.inputs[1].default_value=1.1
mix=t.nodes.new('ShaderNodeMixShader');rays=t.nodes.new('ShaderNodeLightPath')
t.links.new(rays.outputs['Is Camera Ray'],mix.inputs[0]);t.links.new(bg.outputs[0],mix.inputs[1]);t.links.new(sky.outputs[0],mix.inputs[2])
t.links.new(mix.outputs[0],t.nodes['World Output'].inputs[0])
exec((root/'Tools/air.py').read_text())
cam=sc.camera=new('Lens',bpy.data.cameras.new('Lens'))
cam.data.clip_end=1300
views={'station':((-8,5.64,1.74),(.5,3.15,2.37),31),'street':((-41.4,-3.11,1.52),(12,-6,4.93),34),'curb':((-10.8,2.64,1.67),(.12,3.78,2.19),34),'driver':((-53.5,-6,1.68),(11,-7.4,4.14),32),'exit8':((149,5.45,1.22),(142,3.5,1.58),28),'stair':((-3.46,3.41,1.81),(1.5,2.66,1.44),22),'entry':((-8.2,3.96,1.77),(.1,2.58,2.24),32),'walk':((-12,6.3,1.78),(7,4.07,2.82),30),'avenue':((-51,-5.9,2.59),(12,-7.4,5),31),'roof':((-134,-140,183),(10,0,10),37)}
grid=json.loads((ref/'grade.json').read_text())
def viewpoint(x,y,h):return (x,y,grid[250+round(.5*y)][300+round(.5*x)]+h)
for j,(x,y,X,Y,h) in enumerate([(-5.28,99.44,-3.66,79.8,5.7),(62.49,88.45,72.12,88.09,1.8),(-198.82,355.21,-208.56,357.08,1.96)]):
 views['site'+str(j)]=(viewpoint(x,y,1.8),viewpoint(X,Y,h),39)
views['platform']=(viewpoint(157,-12.6,1.67),viewpoint(190,-17.95,2.47),36)
views['stop']=(viewpoint(79,-6.96,1.82),viewpoint(96,-10.16,1.85),34)
views['cross']=(viewpoint(167,-5,1.91),viewpoint(192,-17.17,1.98),39)
views['canopy']=(viewpoint(-7.56,4.21,1.76),viewpoint(-1.15,2.68,2.05),27)
views['corner']=(viewpoint(-17.4,3.5,1.72),viewpoint(10,7,4.1),33)
views['stationWide']=(viewpoint(-10.43,5.23,1.74),viewpoint(1,3.7,2.22),32)
for name,x,y,z,a,b,c,lens in [('turn',-6,6,1.74,-7,32,3.45,25),('lane',-7,28,1.64,-6,58,3.39,29),('red',-5,61,1.73,-3,90,3.18,26),('fashion',-1,97,1.77,41,96,4.15,27),('return',-5,49,1.68,-7,15,4,27),('palace',-13,13,1.82,2,27,5.31,28)]:
 views[name]=(viewpoint(x,y,z),viewpoint(a,b,c),lens)
views['junction']=(viewpoint(-2.35,96.2,1.8),viewpoint(-4.08,78.9,5.6),30)
views['counter']=(viewpoint(-4.99,18.6,1.77),viewpoint(-.86,21.8,1.82),25)
views.update({k:v[1:] for k,v in city['cameras'].items()})
if 'jstops' in arg:
 # Optional first-person review at the same XY, pitch and 78 degree
 # horizontal FOV as StartBoards. Pavement heights use the source grade.
 folder=root.parent/'JStops'
 folder.mkdir(exist_ok=True)
 stops=np.loadtxt(root.parent/'jstops.txt')
 slides=np.loadtxt(root.parent/'panels.txt',dtype=int)
 hues=np.loadtxt(root.parent/'lightcues.txt').reshape(2,3,3)
 assert set(spill)=={2,3}
 assert stops.shape==(7,5) and slides.shape==(240,4)
 sc.render.use_persistent_data=True
 for index,name,k in [(1,'NineFirst',24),(1,'NineNext',87),(1,'NineLast',159),(2,'NineShops',24),(3,'NineDoor',24),(4,'TrackFirst',24),(4,'TrackNext',87),(4,'TrackLast',159),(5,'TrackShop',24),(6,'TrackCorner',24)]:
  for b,key in enumerate(['H1Screen','Vega151','Nine152','Scarlet148']):
   prefix='TrackAd' if b==3 else 'NineAd' if b==2 else 'Media'
   face=next(s for s in bpy.data.objects[key].material_slots if s.material.name.startswith(prefix))
   face.link='OBJECT'
   face.material=mats[prefix+str(slides[k,b])]
   if b in spill:spill[b].color=tuple((hues[b-2,slides[k,b]]/255.)**2.2)
  x,y,u,v,pitch=stops[index]
  cam.location=Vector(viewpoint(x,y,1.802))
  cam.location.y=-y
  cam.data.lens=18/math.tan(math.radians(39))
  look=Vector((u-x,y-v,math.hypot(u-x,v-y)*math.tan(math.radians(pitch))))
  cam.rotation_euler=look.to_track_quat('-Z','Y').to_euler()
  sc.render.filepath=str(folder/(name+'.png'))
  bpy.ops.render.render(write_still=True)
 arg=arg[:2]
if motion:
 exec((root/'Tools/street_motion.py').read_text())
 arg=arg[:2]
packing='pack' in arg
if len(arg)>3 and not packing:sc.render.use_persistent_data=True
if packing:
 sc.frame_end=len(city['cameras']);sc.render.filepath='//Hongdae_'
for key in (city['cameras'] if packing else arg[2:]):
 if key=="plain":continue
 eye,look,mm=views[key]
 if key=='exit8':eye=viewpoint(149,5.45,1.8);look=viewpoint(142,3.5,2.52)
 cam.data.lens=mm;cam.location=Vector((eye[0],-eye[1],eye[2]))
 cam.rotation_euler=(Vector((look[0],-look[1],look[2]))-cam.location).to_track_quat('-Z','Y').to_euler()
 if packing:
  snapshot=cam.copy();snapshot.data=cam.data.copy();snapshot.name='Review_'+key
  sc.collection.objects.link(snapshot)
  marker=sc.timeline_markers.new(key,frame=len(sc.timeline_markers)+1);marker.camera=snapshot
 else:
  sc.render.filepath=str(root.parent/(key+'.png'));bpy.ops.render.render(write_still=True)
if packing:
 sc.frame_set(1);sc.camera=bpy.data.objects['Review_nine'];bpy.data.objects.remove(cam,do_unlink=True)
 for area in bpy.context.screen.areas:
  if area.type=='VIEW_3D':
   space=area.spaces.active;space.region_3d.view_perspective='CAMERA';space.overlay.show_overlays=False
   space.shading.type='SOLID';space.shading.color_type='TEXTURE';space.clip_end=2400
 note=bpy.data.texts.new('About Hongdae')
 note.write('Seoul After Dark | Hongik University Station. Review angles are on frames 1 to 60. Use F12 for the path-traced view. This scene shares source geometry with the Unreal project. Map © OpenStreetMap contributors (ODbL), terrain NASA SRTM via Mapzen. Street trees Seoul Metropolitan Government, 2026. Materials Poly Haven, pedestrian and vehicle models Mint, CC0. See the project credits for links.')
 for name in ('Media1','Media2','NineAd1','NineAd2','TrackAd1','TrackAd2'):mats[name].use_fake_user=True
 bpy.ops.file.pack_all()
 bpy.ops.wm.save_as_mainfile(filepath=str(root.parent/'Hongdae-Study.blend'),compress=True)
