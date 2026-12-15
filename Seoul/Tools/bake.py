"""Run from Unreal Editor with -ExecutePythonScript. Only writes to /Game/Seoul."""
import unreal as ue
from pathlib import Path
import json,math
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
src=root/'Reference';data=root/'Content/Seoul/Data'
doc=json.loads((src/'scene.json').read_text())
doc['groups']=json.loads((src/'Engine.json').read_text())['groups']
doc['materials'].update(json.loads((src/'courier.json').read_text()))
out='/Game/Seoul/'
assets=ue.EditorAssetLibrary
factory=ue.AssetToolsHelpers.get_asset_tools()
edit=ue.MaterialEditingLibrary
level=ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors=ue.get_editor_subsystem(ue.EditorActorSubsystem)
def rgb(s):return ue.LinearColor(*[(v/255)**2.2 for v in bytes.fromhex(s)],1.)
def store(obj):
 if not assets.save_loaded_asset(obj,False):raise RuntimeError('Cannot save '+obj.get_path_name())
for k in ['Textures','Meshes','Materials']:
 if not assets.does_directory_exist(out+k):assets.make_directory(out+k)
textures={}
def texture(fn):
 if fn in textures:return textures[fn]
 path=out+'Textures/'+Path(fn).stem
 if assets.does_asset_exist(path):t=assets.load_asset(path)
 else:
  job=ue.AssetImportTask()
  for n,v in [('automated',True),('save',True),('filename',str(data/fn)),('destination_path',out+'Textures')]:job.set_editor_property(n,v)
  factory.import_asset_tasks([job])
  t=assets.load_asset(path)
 if not t:raise RuntimeError(fn)
 if '_nor_gl' in fn:
  t.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_NORMALMAP)
  t.set_editor_property('flip_green_channel',True)
  t.set_editor_property('srgb',False)
 elif '_Rough' in fn or '_Masks' in fn:
  t.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_MASKS)
  t.set_editor_property('srgb',False)
 store(t);textures[fn]=t
 return t
