"""Rebake the runtime ground without replacing any street meshes."""
from pathlib import Path
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
source_text=(root/'Tools/light_material.py').read_text()
exec(source_text[:source_text.index("roadCode=read(")])
exec(source_text[source_text.index("season=read("):source_text.index("graph('CivicStone')")])
ue.log('PAVEMENT_MATERIAL_READY')
