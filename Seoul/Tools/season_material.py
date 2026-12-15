"""Run in Unreal Editor Python after the base city and boulevard material bakes."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
source=(root/'Tools/after_rain.py').read_text()
exec(source.split("graph('RainRoad')")[0])
def world(x,y):return node('WorldPosition',x,y,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
def vector(key,y,col):return node('VectorParameter',-1850,y,parameter_name=key,default_value=rgb(col))
def instanced():m.set_editor_property('used_with_instanced_static_meshes',True)
graph('Annual');instanced()
m.set_editor_property('two_sided',True)
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
m.set_editor_property('opacity_mask_clip_value',.36)
args=dict(C=sample('Canopy','COLOR',-860),Cut=sample('Canopy_Masks','MASKS',-558),P=world(-2010,-240),UV=node('TextureCoordinate',-2050,3),Rand=node('PerInstanceRandom',-2050,149),AutumnTint=vector('AutumnTint',320,'ed9d27'),FlowerTint=vector('FlowerTint',553,'ffccdb'))
for i,k in enumerate(['Gold','Age','Flower','Pine','Frost','Cover','Value']):
 args[k]=node('ScalarParameter',-1840,800+143*i,parameter_name=k,default_value=1. if k in ('Age','Value','Cover') else 0.)
effect=custom(args,(root/'Tools/annual.ush').read_text(),4,-1064,-770)
base=channel(effect,'rgb',-667,-383)
plug(base,'BASE_COLOR')
plug(channel(effect,'a',-498,155),'OPACITY_MASK')
plug(val(.64),'ROUGHNESS')
plug(mul(base,val(.146,-868,-70),-521,-115),'EMISSIVE_COLOR')
move=custom(dict(P=args['P'],UV=args['UV'],TimeS=node('Time',-1550,2030),Wind=vector('Wind',1998,'000000')),'''
float f=1.-frac(UV.y*4.);
float a=sin(dot(P,float3(.0021,-.0031,.0014))+TimeS*2.26);
float b=sin(dot(P,float3(.019,.008,-.015))+TimeS*5.72);
return f*f*(float3(2.3,-1.4,.68)*a+float3(.53,.72,.61)*b+(Wind.rgb*.47)*(a*.69+b*.31));
''',3,-840,1214)
plug(move,'WORLD_POSITION_OFFSET')
finish()
if not assets.does_asset_exist(out+'Meshes/SM_RedPine'):
 mesh=ue.SeoulBakeLibrary.bake_group(str(root/'Reference/Seasons'),'RedPine')
 assert mesh
 store(mesh)
for k in ['HillPine','HillOak','Basin']:
 graph(k)
 args=dict(Coord=node('TextureCoordinate',-1500,-777),NoiseTex=node('TextureObject',-1500,-188,texture=assets.load_asset(out+'Textures/concrete_wall_006_diff')),Frost=param('Frost',-1600,244),Gold=param('Gold',-1600,407),Bare=param('Bare',-1600,610))
 if k=='Basin':
  args['Climate']=node('VertexColor',-1500,-405)
  code=(root/'Tools/basin.ush').read_text().replace('return lerp(canopy','canopy=lerp(canopy,float3(.237,.11,.027),Gold*.71);canopy=lerp(canopy,float3(.107,.084,.06),Bare);canopy=lerp(canopy,float3(.57,.64,.73),Frost*.82);return lerp(canopy')
 else:
  instanced();args['Seed']=node('PerInstanceRandom',-1520,-470)
  code=(root/'Tools/crown.ush').read_text().replace('float light=', '''
tone=lerp(tone,lerp(float3(.119,.031,.008),float3(.617,.296,.037),Seed),Gold*(1.-PINE));
tone=lerp(tone,float3(.092,.065,.041),Bare*(1.-PINE));
tone=lerp(tone,float3(.573,.622,.736),Frost*saturate(.37+Coord.y*.75));
float light=''').replace('PINE','1.' if k=='HillPine' else '0.')
 plug(custom(args,code,3,-811,-530),'BASE_COLOR');plug(val(.93),'ROUGHNESS');finish()
graph('RoofSkin')
roof=custom(dict(Coord=node('TextureCoordinate',-1340,-390),Tint=node('VertexColor',-1340,-180),Frost=param('Frost',-1470,374),Stone=node('TextureObject',-1590,50,texture=assets.load_asset(out+'Textures/concrete_wall_006_diff'))),'''
float3 c=Texture2DSample(Stone,StoneSampler,Coord*.2).rgb;
return lerp((c*.82+.18)*Tint.rgb,float3(.78,.84,.941)*(.73+.48*c.r),saturate(Frost*1.27));
''',3,-715,-139)
plug(roof,'BASE_COLOR');plug(val(.71),'ROUGHNESS');plug(val(.035,-422,815),'METALLIC');finish()
groundText=(root/'Tools/ground.ush').read_text().replace('float2 rippleUV=', '''
float frostNoise=saturate((clump+detail+stone.g)*.84+surface.b);
soil=lerp(soil,float3(.28,.141,.032),Gold*.54*plants);
soil=lerp(soil,float3(.095,.069,.045),Bare*.59*plants);
float packing=smoothstep(.37,1.42,dr)*(.4+.60*frostNoise);
float glaze=saturate(Frost*(.42+1.36*packing+.49*frostNoise))*smoothstep(.03,.39,dw);
soil=lerp(soil,float3(.742,.833,.939)*(.63+.41*frostNoise),glaze);
float2 rippleUV=''').replace('lerp(.78,.247,cover.g)','lerp(lerp(lerp(.78,lerp(.28,.78,plants),Wet),.87,glaze),.247,cover.g)').replace('lerp(soil,river','lerp(soil*(1.-Wet*.17),river')
graph('SeasonField')
exec(source[source.index("coverage=node("):source.index("ground=custom(")])
args.update(Frost=param('Frost',-1707,1280),Gold=param('Gold',-1707,1410),Bare=param('Bare',-1707,1551))
ground=custom(args,groundText,4,-952,-518)
plug(channel(ground,'rgb',-494,-364),'BASE_COLOR')
plug(channel(ground,'a',-418,34),'ROUGHNESS')
plug(val(.035),'METALLIC')
lights=custom(dict(MapTex=coverage,AtUV=node('TextureCoordinate',-1600,1660),RangeCM=node('PixelDepth',-1600,1900),Sky=param('Dusk',-1610,2170)),(root/'Tools/distant_lamps.ush').read_text().replace('Coverage','MapTex').replace('Coord','AtUV').replace('ViewDistance','RangeCM'),3,-674,490)
plug(lights,'EMISSIVE_COLOR')
finish()
roadCode=(root/'Tools/boulevard_material.py').read_text()
exec(roadCode[roadCode.index("graph('Boulevard')"):roadCode.index('road=custom(')])
args.update(Frost=param('Frost',-1780,1390))
code=(root/'Tools/boulevard.ush').read_text().replace('return float4(colour,',(root/'Tools/slush.ush').read_text()+'\nreturn float4(colour,')
road=custom(args,code,4,-923,-438)
exec(roadCode[roadCode.index("plug(channel(road,'rgb'"):roadCode.index("graph('Wayfinding')")])
ue.log('SEASON_BAKE_OK')
