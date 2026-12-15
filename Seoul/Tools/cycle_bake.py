"""Import original shared bicycle meshes into a clean target using SeoulEditor."""
from pathlib import Path
import unreal as ue,json
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
for key,hexcode in [('CycleMint','04c785'),('MangoBike','ff9f26')]:
 graph(key)
 base=node('VectorParameter',-1700,-95,parameter_name='Lacquer',default_value=rgb(hexcode))
 plug(base,'BASE_COLOR');plug(val(.26,-380,85),'ROUGHNESS');plug(val(.25,-380,230),'METALLIC')
 finish()
if not assets.does_asset_exist(out+'Textures/CycleLabel'):
 raise RuntimeError('Import Content/Seoul/Data/CycleLabel.png in the editor to /Game/Seoul/Textures before running this commandlet')
graph('CycleLabel')
word=sample('CycleLabel','COLOR',-180)
plug(word,'BASE_COLOR')
plug(custom(dict(C=word),'return C.rgb*.16;',3,-360,150),'EMISSIVE_COLOR')
plug(val(.39),'ROUGHNESS')
finish()
src=root/'Reference/Bikes'
for name in json.loads((src/'Engine.json').read_text())['groups']:
 path=out+'Meshes/SM_'+name
 if assets.does_asset_exist(path): raise RuntimeError('Asset already exists '+path)
 obj=ue.SeoulBakeLibrary.bake_group(str(src),name)
 if not obj:raise RuntimeError('Bake error '+name)
 store(obj)
 ue.log('BIKE_BUILT '+name+' '+str(obj.get_bounds().box_extent))
ue.log('BIKE_ASSETS_OK')
