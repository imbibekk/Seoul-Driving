"""Build only the five runtime street surfaces. Run in UE 5.7 Python."""
from pathlib import Path
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/light_material.py').read_text())
# The field generator normally generates Boulevard too. Keep exactly one
# graph per material in the combined bake, including FieldPaint's masks.
paint_script=(root/'Tools/field_material.py').read_text()
exec(paint_script[paint_script.index("graph('FieldPaint')"):])
for key in ('Boulevard','CivicStone','FieldPaint','PavementField','SeoulFront'):
    mat=ue.EditorAssetLibrary.load_asset('/Game/Seoul/Materials/M_'+key)
    if not mat:
        raise RuntimeError('Missing material '+key)
    names=set(str(x) for x in ue.MaterialEditingLibrary.get_texture_parameter_names(mat))
    required={'SunField','DiffuseField'}
    if key=='PavementField':
        required.update({'Coverage','Sidewalks'})
    if not required.issubset(names):
        raise RuntimeError(f'{key} is missing textures {required-names}')
ue.log('REALISM_MATERIALS_OK')
