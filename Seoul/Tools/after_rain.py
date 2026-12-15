"""Run with Unreal Editor. Build city-only material graphs with a shared Dusk control."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/bake.py').read_text().split('def spawn(')[0])
def graph(key):
 global m
 name='M_'+key;path=out+'Materials/'+name
 m=assets.load_asset(path) if assets.does_asset_exist(path) else factory.create_asset(name,out+'Materials',ue.Material,ue.MaterialFactoryNew())
 edit.delete_all_material_expressions(m)
def node(cl,x,y,**props):
 a=edit.create_material_expression(m,getattr(ue,'MaterialExpression'+cl),x,y)
 for n,v in props.items():a.set_editor_property(n,v)
 return a
def join(a,b,pin):assert edit.connect_material_expressions(a,'',b,pin),pin
def plug(a,n):assert edit.connect_material_property(a,'',getattr(ue.MaterialProperty,'MP_'+n)),n
def val(r,x=-380,y=680):return node('Constant',x,y,r=r)
def param(name,x,y):return node('ScalarParameter',x,y,parameter_name=name,default_value=0.)
def calc(op,a,b,x,y):
 v=node(op,x,y);join(a,v,'A');join(b,v,'B');return v
def mul(a,b,x,y):return calc('Multiply',a,b,x,y)
def lerp(a,b,t,x,y):
 l=calc('LinearInterpolate',a,b,x,y);join(t,l,'Alpha');return l
def channel(v,s,x,y):
 o=node('ComponentMask',x,y,**{k:k in s for k in 'rgba'});join(v,o,'');return o
def custom(args,code,dim,x,y):
 pins=[]
 for n in args:
  v=ue.CustomInput();v.set_editor_property('input_name',n);pins.append(v)
 e=node('Custom',x,y,code=code,inputs=pins,output_type=getattr(ue.CustomMaterialOutputType,'CMOT_FLOAT'+str(dim)))
 for k,v in args.items():join(v,e,k)
 return e
def finish():
 edit.recompile_material(m);store(m)
def sample(k,kind,y):
 return node('TextureSample',-1750,y,texture=assets.load_asset(out+'Textures/'+k),sampler_type=getattr(ue.MaterialSamplerType,'SAMPLERTYPE_'+kind))
graph('RainRoad')
rain=param('Wet',-920,1010)
rock=sample('asphalt_02_diff','COLOR',-590)
rough=sample('asphalt_02_Rough','MASKS',-245)
normal=sample('asphalt_02_nor_gl','NORMAL',150)
wet=sample('Pavement_Masks','MASKS',570)
world=node('WorldPosition',-2740,641,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
uv=channel(world,'rg',-2480,531)
join(mul(uv,val(1/1920.,-2450,760),-2180,573),wet,'')
dry=mul(rock,node('Constant3Vector',-1400,-725,constant=rgb('969da4')),-1090,-615)
damp=mul(channel(wet,'b',-1340,725),val(.74,-1100,-315),-801,-370)
plug(mul(dry,lerp(val(1.,-740,-172),damp,rain,-582,-300),-291,-527),'BASE_COLOR')
mult=lerp(val(.7847,-1030,-77),mul(channel(wet,'r',-1315,385),val(.574,-1065,122),-805,55),rain,-529,13)
plug(mul(mult,channel(rough,'r',-1330,-207),-272,12),'ROUGHNESS')
flat=node('Constant3Vector',-556,381,constant=ue.LinearColor(0.,0.,1.,1.))
amount=lerp(val(1.,-1162,650),mul(channel(wet,'g',-1379,572),val(.58,-1043,840),-872,721),rain,-591,641)
plug(lerp(flat,normal,amount,-266,372),'NORMAL')
plug(val(.035),'METALLIC')
roadGlow=custom(dict(Coord=node('TextureCoordinate',-1014,1380),DepthMetres=node('PixelDepth',-1066,1600),Sky=param('Dusk',-1028,1794)),'''
 float travel=Coord.x*4.;
 float pulse=pow(.5+.5*cos(travel*.177),5.);
 float haze=smoothstep(9800.,47000.,DepthMetres);
 return Sky*float3(1.,.638,.31)*(.006+haze*(.092+.12*pulse));
''',3,-588,1390)
plug(roadGlow,'EMISSIVE_COLOR')
finish()
for style in ('Villa','Business'):
 graph('City'+style)
 sheet=node('TextureObject',-1550,18,texture=assets.load_asset(out+'Textures/'+style))
 args={'Coord':node('TextureCoordinate',-1550,-715),'Tint':node('VertexColor',-1550,-486),'EyeDir':node('CameraVectorWS',-1550,-210),'Sheet':sheet}
 code=(root/'Tools/wall.ush').read_text().replace('OFFICE',str(int(style=='Business'))+'.0')
 base=custom(args,code,4,-1060,-705)
 col=channel(base,'rgb',-731,-737);gloss=channel(base,'a',-725,-542)
 plug(col,'BASE_COLOR');plug(gloss,'ROUGHNESS')
 plug(val(.26 if style=='Business' else .08),'METALLIC')
 glow=custom(dict(Coord=args['Coord'],Tint=args['Tint'],Surface=base,Dusk=param('Dusk',-1119,220)),(root/'Tools/lit_rooms.ush').read_text().replace('OFFICE',str(int(style=='Business'))+'.0'),3,-555,-244)
 plug(glow,'EMISSIVE_COLOR')
 finish()
graph('StreetLED')
plug(node('Constant3Vector',-632,-321,constant=ue.LinearColor(.82,.87,.94,1.)),'BASE_COLOR')
power=lerp(val(.64,-853,19),val(17.,-841,170),param('Dusk',-850,351),-549,152)
plug(mul(power,node('Constant3Vector',-524,-126,constant=ue.LinearColor(1.,.838,.61,1.)),-278,101),'EMISSIVE_COLOR')
plug(val(.24),'ROUGHNESS')
finish()
ue.log('AFTER_RAIN_OK')
# Only the landmark meshes use this relative height and site encoding.
graph('Floodlit')
m.set_editor_property('two_sided',True)
pigment=node('VertexColor',-1043,-182)
plug(pigment,'BASE_COLOR')
glow=custom(dict(Shade=pigment,SourceNormal=node('PixelNormalWS',-1100,-755),Local=node('TextureCoordinate',-1057,-488),Sky=param('Dusk',-1094,95)),(root/'Tools/flood.ush').read_text(),3,-531,-309)
plug(glow,'EMISSIVE_COLOR');plug(val(.49),'ROUGHNESS')
finish()
graph('BeaconGlass')
m.set_editor_property('two_sided',True)
args={'Pos':node('TextureCoordinate',-1370,-550),'BaseTint':node('VertexColor',-1370,-310),'Sight':node('CameraVectorWS',-1370,-120),'Facing':node('PixelNormalWS',-1370,66)}
glass=custom(args,(root/'Tools/tower.ush').read_text(),3,-843,-553)
plug(glass,'BASE_COLOR');plug(val(.177),'ROUGHNESS');plug(val(.48,-240,840),'METALLIC')
plug(custom(dict(Pos=args['Pos'],BaseTint=args['BaseTint'],Surface=glass,Sky=param('Dusk',-1040,283)),(root/'Tools/beacon.ush').read_text(),3,-437,-320),'EMISSIVE_COLOR')
finish()
graph('Paving')
coverage=node('TextureObjectParameter',-1850,0,texture=assets.load_asset(out+'Textures/Pavement_Masks'),parameter_name='Coverage',sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
args=dict(Coord=node('TextureCoordinate',-1850,-620),EyeDir=node('CameraVectorWS',-1850,-410),ViewDistance=node('PixelDepth',-1850,-240),PhaseTime=node('Time',-1850,-120),Coverage=coverage,Wet=param('Wet',-1300,-530))
for i,(n,t) in enumerate([('Pavers','square_concrete_pavers_Diffuse'),('Lawn','grass_ground_albedo'),('Stone','concrete_wall_006_diff'),('RoadTex','asphalt_02_diff')]):args[n]=node('TextureObject',-1850,222*(i+1),texture=assets.load_asset(out+'Textures/'+t))
ground=custom(args,(root/'Tools/ground.ush').read_text().replace('lerp(.78,.247,cover.g)','lerp(lerp(.78,lerp(.28,.78,plants),Wet),.247,cover.g)').replace('lerp(soil,river','lerp(soil*(1.-Wet*.17),river'),4,-952,-518)
plug(channel(ground,'rgb',-494,-364),'BASE_COLOR');plug(channel(ground,'a',-418,34),'ROUGHNESS');plug(val(.035),'METALLIC')
g=custom(dict(Coverage=coverage,Coord=args['Coord'],ViewDistance=args['ViewDistance'],Sky=param('Dusk',-1424,761)),(root/'Tools/distant_lamps.ush').read_text(),3,-604,282)
plug(g,'EMISSIVE_COLOR')
finish()
ue.log('NIGHT_SCENE_OK')
