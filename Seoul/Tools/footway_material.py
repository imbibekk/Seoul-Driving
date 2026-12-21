"""Rebake only the street-level coverage material in Unreal Editor Python."""
from pathlib import Path
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
season=(root/'Tools/season_material.py').read_text()
exec(season[:season.index("graph('Annual')")])
ground=season[season.index('groundText='):season.index('roadCode=')]
ground=ground.replace("graph('SeasonField')","graph('PavementField')")
setup,output=ground.split('ground=custom(args,groundText',1)
exec(setup)
args.update(Sidewalks=node('TextureObjectParameter',-1850,2130,texture=assets.load_asset(out+'Textures/Pavement_Masks'),
                          parameter_name='Sidewalks',sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS),
            HasSidewalks=param('HasSidewalks',-1850,2390))
start=groundText.index('float3 lot=')
end=groundText.index('soil*=',start)
groundText=groundText[:start]+(root/'Tools/footway_ground.ush').read_text()+groundText[end:]
line='float frostNoise='
groundText=groundText.replace(line,'''float3 bed=Texture2DSample(RoadTex,RoadTexSampler,metres/6.2).rgb;
soil=lerp(soil,(bed*.9+.004)*float3(.925,.949,.98),asphaltCover*(1.-range));
'''+line)
exec('ground=custom(args,groundText'+output)
ue.log('PAVEMENT_MATERIAL_READY')
