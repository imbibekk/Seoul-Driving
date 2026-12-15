"""Unreal commandlet for the procedural small fleet."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
for key,hexcode,metal,rough in [('Coat','7890ac',.48,.19),('Glass','142131',.53,.104),('Alloy','c7ced4',.74,.226),('Tyre','1c1e21',.025,.64),('Steel','383c43',.49,.31),('Panel','e2e4de',.19,.37)]:
 graph('Fleet'+key)
 base=node('VectorParameter',-1700,-95,parameter_name='Lacquer',default_value=rgb(hexcode))
 plug(base,'BASE_COLOR')
 plug(val(rough,-380,85),'ROUGHNESS');plug(val(metal,-380,230),'METALLIC')
 if key in ['Coat','Glass']:
  # A faint skyline in the clearcoat backs up the native screen-space reflection.
  r=node('ReflectionVectorWS',-1750,175)
  n=node('PixelNormalWS',-1750,352)
  eye=node('CameraVectorWS',-1750,526)
  dim=param('Dusk',-1750,646)
  code="""
  float u=atan2(R.y,R.x)*6.3662;
  float id=floor(u);
  float e=.04+.31*frac(sin(id*42.72)*147.93);
  float strip=smoothstep(e-.012,e+.012,R.z);
  float fres=pow(saturate(1.-dot(N,V)),3.);
  float windows=smoothstep(.15,.27,frac(u*7.))*smoothstep(.20,.45,frac(R.z*41.));
  float3 sky=lerp(float3(.41,.50,.61),float3(.081,.166,.247),saturate(R.z*1.64));
  float3 ground=float3(.042,.043,.046)*saturate(-R.z+.17);
  float3 city=float3(.061,.08,.104)*(.59+.41*windows);
  float3 tone=lerp(lerp(ground,city,smoothstep(-.06,.02,R.z)),sky,strip);
  return tone*(1.-D*.82)*(.098+.49*fres)*STRENGTH;
 """
  plug(custom(dict(R=r,N=n,V=eye,D=dim),code.replace('STRENGTH','1.12' if key=='Glass' else '.49'),3,-720,360),'EMISSIVE_COLOR')
 finish()
texture('FleetLettering.png')
graph('FleetLettering')
plug(sample('FleetLettering','COLOR',-180),'BASE_COLOR')
plug(val(.31),'ROUGHNESS')
finish()
src=root/'Reference/Fleet'
for name in json.loads((src/'Engine.json').read_text())['groups']:
 path=out+'Meshes/SM_'+name
 if assets.does_asset_exist(path): raise RuntimeError('Asset already exists in this project '+path)
 obj=ue.SeoulBakeLibrary.bake_group(str(src),name)
 if not obj:raise RuntimeError('Bake error '+name)
 store(obj)
 ue.log('FLEET_BUILT '+name+' '+str(obj.get_bounds().box_extent))
ue.log('FLEET_ASSETS_OK')
