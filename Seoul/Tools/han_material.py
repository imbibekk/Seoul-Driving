"""Run from UE 5.7 after after_rain.py. All materials use the city's Dusk parameter."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('Paving')
coverage=node('TextureObjectParameter',-1850,0,texture=assets.load_asset(out+'Textures/Pavement_Masks'),parameter_name='Coverage',sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
args=dict(Coord=node('TextureCoordinate',-1850,-620),EyeDir=node('CameraVectorWS',-1850,-410),ViewDistance=node('PixelDepth',-1850,-240),PhaseTime=node('Time',-1850,-120),Coverage=coverage,Wet=param('Wet',-1300,-530))
for i,(n,t) in enumerate([('Pavers','square_concrete_pavers_Diffuse'),('Lawn','grass_ground_albedo'),('Stone','concrete_wall_006_diff'),('RoadTex','asphalt_02_diff')]):args[n]=node('TextureObject',-1850,222*(i+1),texture=assets.load_asset(out+'Textures/'+t))
ground=custom(args,(root/'Tools/ground.ush').read_text().replace('lerp(.78,.247,cover.g)','lerp(lerp(.78,lerp(.28,.78,plants),Wet),.247,cover.g)').replace('lerp(soil,river','lerp(soil*(1.-Wet*.17),river'),4,-952,-518)
plug(channel(ground,'rgb',-494,-364),'BASE_COLOR');plug(channel(ground,'a',-418,34),'ROUGHNESS');plug(val(.035),'METALLIC')
g=custom(dict(Coverage=coverage,Coord=args['Coord'],ViewDistance=args['ViewDistance'],Sky=param('Dusk',-1424,761)),(root/'Tools/distant_lamps.ush').read_text(),3,-604,282)
args2=dict(Coord=args['Coord'],Coverage=coverage,Location=node('WorldPosition',-2170,1150,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),PhaseTime=args['PhaseTime'],Wind=node('TextureObject',-2220,1390,texture=assets.load_asset(out+'Textures/asphalt_02_nor_gl'),sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_NORMAL),ViewDistance=args['ViewDistance'])
ripples=custom(args2,(root/'Tools/han_surface.ush').read_text(),3,-1270,1120)
plug(ripples,'NORMAL')
shine=custom(dict(Waves=ripples,EyeDir=args['EyeDir'],Sky=param('Dusk',-1121,1573),Coord=args['Coord'],Coverage=coverage),"""
float water=Texture2DSampleLevel(Coverage,CoverageSampler,Coord,0).g;
float3 r=reflect(-EyeDir,Waves);
float3 sun=normalize(float3(.574,.819,.404-.313*Sky));
float flash=saturate(dot(sun,r));
float fres=pow(1.-saturate(dot(Waves,EyeDir)),4.);
float3 haze=lerp(float3(.119,.171,.245),float3(.019,.043,.092),Sky);
float3 skyLight=lerp(float3(.028,.058,.079),haze,saturate(fres+.35));
float3 light=lerp(float3(1.,.763,.46),float3(.48,.73,1.),Sky);
return water*(skyLight*(1.-.7*Sky)+light*(2.6*pow(flash,960.)+.135*pow(flash,21.))*(.35+fres));
""",3,-623,1091)
plug(calc('Add',shine,g,-274,510),'EMISSIVE_COLOR')
finish()
graph('Wake')
m.set_editor_property('two_sided',True)
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
foam=custom(dict(Coord=node('TextureCoordinate',-1811,0),PhaseTime=node('Time',-1811,270),Stone=node('TextureObject',-1811,493,texture=assets.load_asset(out+'Textures/concrete_wall_006_diff')),Sky=param('Dusk',-1811,762)),'''
float t=saturate(Coord.y),x=abs(Coord.x*2.-1.);
float2 uv=Coord*float2(1.25,9.);
float2 warp=frac(floor(uv*float2(35.,21.))*.2137);
float speckle=frac((warp.x+warp.y)*(warp.y+.74)*178.24);
float a0=sin(Coord.y*92.-PhaseTime*3.8+2.1*cos(Coord.x*6.2+PhaseTime*4.1));
x+=.165*a0+.19*sin(Coord.y*239.+Coord.x*21.2+PhaseTime*7.5)+speckle*.117;

float bubble=Texture2DSample(Stone,StoneSampler,uv*.6-PhaseTime*.058).g;
float chop=Texture2DSample(Stone,StoneSampler,uv*float2(2.9,1.37)+PhaseTime*.17).r;
float froth=saturate((bubble*1.6+chop-.64)*3.5+.53*speckle+.27*a0);
float a=saturate((1.-x*x)*1.72+froth-.97)*(.52+.48*froth)*(1.-t);
return float4(lerp(float3(2.52,3.45,4.1),float3(.55,1.1,1.52),Sky)*(.45+.85*froth),a);
''',4,-944,118)
plug(channel(foam,'rgb',-464,12),'EMISSIVE_COLOR')
plug(channel(foam,'a',-464,293),'OPACITY')
finish()
ue.log('HAN_MAT_OK')
