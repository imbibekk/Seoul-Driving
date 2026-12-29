"""Last UE Python bake. Reuse the established geographic & seasonal shader inputs."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
def read(name):return (root/'Tools'/name).read_text()
source=read('after_rain.py')
exec(source.split("graph('RainRoad')")[0])
def tex(t,kind='COLOR',key=None,y=1700):
 return node('TextureObjectParameter' if key else 'TextureObject',-3200,y,texture=assets.load_asset(out+'Textures/'+t),sampler_type=getattr(ue.MaterialSamplerType,'SAMPLERTYPE_'+kind),**({'parameter_name':key} if key else {}))
def vector(k,y):return node('VectorParameter',-2740,y,parameter_name=k,default_value=ue.LinearColor(0.,0.,0.,1.))
def light_vectors():
 return dict(SunDir=vector('SunDir',6100),SunGain=param('SunGain',-2100,6340),ShowTint=vector('ShowTint',6530),ShowPos=vector('ShowPos',6800))
def init():
 global loc,depth,enabled,energy,wet,film
 loc=args.get('Location') or node('WorldPosition',-3300,-1540,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
 depth=args.get('ViewDistance') or node('PixelDepth',-3280,-1220)
 enabled=node('ScalarParameter',-3400,-840,parameter_name='LightPass',default_value=1.)
 energy=custom(dict(World=loc,PlotOrigin=vector('PlotOrigin',-2000),Solar=vector('Solar',-1720),LightPass=enabled,DiffuseField=tex('Pavement_Masks','MASKS','DiffuseField',-2260),SunField=tex('Pavement_Masks','MASKS','SunField',-1960)),read('light_transfer.ush'),4,-1610,-1890)
 wet=args.get('Wet') or param('Wet',-3200,-500)
def rainfall():
 global film
 film=custom(dict(World=loc,Grain=tex('Pavement_Masks','MASKS',y=-90),Wet=wet,Rain=param('Rain',-3200,392),RangeCM=depth,ClockSec=node('Time',-3290,604)),read('light_rain.ush'),4,-2060,-1750)
def floorlight(surf,extra,kind,normal=None):
 params=dict(S=surf,E=energy,F=film,Gain=enabled,Frost=args.get('Frost') or param('Frost',-3200,820))
 mask='1.'
 if kind=='field':
  params.update(Cov=coverage,AtUV=args['Coord'])
  mask='saturate(1.-dot(Texture2DSampleLevel(Cov,CovSampler,AtUV,0.).rg,float2(1.,1.)))'
 damp=custom(params,'return Gain*F.x*(1.-saturate(Frost))*'+mask+';',1,-1240,1700)
 reflection=dict(GrainSample=film,World=loc,RangeCM=depth,ViewRay=node('CameraVectorWS',-2190,1830),LightPass=enabled,Wetness=damp,Dusk=param('Dusk',-2220,2110),Heights=tex('CitySilhouette','LINEAR_GRAYSCALE',y=2040))
 for i in range(16):
  k=('Glow' if i<8 else 'Hue')+str(i%8)
  reflection[k]=vector(k,2360+i*211)
 shine=custom(reflection,read('light_reflections.ush'),3,-970,2140)
 for i,(pin,dim,expression) in enumerate([
 ('BASE_COLOR',3,'S.rgb*(.615+.385*E.a)*(1.-.14*D)'),
 ('ROUGHNESS',1,'clamp(lerp(S.a,.077+.19*(1.-F.x),D)+Gain*F.y*.45,.052,.98)'),
 ('EMISSIVE_COLOR',3,'S.rgb*E.rgb+Reflection+LocalGlow'),
 ('AMBIENT_OCCLUSION',1,'.37+.63*E.a')]):
  plug(custom(dict(S=surf,E=energy,D=damp,F=film,Gain=enabled,Reflection=shine,LocalGlow=extra) if i==2 else dict(S=surf,E=energy,D=damp,F=film,Gain=enabled),'return '+expression+';',dim,-428,-982+i*288),pin)
 plug(val(.006),'METALLIC')
 if kind=='road':
  nm='Texture2DSample(Bump,BumpSampler,p/2.1).rg*2.-1.'
  bump=args['Grit']
 else:
  nm='UnpackNormalMap(Texture2DSample(Bump,BumpSampler,p*.25)).xy*.51*Gain'
  bump=tex(normal,'NORMAL',y=1290)
 plug(custom(dict(Pos=loc,Gain=enabled,D=damp,F=film,Bump=bump,W=wet),'''
 float2 p=Pos.xy*.01;
 float2 n='''+nm+''';
 n*=lerp(.79,.31,W)*(1.-D*.86);
 return normalize(float3(n+F.zw*.085*D,1.));''',3,-541,701),'NORMAL')
 finish()
roadCode=read('boulevard_material.py')
graph('Boulevard')
exec(roadCode[roadCode.index('args=dict('):roadCode.index('road=custom(')])
args.update(Frost=param('Frost',-1780,1390))
init();rainfall()
args.update(LightPass=enabled)
code=read('boulevard.ush').replace('return float4(colour,',read('light_weathering.ush')+'\n'+read('slush.ush')+'\nreturn float4(colour,')
road=custom(args,code,4,-1240,-875)
exec(roadCode[roadCode.index('glow=custom'):roadCode.index("plug(glow,")])
floorlight(road,glow,'road')
season=read('season_material.py')
# The street runtime binds M_PavementField. Preserve the other seasonal
# graph for older levels and bake transport into the material actually used.
season=season.replace("graph('SeasonField')","graph('PavementField')")
exec(season[season.index('groundText='):season.index('ground=custom(args')])
args.update(Sidewalks=tex('Pavement_Masks','MASKS','Sidewalks',y=2130),
            HasSidewalks=param('HasSidewalks',-1850,2390))
start=groundText.index('float3 lot=')
end=groundText.index('soil*=',start)
groundText=groundText[:start]+read('footway_ground.ush')+groundText[end:]
groundText=groundText.replace('float frostNoise=',read('light_footway.ush')+'\nfloat frostNoise=')
init();rainfall()
args.update(**light_vectors(),WorldPos=loc,Night=param('Dusk',-2160,7160),Heights=tex('CitySilhouette','LINEAR_GRAYSCALE',y=7500),FerryPos=vector('FerryPos',7780),RailPos=vector('RailPos',8040),OtherPos=vector('OtherPos',8250))
groundText=groundText.replace('return float4(lerp(soil',read('sky_river.ush')+'\nreturn float4(lerp(soil')
ground=custom(args,groundText,4,-952,-518)
exec(season[season.index('lights=custom'):season.index('plug(lights')])
floorlight(ground,lights,'field','square_concrete_pavers_nor_gl')
graph('CivicStone')
m.set_editor_property('two_sided',True)
args={}
init();rainfall()
stone=custom(dict(World=loc,RangeCM=depth,Paint=node('VertexColor',-2170,-334),Film=film,Wet=wet,LightPass=enabled,Stone=tex('granite_tile_Diffuse')),read('light_stone.ush'),4,-1030,-614)
floorlight(stone,val(.0),'stone','granite_tile_nor_gl')
graph('SeoulFront')
fac=read('facade_material.py')
exec(fac[fac.index("args=dict("):fac.index("skin=custom(")])
init()
args.update(Wet=wet,LightPass=enabled,**light_vectors(),UseTime=param('UseTime',-2730,7220),Demand=param('Demand',-2730,7470))
skin=custom(args,read('facade.ush').replace('float3 base=wall;',read('light_wall.ush')+'\nfloat3 base=wall;'),4,-1430,-611)
for i,(pin,code) in enumerate([('BASE_COLOR','S.rgb*(1.-.87*S.a)*(.80+.2*E.a)'),('EMISSIVE_COLOR','S.rgb*(lerp(.046,.81,S.a)+E.rgb*.66*(1.-S.a))'),('ROUGHNESS','lerp(.756-.177*W*Gain,.158-.044*W*Gain,S.a)'),('METALLIC','lerp(.056,.35,S.a)'),('AMBIENT_OCCLUSION','.64+.36*E.a')]):
 plug(custom(dict(S=skin,E=energy,W=wet,Gain=enabled),'return '+code+';',3 if i<2 else 1,-736,-970+i*265),pin)
plug(custom(dict(S=skin,Grid=args['Grid'],Code=args['Code'],SizeM=args['ScaleM'],Gain=enabled,RockN=tex('concrete_wall_006_nor_gl','NORMAL',y=2200),ClayN=tex('brick_wall_001_nor_gl','NORMAL',y=2570)),'''
float2 metres=float2(Grid.x,-Grid.y)*max(SizeM,.25);
float2 offset=frac(round(Code.x)*float2(.18347,.736811));
float2 cn=UnpackNormalMap(Texture2DSample(RockN,RockNSampler,metres*float2(.23,.243)+offset)).xy;
float2 bn=UnpackNormalMap(Texture2DSample(ClayN,ClayNSampler,metres*float2(.822,-.84)+offset)).xy;
float2 n=fmod(floor((Code.y+.5)/8.),2.)>.5?bn:cn;
// The rough mineral face and the sealed glass have different normals.
float2 pane=frac(float2(Grid.x,-Grid.y));
float2 warp=(pane-.5)*.014*float2(.31+.69*offset.x,.41+.59*offset.y);
return normalize(float3(lerp(n*.65,warp,saturate(S.a))*Gain,1.));
''',3,-713,570),'NORMAL')
finish()
ue.log('LIGHT_MATERIALS_OK')
