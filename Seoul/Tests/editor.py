"""Read back the saved assets in a fresh instance of Unreal Editor."""
import unreal as ue,json,math
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
spec=json.loads((root/'Reference/scene.json').read_text())
spec['groups']=json.loads((root/'Reference/Engine.json').read_text())['groups']
world=ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=='Hongdae',world.get_name()
els=ue.EditorAssetLibrary
assert els.load_asset('/Game/Seoul/Materials/M_ContactShade').get_editor_property('material_domain')==ue.MaterialDomain.MD_DEFERRED_DECAL
for name,parts in spec['groups'].items():
 mesh=els.load_asset('/Game/Seoul/Meshes/SM_'+name)
 assert mesh and mesh.get_num_sections(0)>0,name
 for slot in range(len(parts)):assert mesh.get_material(slot),name
actors=ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
labels={a.get_actor_label() for a in actors}
instanced={obj[0] for obj in spec['objects']+[spec['reviewPlayer']]}|set(spec['wear'].values())
instanced.update(row[0] for row in spec['bus_parts'])
assert not (set(spec['groups'])-instanced-labels),set(spec['groups'])-instanced-labels
for label in ['MercureFolds','MercureWest','MercurePodium','CubeSkin','CubeCrown','CubeRetail','LotteSuites','LotteBase','LottePoster','YanghwaEastLines','Exit9','Exit8','NightFrames','MarketRow','RedRoadFurniture','Frontage_358991856','Frontage_358995050','Skylight','Dusk','Yanghwa_ro','Flagship151','FlagSalon','FlagCourt','FlagEditions','FlagFloor','Bikes151','Eland153','ElandPodium','Shoopen','ShoeDisplays','MallLink','Paradise','Palais','PalaceFront','PalaceShop','PalaceEntry','PalaceShelves','Mirae166','HongdaePlatformEast','HongdaePlatformWest','BusLane','SinchonApproach']:
 assert label in labels,label
rects=[a for a in actors if isinstance(a,ue.RectLight)]
assert len(rects)==17
assert len([a for a in rects if a.get_actor_label().startswith('Canopy9_')])==4
assert sum(isinstance(a,ue.PointLight) for a in actors)+len(rects)==len(spec['lights'])-12
soft={'Ceiling151_Table':(-23.02,-47.915,654.,507.,150.),
      'Ceiling151_Court':(-16.63,-46.54,552.,549.,140.),
      'Ceiling151_Door':(-22.92,-43.635,623.,172.3,59.)}
assert set(soft)<=labels
assert 'Hongdae dusk' in labels
for a in rects:
 assert a.get_actor_forward_vector().z<-.999
 c=a.rect_light_component
 p=a.get_actor_location()
 if a.get_actor_label() in soft:
  x,y,w,h,power=soft[a.get_actor_label()]
  assert math.dist((p.x,p.y,p.z),(x*100.,y*100.,140.3))<.1
  assert abs(c.get_editor_property('intensity')-power)<.1
 elif a.get_actor_label().startswith('Canopy9_'):
  assert any(math.dist((p.x,p.y,p.z),(x,478.6,333.4))<.1 for x in (83.,411.,739.,1067.))
  assert abs(c.get_editor_property('intensity')-76.)<.1
  w,h=312.4,7.3
 else:
  assert abs(p.z-541)<.1
  w,h=287.,10.5
 assert abs(c.get_editor_property('source_width')-w)<.1 and abs(c.get_editor_property('source_height')-h)<.1
for name,p,t,lens in spec['cameras'].values():
 cam=next(a for a in actors if a.get_actor_label()=='Review_'+name)
 pos=cam.get_actor_location()
 assert math.dist((pos.x,pos.y,pos.z),[v*100 for v in p])<.1,name
 direction=cam.get_actor_forward_vector()
 aim=[(b-a)/math.dist(t,p) for a,b in zip(p,t)]
 assert math.dist((direction.x,direction.y,direction.z),aim)<.001,name
 fov=cam.get_component_by_class(ue.CameraComponent).get_editor_property('field_of_view')
 assert abs(fov-math.degrees(2*math.atan(18/lens)))<.01,name
