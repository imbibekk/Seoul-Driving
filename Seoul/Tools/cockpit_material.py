"""Bake the driver interior, including slots for runtime display textures."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
for name,colour,rough,metal,lit in [
 ('Leather','29282b',.62,0,.043),('Trim','504e4c',.34,.32,.056),
 ('Steel','c0c7c9',.27,.80,.115),('Black','101317',.40,.14,.012),
 ('Accent','61efff',.27,.16,1.5),('Thread','b9ada3',.73,0,.20),('Hood','536065',.19,.44,.079)]:
 graph('Dash'+name)
 m.set_editor_property('two_sided',True)
 tone=node('VectorParameter',-1240,-150,parameter_name='Tone',default_value=rgb(colour))
 if name=='Leather':
  grain=custom(dict(Coord=node('TextureCoordinate',-1530,180)),'''
   float2 uv=Coord*127.;
   float3 f=frac(float3(floor(uv).xyx)*.1031);
   f+=dot(f,f.yzx+33.33);
   return 1.+(frac((f.x+f.y)*f.z)-.5)*.32*saturate(2.-length(fwidth(uv)));
  ''',1,-1117,180)
  tone=mul(tone,grain,-609,30)
 plug(tone,'BASE_COLOR')
 plug(val(rough),'ROUGHNESS');plug(val(metal,-495,513),'METALLIC')
 plug(mul(tone,val(lit,-533,-434),-227,-195),'EMISSIVE_COLOR')
 finish()
for name in ('Mirror','Wing','Map','Cluster'):
 graph('Dash'+name)
 m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
 tap=node('TextureSampleParameter2D',-875,-250,parameter_name='Feed',texture=assets.load_asset(out+'Textures/Canopy'),sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
 if name in ('Mirror','Wing'):
  code='return float2(.81-.62*UV.x,.247+.395*UV.y);' if name=='Mirror' else 'return float2(.996-.32*UV.x,.29+.401*UV.y);'
  uv=custom(dict(UV=node('TextureCoordinate',-1520,-329)),code,2,-1283,-271)
  join(uv,tap,'UVs')
 plug(mul(tap,node('ScalarParameter',-825,89,parameter_name='Gain',default_value=1.),-255,-224),'EMISSIVE_COLOR')
 finish()
graph('DashRain')
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided',True)
m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
args=dict(UV=node('TextureCoordinate',-1537,-495))
for i,k in enumerate(['Seconds','Stroke','Rest','Storm']):args[k]=param(k,-1555,i*174-221)
beads=custom(args,(root/'Tools/glass.ush').read_text(),4,-955,-196)
plug(channel(beads,'rgb',-572,-120),'EMISSIVE_COLOR')
plug(channel(beads,'a',-522,69),'OPACITY')
finish()
for key in json.loads((root/'Reference/Cockpit/Engine.json').read_text())['groups']:
 if not assets.does_asset_exist(out+'Meshes/SM_'+key):
  a=ue.SeoulBakeLibrary.bake_group(str(root/'Reference/Cockpit'),key);assert a;store(a)
ue.log('CABIN_BAKE_OK')
