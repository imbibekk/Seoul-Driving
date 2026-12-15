"""Build the close-range shoe material using the city graph library."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('StreetShoe')
m.set_editor_property('two_sided',True)
skin=custom(dict(St=node('TextureCoordinate',-1200,-550),Dye=node('VertexColor',-1200,-265)),(root/'Tools/shoe.ush').read_text(),4,-960,-550)
plug(channel(skin,'rgb',-600,-552),'BASE_COLOR')
plug(channel(skin,'a',-603,-278),'ROUGHNESS')
finish()
ue.log('SHOE_MATERIAL_OK')