expected={f'ReviewTraffic_{i}' for i,(name,*rest) in enumerate(spec['objects']+[spec['reviewPlayer']]) if name.startswith(('Bus','Car','Stroll'))}
review={a.get_actor_label():a for a in actors if a.get_actor_label().startswith('ReviewTraffic_')}
assert sum(obj[0].startswith('Stroll') for obj in spec['objects'])==80
assert len(expected)==80+20+1 and set(review)==expected
assert all(actor.get_editor_property('is_editor_only_actor') for actor in review.values())
# Read back object overrides, not just the defaults assigned to the shared mesh.
by_name={a.get_actor_label():a for a in actors}
assert sum(k.startswith('CoachPart_') for k in by_name)==16
for i,(key,x,y,z,yaw) in enumerate(spec['objects']):
 if key!='Bus':continue
 d=1 if yaw==0 else -1
 for k,(mesh,dx,dy,dz,hinge) in enumerate(spec['bus_parts']):
  a=by_name['CoachPart_%d_%d'%(i,k)]
  assert a.get_editor_property('is_editor_only_actor')
  assert a.static_mesh_component.get_editor_property('static_mesh').get_name()=='SM_'+mesh
  p=a.get_actor_location()
  assert math.dist([p.x,p.y,p.z],[100*(x+d*dx),100*(y+d*dy),100*(z+dz)])<.1
for label,tag in [('Local0_7','StationReader'),('Accessory_7','StationReaderBag')]:
 assert [str(s) for s in by_name[label].get_editor_property('tags')]==[tag]
for index,key in spec['outfits'].items():
 group=spec['objects'][int(index)][0]
 label=('ReviewTraffic_' if group.startswith('Stroll') else group+'_')+index
 actor=by_name[label]
 mat=actor.static_mesh_component.get_material(0)
 assert mat and mat.get_name()=='M_'+key,(label,key)
for index,name in spec['wear'].items():
 owner,x,y,z,yaw=spec['objects'][int(index)]
 obj=by_name['Accessory_'+index]
 assert obj.get_editor_property('is_editor_only_actor')==owner.startswith('Stroll')
 assert obj.static_mesh_component.get_editor_property('static_mesh').get_name()=='SM_'+name
 loc=obj.get_actor_location()
 assert math.dist((loc.x,loc.y,loc.z),(x*100,y*100,z*100))<.05
 assert abs(math.remainder(obj.get_actor_rotation().yaw-yaw,360))<.01
for record in spec['plantings']:
 index=record['slot']
 if index is None:continue
 name,x,y,z,yaw=spec['objects'][index]
 obj=by_name[name+'_'+str(index)]
 assert obj.static_mesh_component.get_editor_property('static_mesh').get_name()=='SM_'+name
 tags={str(tag) for tag in obj.get_editor_property('tags')}
 if record['source']=='Seoul':assert {'CityTree','MapoRow_'+str(record['row'])}<=tags
 else:assert 'EstimatedTree' in tags
 where=obj.get_actor_location()
 assert math.dist((where.x,where.y,where.z),(x*100,y*100,z*100))<.05
for group in ('MercureFolds','LotteSuites','CubeRetail','MercurePodium'):
 comp=by_name[group].static_mesh_component
 assert comp.get_material_index('M_ShopGlass')>=0
 assert comp.get_editor_property('static_mesh').get_name()=='SM_'+group
registration=0
for i,(name,*_) in enumerate(spec['objects']+[spec['reviewPlayer']]):
 if not name.startswith(('Car','Bus')):continue
 c=review[f'ReviewTraffic_{i}'].static_mesh_component
 slot=c.get_material_index('M_Plate20')
 assert slot>=0 and c.get_material(slot).get_name()=='M_Plate%02d'%registration
 registration+=1
assert registration==21
for key,x,y in [('Glow152',-13.147,13.19),('Glow148',-59.,8.28)]:
 hits=[a for a in actors if isinstance(a,ue.PointLight) and key in [str(t) for t in a.get_editor_property('tags')]]
 assert len(hits)==1,key
 p=hits[0].get_actor_location()
 assert math.dist((p.x,p.y),(x*100,y*100))<.1
 assert hits[0].get_component_by_class(ue.PointLightComponent).get_editor_property('mobility')==ue.ComponentMobility.MOVABLE
for g in ['H1Screen','Vega151','Nine152','Scarlet148']:
 c=by_name[g].static_mesh_component
 assert c.get_material_index('M_TrackAd0' if g=='Scarlet148' else 'M_NineAd0' if g=='Nine152' else 'M_Media0')>=0
