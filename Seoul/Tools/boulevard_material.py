"""Run from UE 5.7 after after_rain.py. All materials use the city's Dusk parameter."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('Boulevard')
for name in ['Boulevard','Boulevard_Masks','Channel','Channel_Masks','FiveKmh_Masks']:texture(name+'.png')
args=dict(Location=node('WorldPosition',-2490,-985,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),ViewDistance=node('PixelDepth',-2490,-730),Wet=param('Wet',-2490,-497),Flags=node('VertexColor',-2490,-190))
for n,k in enumerate(['Coord','Design','Run','Record']):args[k]=node('TextureCoordinate',-2381,97+181*n,coordinate_index=n)
for i,(k,t) in enumerate([('Mix','Boulevard'),('Grit','Boulevard_Masks'),('Old','asphalt_02_diff'),('Pools','Pavement_Masks'),('Drain','Channel'),('DrainPacked','Channel_Masks'),('Marks','FiveKmh_Masks')]):
 args[k]=node('TextureObject',-2030,290*i-1010,texture=assets.load_asset(out+'Textures/'+t),sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS if t.endswith('_Masks') else ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
road=custom(args,(root/'Tools/boulevard.ush').read_text(),4,-923,-438)
plug(channel(road,'rgb',-412,-344),'BASE_COLOR')
plug(channel(road,'a',-410,-41),'ROUGHNESS')
plug(val(.032),'METALLIC')
normal=custom({k:args[k] for k in ('Location','Pools','Grit','Wet')},'''
float2 p=Location.xy*.01;
float2 n=Texture2DSample(Grit,GritSampler,p/2.1).rg*2.-1.;
float w=Texture2DSample(Pools,PoolsSampler,p/19.2).g;
n*=lerp(.79,.1+.36*w,Wet);
return normalize(float3(n,1.));
''',3,-955,298)
plug(normal,'NORMAL')
glow=custom(dict(Coord=args['Coord'],ViewDistance=args['ViewDistance'],Sky=param('Dusk',-1630,1370),Pigment=road),'''
float haze=smoothstep(8800.,49000.,ViewDistance);
float pulse=pow(.5+.5*cos(Coord.x*.177),5.);
return Sky*(float3(1.,.638,.31)*(.005+haze*(.091+.12*pulse))+Pigment.rgb*.061);
''',3,-667,719)
plug(glow,'EMISSIVE_COLOR')
finish()
ue.log('BOULEVARD_MATERIAL_OK')
graph('Wayfinding')
for resource in ['Wayfinding','FiveKmh_Masks','Channel','Channel_Masks','Boulevard','Boulevard_Masks']:
 tex=texture(resource+'.png');tex.set_editor_property('never_stream',True);store(tex)
letters=sample('Wayfinding','COLOR',-314)
plug(letters,'BASE_COLOR')
plug(mul(letters,lerp(val(.271,-1060,201),val(.789,-1060,373),param('Dusk',-1397,523),-770,443),-385,214),'EMISSIVE_COLOR')
plug(val(.45),'ROUGHNESS')
finish()
ue.log('WAYFINDING_OK')
