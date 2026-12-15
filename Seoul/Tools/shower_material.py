"""Wet fabric, clear vinyl, rain, snow and expanding impact rings."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
for name in ['Canopy','Vinyl']:
 graph(name);m.set_editor_property('two_sided',True)
 if name=='Vinyl':
  m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
  m.set_editor_property('translucency_lighting_mode',ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
  plug(lerp(val(.285,-1000,-190),val(.727,-1000,-12),node('Fresnel',-1105,40),-566,97),'OPACITY')
 color=node('VectorParameter',-1570,-400,parameter_name='Shell',default_value=ue.LinearColor(.595,.706,.785,1))
 plug(color,'BASE_COLOR')
 plug(val(.169 if name=='Vinyl' else .367,-520,383),'ROUGHNESS')
 plug(val(.13,-520,547),'METALLIC');finish()
graph('Showers')
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided',True)
m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
uv=node('TextureCoordinate',-1674,-412)
col=node('VertexColor',-1674,-95)
opacity=custom(dict(U=uv,K=col),"""
float2 p=U*2.-1.;
float d=length(p);
float streak=(1.-smoothstep(.04,.95,abs(p.x)))*(.35+.65*U.y)*(1.-smoothstep(.72,1.,abs(p.y)));
float flake=1.-smoothstep(.18,.97,d);
float ring=(1.-smoothstep(.0,.17,abs(d-.76)))*.8+(1.-smoothstep(.0,.07,abs(d-.48)))*.23;
return K.r*(K.b>.5?ring:K.g>.5?flake:streak);
""",1,-787,-238)
plug(opacity,'OPACITY')
plug(custom(dict(K=col,D=param('Dusk',-1420,422)),'return lerp(float3(.53,.67,.85),float3(.91,.948,1.),K.g)*lerp(1.34,.58,D);',3,-679,233),'EMISSIVE_COLOR')
finish()
if not assets.does_asset_exist(out+'Meshes/SM_Umbrella'):
 obj=ue.SeoulBakeLibrary.bake_group(str(root/'Reference/Weather'),'Umbrella')
 if not obj:raise RuntimeError('Canopy import')
 store(obj)
ue.log('SHOWERS_ASSETS_OK')