for g in ['StationSignals','PlazaSignals']:
 c=by_name[g].static_mesh_component
 for light in ['LensGreen','LensRed','LensAmber']:assert c.get_material_index('M_'+light)>=0
for name in ['PassGreen','SlowGold','StopRed','LightOff']:
 assert els.load_asset('/Game/Seoul/Materials/M_'+name)
# Ensure the extra masks and channel hookups persisted after saving.
for name,d in spec['materials'].items():
 if 'surface' not in d and 'cutout' not in d and 'weather' not in d and 'cloth' not in d and name not in ('ArcadeType','Box25','Ceramic25','Lattice25','StreetGuide','Carry','HotelType','HotelBoard','Drapery','SuiteShade','Media0','Media1','Media2','NineAd0','NineAd1','NineAd2','TrackAd0','TrackAd1','TrackAd2','TrackPrint0','TrackPrint1','TrackPrint2','SportType','Print152','Letter152','CafePrint','Panel151','Print151','Zine151','Street153','Entrance153','Print153','Price','RetailPrint','RetailLetter','Wayboard','Mapo8','Wrap8','Soffit8'):continue
 asset=els.load_asset('/Game/Seoul/Materials/M_'+name)
 assert asset,name
 textures={t.get_name() for t in ue.MaterialEditingLibrary.get_used_textures(asset) if t}
 required={Path(d['tex']).stem} if d['tex'] else set()
 if 'surface' in d:
  for kind,fn in d['surface'].items():
   required.add(Path(fn).stem)
   texture=ue.EditorAssetLibrary.load_asset('/Game/Seoul/Textures/'+Path(fn).stem)
   assert texture and not texture.get_editor_property('srgb'),fn
   expected=ue.TextureCompressionSettings.TC_MASKS if kind=='packed' else ue.TextureCompressionSettings.TC_NORMALMAP
   assert texture.get_editor_property('compression_settings')==expected,fn
   if kind=='normal':assert texture.get_editor_property('flip_green_channel'),fn
 if 'weather' in d:
  required.update([Path(d['weather']['tex']).stem,d['pbr']+'_Rough',d['pbr']+'_nor_gl'])
 if 'cutout' in d:
  assert asset.get_editor_property('blend_mode')==ue.BlendMode.BLEND_MASKED
  assert asset.get_editor_property('two_sided')
  required.add(Path(d['cutout']).stem)
 if 'cloth' in d:required.add(Path(d['cloth']['mask']).stem)
 assert not required-textures,(name,required-textures)
glass=els.load_asset('/Game/Seoul/Materials/M_ShopGlass')
assert glass and glass.get_editor_property('two_sided')
assert glass.get_editor_property('blend_mode')==ue.BlendMode.BLEND_TRANSLUCENT
assert glass.get_editor_property('translucency_lighting_mode')==ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING
assert by_name['PalaceShop'].static_mesh_component.get_material_index('M_ShopGlass')>=0
for actor_name,sections in [('Frontage_299767126',['Print152','ShopGlass','Letter152']),('Frontage_299767125',['Letter152','ShopGlass','Rib152']),('Stage152',['Sole','LED','ShopTile']),('Ssaep25_Door',['Gilt','Roof25','ShopGlass','Box25']),('DonggyoStores_Mall',['ShopGlass','Box25']),('CrossStreet_Paint',['LaneYellow']),('ServicePoles_Post2',['Lattice25','Steel']),('Flagship151',['Letter151','Porcelain151','ShopGlass']),('FlagSalon',['Berry151','Hide151_0']),('FlagCourt',['Panel151','Zine151','ShopGlass']),('Shoopen',['ShopGlass','Entrance153']),('ElandPodium',['Glaze153','Street153','ShopGlass']),('MallLink',['Entrance153','ShopGlass','LED']),('ShoeDisplays',['Sole','Print153'])]:
 component=by_name[actor_name].static_mesh_component
 for label in sections:
  slot=component.get_material_index('M_'+label)
  assert slot>=0 and component.get_material(slot).get_name()=='M_'+label,(actor_name,label)
gear=els.load_asset('/Game/Seoul/Materials/M_CourierKit')
assert gear and any(t and t.get_name()=='courier' for t in ue.MaterialEditingLibrary.get_used_textures(gear))
ue.log('SEOUL_MAP_OK')
