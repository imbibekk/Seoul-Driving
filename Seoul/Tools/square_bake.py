from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
for key in ['GwangSky','GwangText']:
 graph(key)
 texture(key+'.png')
 m.set_editor_property('two_sided',True)
 a=sample(key,'COLOR',-400)
 plug(a,'BASE_COLOR')
 if key=='GwangSky':
  lum=custom(dict(Loc=node('TextureCoordinate',-1630,92),Stamp=node('Time',-1630,402)),"float u=Loc.x+0.05*sin(Loc.y*5.);return 1.44+.46*pow(saturate(.5+.5*cos(6.283*(u-.062*Stamp))),12.);",1,-1080,300)
  plug(mul(a,lum,-346,-195),'EMISSIVE_COLOR')
 else:plug(mul(a,val(.128),-330,-200),'EMISSIVE_COLOR')
 plug(val(.44),'ROUGHNESS')
 finish()
ue.log('SQUARE_MATERIALS_OK')
