"""Run with the Unreal Python commandlet to bake all articulated bodies and rims."""
from pathlib import Path
import unreal as ue,json
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
src=root/'Reference/Motors'
for name in json.loads((src/'Engine.json').read_text())['groups']:
 path='/Game/Seoul/Meshes/SM_'+name
 if ue.EditorAssetLibrary.does_asset_exist(path):raise RuntimeError('Use a clean target for the mesh importer '+path)
 obj=ue.SeoulBakeLibrary.bake_group(str(src),name)
 if not obj or not ue.EditorAssetLibrary.save_loaded_asset(obj,False):raise RuntimeError('Bake error '+name)
 ue.log('MOTOR_BAKED '+name+' '+str(obj.get_bounds().box_extent))
path='/Game/Seoul/Materials'
lamp=ue.AssetToolsHelpers.get_asset_tools().create_asset('M_Blinker',path,ue.Material,ue.MaterialFactoryNew())
lamp.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
edit=ue.MaterialEditingLibrary
node=edit.create_material_expression(lamp,ue.MaterialExpressionConstant3Vector,-260,0)
node.set_editor_property('constant',ue.LinearColor(3.72,.48,.009,1.))
if not edit.connect_material_property(node,'',ue.MaterialProperty.MP_EMISSIVE_COLOR):raise RuntimeError('indicator colour')
edit.recompile_material(lamp)
if not ue.EditorAssetLibrary.save_loaded_asset(lamp,False):raise RuntimeError('indicator bake')
ue.log('MOTOR_ASSETS_OK')
