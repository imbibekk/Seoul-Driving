"""Enable instancing on every material used by the three dock meshes."""
from pathlib import Path
import unreal as u,json
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
groups=json.loads((base/'Reference/Bikes/Engine.json').read_bytes())['groups']
for name in sorted({item[0] for group in ('CyclePark','CycleStand','CycleSign') for item in groups[group]}):
 mat=u.EditorAssetLibrary.load_asset('/Game/Seoul/Materials/M_'+name)
 if not mat.get_editor_property('used_with_instanced_static_meshes'):
  mat.set_editor_property('used_with_instanced_static_meshes',True)
  u.MaterialEditingLibrary.recompile_material(mat)
  assert u.EditorAssetLibrary.save_loaded_asset(mat,False)
u.log('BIKE_INSTANCES_OK')
