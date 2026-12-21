"""Unreal 5.7 import of the generated, georeferenced transport atlas."""
import unreal as ue
from pathlib import Path
base=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
job=ue.AssetImportTask()
for k,v in dict(automated=True,replace_existing=True,save=True,filename=str(base/'Reference/Field/TransportBase.png'),destination_path='/Game/Seoul').items():
    job.set_editor_property(k,v)
# Initial import requires an editor session with Slate. Configuration is commandlet-safe.
if not ue.EditorAssetLibrary.does_asset_exist('/Game/Seoul/TransportBase'):
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([job])
sheet=ue.EditorAssetLibrary.load_asset('/Game/Seoul/TransportBase')
assert sheet
sheet.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_DEFAULT)
sheet.set_editor_property('never_stream',True)
sheet.set_editor_property('lod_group',ue.TextureGroup.TEXTUREGROUP_UI)
sheet.set_editor_property('max_texture_size',4096)
assert ue.EditorAssetLibrary.save_loaded_asset(sheet,False)
ue.log('FIELD_ATLAS_READY')
