"""Run in a clean target with the three-level SeoulBakeLibrary installed."""
from pathlib import Path
import unreal as u
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Reference/Metro/Woodland'
assets=u.EditorAssetLibrary
for kind in ('Oak','Pine'):
 for suffix in ('A','B'):
  name='Wild'+kind+suffix
  if assets.does_asset_exist("/Game/Seoul/Meshes/SM_"+name):continue
  m=u.SeoulBakeLibrary.bake_group(str(folder),name)
  assert m
  slots=[v.material_interface.get_name() for v in m.get_editor_property('static_materials')]
  assert slots==['M_Bark','M_Annual','M_Hill'+kind],slots
  assert assets.save_loaded_asset(m,False)
  u.log('GROVE_ASSET '+name+' '+str(slots))
u.log('GROVES_OK')
if not assets.does_asset_exist('/Game/Seoul/Meshes/SM_Underwood'):
 m=u.SeoulBakeLibrary.bake_group(str(folder),'Underwood')
 assert m and assets.save_loaded_asset(m,False)
