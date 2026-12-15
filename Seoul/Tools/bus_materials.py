"""Run from UE 5.7 after after_rain.py. All materials use the city's Dusk parameter."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('ServiceLED')
texture('ServiceLED.png')
m.set_editor_property('two_sided',True)
a=sample('ServiceLED','COLOR',-628)
plug(mul(a,val(1.24),-350,-425),'EMISSIVE_COLOR');plug(val(.75),'ROUGHNESS');finish()
graph('ServiceDecal')
m.set_editor_property('two_sided',True)
t=sample('transit','COLOR',-620)
uv=node('TextureCoordinate',-1450,-170)
a=custom(dict(Decal=t,Sheet=uv),"""
float2 pt=Sheet*2048;
if(pt.y<1004|| (pt.y>=1218&&pt.y<=1381))return float3(.003,.008,.014);
return Decal.rgb;
""",3,-760,-246)
plug(a,'BASE_COLOR');plug(mul(a,val(.155),-391,-122),'EMISSIVE_COLOR');plug(val(.56),'ROUGHNESS');finish()
ue.log('BUS_MATERIALS_OK')
