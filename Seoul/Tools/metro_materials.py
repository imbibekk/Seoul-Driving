"""Enable tree instancing on the city project's shared tree materials."""
import unreal as u
for suffix in ('Bark','Bud','CastIron','Loam','Shade','Silver','Steel','Sun','Twig'):
 mat=u.EditorAssetLibrary.load_asset('/Game/Seoul/Materials/M_'+suffix)
 mat.set_editor_property('used_with_instanced_static_meshes',True)
 u.MaterialEditingLibrary.recompile_material(mat)
 assert u.EditorAssetLibrary.save_loaded_asset(mat,False)
u.log('CITY_MATERIALS_OK')
