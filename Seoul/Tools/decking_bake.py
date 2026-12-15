"""Run inside Unreal after the park and season materials have been created."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('TimberWalk')
args={'UV':node('TextureCoordinate',-1660,-760),'Location':node('WorldPosition',-1660,-451,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)}
for i,(k,t) in enumerate([('Fibre','Bark_Diffuse'),('Stone','concrete_wall_006_diff')]):
 args[k]=node('TextureObject',-1730,i*256,texture=assets.load_asset(out+'Textures/'+t))
args['Frost']=param('Frost',-1690,630)
surface=custom(args,(root/'Tools/decking.ush').read_text(),3,-875,-417)
plug(surface,'BASE_COLOR')
rough=custom(dict(U=args['UV'],F=args['Frost']), 'float q=abs(frac(U.x/.154)-.5);return lerp(.59+.17*smoothstep(.38,.46,q),.87,F);',1,-822,95)
plug(rough,'ROUGHNESS')
finish()
ue.log('TIMBER_OK')
