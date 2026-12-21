"""Run in the Unreal Editor Python commandlet after pilot_canopy.py."""
import json
from pathlib import Path
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Reference/Avenue'
assets=u.EditorAssetLibrary
parts=json.loads((folder/'Engine.json').read_text())['groups']
assert len(parts)==21
for name,groups in sorted(parts.items()):
    assert name.startswith('Avenue')
    asset='/Game/Seoul/Meshes/SM_'+name
    if not assets.does_asset_exist(asset):
        mesh=u.SeoulBakeLibrary.bake_group(str(folder),name)
        assert mesh and assets.save_loaded_asset(mesh,False)
    mesh=assets.load_asset(asset)
    materials=[item.material_interface.get_name() for item in mesh.get_editor_property('static_materials')]
    assert materials==['M_'+section[0] for section in groups],name
u.log('AVENUE_MESHES_OK '+str(len(parts)))
