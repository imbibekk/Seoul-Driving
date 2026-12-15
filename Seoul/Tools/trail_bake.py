from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('ParkTrail')
args={'Along':node('TextureCoordinate',-1720,-590),'Location':node('WorldPosition',-1720,-251,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)}
for i,(k,t) in enumerate([('Rock','worn_asphalt_Diffuse'),('Stone','concrete_wall_006_diff'),('Lawn','grass_ground_albedo')]):
 args[k]=node('TextureObject',-1730,i*256,texture=assets.load_asset(out+'Textures/'+t))
for i,k in enumerate(['Frost','Gold','Bare']):args[k]=param(k,-1665,850+165*i)
surface=custom(args,(root/'Tools/trail.ush').read_text(),3,-915,-420)
plug(surface,'BASE_COLOR');plug(val(.89),'ROUGHNESS')
normal=sample('worn_asphalt_nor_gl','NORMAL',1595)
join(mul(channel(args['Location'],'rg',-2220,1632),val(.0063,-2181,1721),-1971,1689),normal,'')
plug(normal,'NORMAL')
finish()
ue.log('PARK_MATERIAL_OK')