def material(key,d):
 name='M_'+key;path=out+'Materials/'+name
 m=assets.load_asset(path) if assets.does_asset_exist(path) else factory.create_asset(name,out+'Materials',ue.Material,ue.MaterialFactoryNew())
 edit.delete_all_material_expressions(m)
 def expr(kind,x,y,**props):
  e=edit.create_material_expression(m,getattr(ue,'MaterialExpression'+kind),x,y)
  for n,v in props.items():e.set_editor_property(n,v)
  return e
 def mul(a,b,x,y):
  e=expr('Multiply',x,y)
  for pin,obj in [('A',a),('B',b)]:
   if not edit.connect_material_expressions(obj,'',e,pin):raise RuntimeError(key+pin)
  return e
 def plug(node,s):
  if not edit.connect_material_property(node,'',getattr(ue.MaterialProperty,'MP_'+s)):raise RuntimeError(key+s)
 def tex(fn,kind,y):
  return expr('TextureSample',-1040,y,texture=texture(fn),sampler_type=getattr(ue.MaterialSamplerType,'SAMPLERTYPE_'+kind))
 base=expr('Constant3Vector',-1080,-630,constant=rgb(d['color']))
 if d['tex']:base=mul(tex(d['tex'],'COLOR',-425),base,-635,-310)
 cloth=d.get('cloth')
 if cloth:
  alpha=expr('ComponentMask',-714,404,r=True,g=False,b=False,a=False)
  if not edit.connect_material_expressions(tex(cloth['mask'],'MASKS',415),'',alpha,''):raise RuntimeError('Clothing UV '+key)
  amount=mul(alpha,expr('Constant',-680,568,r=cloth['value']),-410,408)
  mono=expr('Desaturation',-458,-591)
  if not edit.connect_material_expressions(base,'',mono,''):raise RuntimeError('Fabric luminance '+key)
  shade=ue.LinearColor(*[(v/255)**2.2*cloth['gain'] for v in bytes.fromhex(cloth['tint'])],1.)
  dyed=mul(mono,expr('Constant3Vector',-466,-778,constant=shade),-202,-544)
  blend=expr('LinearInterpolate',56,-321)
  for wire,pin in [(base,'A'),(dyed,'B'),(amount,'Alpha')]:
   if not edit.connect_material_expressions(wire,'',blend,pin):raise RuntimeError('Fabric tint '+key)
  base=blend
 wet=d.get('weather')
 if wet:
  s=wet['scale']
  coord=expr('TextureCoordinate',-1870,840,coordinate_index=0,u_tiling=s,v_tiling=s)
  mask=tex(wet['tex'],'MASKS',860)
  # TextureSample's first input is the UV channel.
  if not edit.connect_material_expressions(coord,'',mask,''):raise RuntimeError('Weather UV '+key)
  def channel(label,y):
   c=expr('ComponentMask',-760,y,r=label=='R',g=label=='G',b=label=='B',a=False)
   if not edit.connect_material_expressions(mask,'',c,''):raise RuntimeError('Channel '+label)
   return c
  base=mul(base,channel('B',755),-280,-315)
 if 'cutout' in d:
  m.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
  m.set_editor_property('two_sided',True)
  m.set_editor_property('opacity_mask_clip_value',.36)
  leaf=expr('ComponentMask',-660,460,r=True,g=False,b=False,a=False)
  if not edit.connect_material_expressions(tex(d['cutout'],'MASKS',485),'',leaf,''):raise RuntimeError('Mask '+key)
  plug(leaf,'OPACITY_MASK')
 if 'breeze' in d:
  # The leaf atlas has four rows. The stem shares the bottom UV edge.
  # Use centimetres and absolute pre-deformation positions in both wave phases.
  def unary(op,value,x,y,**opts):
   node=expr(op,x,y,**opts)
   if not edit.connect_material_expressions(value,'',node,''):raise RuntimeError('Wind input '+op)
   return node
  def pair(op,a,b,x,y):
   node=expr(op,x,y)
   for v,pin in [(a,'A'),(b,'B')]:
    if not edit.connect_material_expressions(v,'',node,pin):raise RuntimeError('Wind '+op+' '+pin)
   return node
  def vec(xyz,x,y):
   return expr('Constant3Vector',x,y,constant=ue.LinearColor(*xyz,1.))
  uv=expr('TextureCoordinate',-2120,1600,coordinate_index=0,u_tiling=1.,v_tiling=4.)
  v=unary('ComponentMask',uv,-1860,1600,r=False,g=True,b=False,a=False)
  tip=unary('OneMinus',unary('Frac',v,-1610,1610),-1360,1610)
  pos=expr('WorldPosition',-2320,936,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
  clock=expr('Time',-2320,1170)
  waves=[]
  for j,(frequency,direction,amplitude) in enumerate(d['breeze']):
   y=745+432*j
   phase=pair('DotProduct',pos,vec(direction,-2120,y+12),-1790,y+13)
   period=mul(clock,expr('Constant',-2080,y+181,r=frequency),-1770,y+180)
   cycle=pair('Add',phase,period,-1480,y+134)
   value=unary('Sine',cycle,-1250,y+130,period=1.)
   waves.append(mul(value,vec(amplitude,-1140,y+268),-840,y+182))
  plug(mul(pair('Add',*waves,-549,1176),mul(tip,tip,-773,1580),-250,1280),'WORLD_POSITION_OFFSET')
 if 'opacity' in d:
  m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
  m.set_editor_property('translucency_lighting_mode',ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
  m.set_editor_property('two_sided',True)
  plug(expr('Constant',-210,351,r=d['opacity']),'OPACITY')
 plug(base,'BASE_COLOR')
 if 'surface' in d:
  maps=d['surface']
  packed=tex(maps['packed'],'MASKS',52)
  plug(tex(maps['normal'],'NORMAL',840),'NORMAL')
  def surface_channel(g,y):
   pin=expr('ComponentMask',-351,y,r=False,g=g,b=not g,a=False)
   if not edit.connect_material_expressions(packed,'',pin,''):raise RuntimeError('Packed surface '+key)
   return pin
  plug(surface_channel(False,46),'METALLIC')
  rough=surface_channel(True,200)
 else:
  plug(expr('Constant',-355,46,r=d['metal']),'METALLIC')
  rough=expr('Constant',-644,200,r=d['rough']*(1.33 if d['pbr'] else 1))
 if d['glow']:plug(mul(base,expr('Constant',-594,-41,r=d['glow']*3.4),-325,-125),'EMISSIVE_COLOR')
 if d['pbr']:
  grayscale=expr('ComponentMask',-750,112,r=True,g=False,b=False,a=False)
  if not edit.connect_material_expressions(tex(d['pbr']+'_Rough.jpg','MASKS',103),'',grayscale,''):raise RuntimeError('Roughness '+key)
  rough=mul(rough,grayscale,-354,200)
  normal=tex(d['pbr']+'_nor_gl.jpg','NORMAL',490)
  if wet:
   rough=mul(rough,channel('R',879),-129,200)
   flat=expr('Constant3Vector',-660,385,constant=ue.LinearColor(0.,0.,1.,1.))
   blend=expr('LinearInterpolate',-400,543)
   for wire,pin in [(flat,'A'),(normal,'B'),(channel('G',1003),'Alpha')]:
    if not edit.connect_material_expressions(wire,'',blend,pin):raise RuntimeError('Wet normal '+key)
   normal=blend
  plug(normal,'NORMAL')
 plug(rough,'ROUGHNESS')
 if key in ('Casing','Leaf','Leaf2','Mural','Wrap8','Soffit8'):m.set_editor_property('two_sided',True)
 edit.recompile_material(m);store(m)

def spawn(cls,label,p=(0,0,0),yaw=0,pitch=0):
 actor=actors.spawn_actor_from_class(cls,ue.Vector(*[100*q for q in p]),ue.Rotator(roll=0,pitch=pitch,yaw=yaw))
 if actor is None:raise RuntimeError(label)
 actor.set_actor_label(label)
 return actor
if assets.does_asset_exist(out+'Hongdae'):
 raise RuntimeError('Move the old Hongdae map and Meshes folder before rebuilding the geometry.')
for name,d in doc['materials'].items():material(name,d)
for name in doc['groups']:
 path=out+'Meshes/SM_'+name
 if not assets.does_asset_exist(path):
  mesh=ue.SeoulBakeLibrary.bake_group(str(src),name)
  if not mesh:raise RuntimeError(name)
  store(mesh)
if not level.new_level(out+'Hongdae'):raise RuntimeError('Map creation failed')
instanced={obj[0] for obj in doc['objects']+[doc['reviewPlayer']]}|set(doc['wear'].values())
instanced.update(row[0] for row in doc['bus_parts'])
for name in doc['groups']:
 path=out+'Meshes/SM_'+name
 mesh=assets.load_asset(path)
 if not mesh:raise RuntimeError(name)
 if name in instanced:continue
 a=spawn(ue.StaticMeshActor,name)
 c=a.static_mesh_component;c.set_mobility(ue.ComponentMobility.MOVABLE)
 c.set_static_mesh(mesh);c.set_mobility(ue.ComponentMobility.STATIC)
 c.set_collision_profile_name('BlockAll')
def outfit(c,i):
 key=doc['outfits'].get(str(i))
 if key:
  mat=assets.load_asset(out+'Materials/M_'+key)
  if not mat:raise RuntimeError(key)
  c.set_material(0,mat)
assert doc['objects'][7][0]=='Local0' and doc['wear']['7']=='Wear0_32' and doc['outfits']['7']=='Local0_4'
for index,name in doc['wear'].items():
 owner,x,y,z,yaw=doc['objects'][int(index)]
 a=spawn(ue.StaticMeshActor,'Accessory_'+index,(x,y,z),yaw)
 c=a.static_mesh_component;c.set_mobility(ue.ComponentMobility.MOVABLE)
 c.set_static_mesh(assets.load_asset(out+'Meshes/SM_'+name))
 c.set_collision_profile_name('NoCollision')
 if index=='7':a.set_editor_property('tags',[ue.Name('StationReaderBag')])
 if owner.startswith('Stroll'):
  a.set_editor_property('is_editor_only_actor',True)
  a.set_actor_hidden_in_game(True)
 else:c.set_mobility(ue.ComponentMobility.STATIC)
tree_records={r['slot']:r for r in doc['plantings'] if r['slot'] is not None}
for i,(name,x,y,z,yaw) in enumerate(doc['objects']):
 if not name.startswith(('Tree','Local')):continue
 a=spawn(ue.StaticMeshActor,name+'_%d'%i,(x,y,z),yaw)
 c=a.static_mesh_component;c.set_mobility(ue.ComponentMobility.MOVABLE)
 c.set_static_mesh(assets.load_asset(out+'Meshes/SM_'+name));c.set_mobility(ue.ComponentMobility.STATIC)
 if name.startswith('Local'):
  c.set_collision_profile_name('NoCollision');outfit(c,i)
  if i==7:a.set_editor_property('tags',[ue.Name('StationReader')])
 else:
  entry=tree_records[i]
  tag='CityTree' if entry['source']=='Seoul' else 'EstimatedTree'
  tags=[ue.Name(tag)]
  if entry['source']=='Seoul':tags.append(ue.Name('MapoRow_'+str(entry['row'])))
  a.set_editor_property('tags',tags)
  c.set_collision_profile_name('BlockAll')
def retail_fixture(x,y,z):
 # Two rows of five. Snap each diffuse fill to the corresponding
 # strip in PalaceLighting and keep the emitting plane just below it.
 if 21<x<41 and y in (14.64,18.23) and abs(z-5.13)<.001:
  return (21.55+3.29*round((x-21.55)/3.29),15.23 if y<16 else 18.99,5.41)
 return None
def station_fixture(x,y,z):
 # Four LED strips under the north edge of the station canopy. The
 # emitting planes sit just below the geometry to avoid self-shadowing.
 if (x in (.83,4.11,7.39,10.67) and abs(y-4.792)<.001 and abs(z-3.028)<.001):
  return x,4.786,3.334
 return None
def flagship_fixtures(lights):
 # Consolidate Cycles fills into the three actual ceiling apertures.
 # Input units are metres. Retain combined flux and direct it downward.
 geometry={'Table':(-23.02,-47.915,1.403,6.54,5.07),
           'Court':(-16.63,-46.54,1.403,5.52,5.49),
           'Door':(-22.92,-43.635,1.403,6.23,1.723)}
 regions={label:[] for label in geometry}
 for i,(x,y,z,power,color,r,reach) in enumerate(lights):
  if x in (-26.68,-23.6,-20.78,-16.82,-13.12) and y in (-42.96,-46.93,-49.895) and abs(z-1.038)<.001:
   key='Court' if x> -20 else 'Door' if y> -44 else 'Table'
   regions[key].append(i)
 if [len(regions[label]) for label in geometry]!=[6,6,3]:raise RuntimeError('Stand Oil fixture mismatch')
 for label,indices in regions.items():
  yield label,geometry[label],indices,sum(lights[j][3] for j in indices)*13
replaced=set()
for label,(x,y,z,width,depth),indices,flux in flagship_fixtures(doc['lights']):
 replaced.update(indices)
 a=spawn(ue.RectLight,'Ceiling151_'+label,(x,y,z),90,-90)
 c=a.rect_light_component
 c.set_mobility(ue.ComponentMobility.MOVABLE)
 c.set_editor_property('intensity_units',ue.LightUnits.LUMENS)
 c.set_source_width(width*100.);c.set_source_height(depth*100.)
 c.set_light_color(rgb(doc['lights'][indices[0]][4]));c.set_intensity(flux)
 c.set_editor_property('attenuation_radius',680.)
 c.set_cast_shadows(True)
for i,(x,y,z,power,color,r,reach) in enumerate(doc['lights']):
 if i in replaced:continue
 shade=station_fixture(x,y,z)
 fixture=shade or retail_fixture(x,y,z)
 if fixture:
  a=spawn(ue.RectLight,('Canopy9_%d' if shade else 'ShopLight_%d')%i,fixture,90,-90)
  c=a.rect_light_component
  c.set_mobility(ue.ComponentMobility.MOVABLE)
  c.set_editor_property('intensity_units',ue.LightUnits.LUMENS)
  c.set_source_width(312.4 if shade else 287.);c.set_source_height(7.3 if shade else 10.5)
  c.set_light_color(rgb(color));c.set_intensity(power*13)
  c.set_editor_property('attenuation_radius',reach*100.)
  c.set_cast_shadows(fixture[1]<16.)
  continue
 a=spawn(ue.PointLight,'StreetLight_%d'%i,(x,y,z))
 if (x,y)==(-13.147,13.19):a.set_editor_property('tags',[ue.Name('Glow152')])
 if (x,y)==(-59,8.28):a.set_editor_property('tags',[ue.Name('Glow148')])
 c=a.get_component_by_class(ue.PointLightComponent);c.set_mobility(ue.ComponentMobility.MOVABLE)
 c.set_editor_property('intensity_units',ue.LightUnits.LUMENS)
 c.set_intensity(power*13);c.set_light_color(rgb(color));c.set_cast_shadows(i%7==0)
 c.set_editor_property('source_radius',100*r);c.set_editor_property('attenuation_radius',100*reach)
spawn(ue.SkyAtmosphere,'Sky')
sun=spawn(ue.DirectionalLight,'Dusk',yaw=-121,pitch=-6)
c=sun.get_component_by_class(ue.DirectionalLightComponent);c.set_mobility(ue.ComponentMobility.MOVABLE)
c.set_intensity(3.8);c.set_light_color(rgb('ffccaa'));c.set_editor_property('atmosphere_sun_light',True)
sky=spawn(ue.SkyLight,'Skylight')
c=sky.get_component_by_class(ue.SkyLightComponent);c.set_mobility(ue.ComponentMobility.MOVABLE)
c.set_editor_property('real_time_capture',True);c.set_intensity(.72)
fog=spawn(ue.ExponentialHeightFog,'Haze',(0,0,-3))
fog.get_component_by_class(ue.ExponentialHeightFogComponent).set_editor_property('fog_density',.013)
spawn(ue.PlayerStart,'Yanghwa_ro',(-51,-6,1.2))
for name,p,look,lens in doc['cameras'].values():
 dx,dy,dz=[b-a for a,b in zip(p,look)]
 yaw=math.degrees(math.atan2(dy,dx))
 pitch=math.degrees(math.atan2(dz,math.hypot(dx,dy)))
 fov=math.degrees(2*math.atan(18/lens))
 cam=spawn(ue.CameraActor,'Review_'+name,p,yaw,pitch)
 cam.get_component_by_class(ue.CameraComponent).set_field_of_view(fov)
plate_no=0
# Park sample traffic in the editor only. Runtime spawns the moving versions.
for i,(name,x,y,z,yaw) in enumerate(doc['objects']+[doc['reviewPlayer']]):
 if not name.startswith(('Car','Bus','Stroll')):continue
 a=spawn(ue.StaticMeshActor,'ReviewTraffic_%d'%i,(x,y,z),yaw)
 a.set_editor_property('is_editor_only_actor',True)
 a.set_actor_hidden_in_game(True)
 c=a.static_mesh_component;c.set_mobility(ue.ComponentMobility.MOVABLE)
 c.set_static_mesh(assets.load_asset(out+'Meshes/SM_'+name))
 c.set_collision_profile_name('NoCollision');outfit(c,i)
 if name.startswith(('Car','Bus')):
  k=c.get_material_index('M_Plate20')
  plate=assets.load_asset(out+'Materials/M_Plate%02d'%plate_no)
  if k<0 or not plate:raise RuntimeError('No number plate for '+name)
  c.set_material(k,plate);plate_no+=1
 if name=='Bus':
  d=1 if yaw==0 else -1
  for k,(key,dx,dy,dz,hinge) in enumerate(doc['bus_parts']):
   a=spawn(ue.StaticMeshActor,'CoachPart_%d_%d'%(i,k),(x+d*dx,y+d*dy,z+dz),yaw)
   a.set_editor_property('is_editor_only_actor',True)
   a.set_actor_hidden_in_game(True)
   c=a.static_mesh_component;c.set_mobility(ue.ComponentMobility.MOVABLE)
   c.set_static_mesh(assets.load_asset(out+'Meshes/SM_'+key))
   c.set_collision_profile_name('NoCollision')
if plate_no!=21:raise RuntimeError('Review car count mismatch')
import runpy
runpy.run_path(str(root/'Tools/contact.py'))
runpy.run_path(str(root/'Tools/blue_hour.py'))
ue.log('SEOUL_BAKE_OK')
