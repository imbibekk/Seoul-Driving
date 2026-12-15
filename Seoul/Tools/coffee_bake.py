"""Create a metric material for cafe joinery and pendant lighting."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('CoffeeRoom')
args=dict(Paint=node('VertexColor',-1860,-1110),Dusk=param('Dusk',-1830,-912))
for i,k in enumerate(['LocalXY','Finish','RoomNormal','Vertical']):
 args[k]=node('TextureCoordinate',-1830,-737+i*167,coordinate_index=i)
for i,(k,t) in enumerate([('Grain','Bark_Diffuse'),('Stone','concrete_wall_006_diff'),('Rock','granite_tile_Diffuse')]):
 args[k]=node('TextureObject',-1885,i*271,texture=assets.load_asset(out+'Textures/'+t))
code=(root/'Tools/coffee.ush').read_text().replace('RoomNormal.xyz','float3(RoomNormal,Vertical.x)')
surface=custom(args,code,4,-1160,-406)
for j,(prop,expr) in enumerate([('BASE_COLOR','saturate(S.rgb*.61)'),('EMISSIVE_COLOR','S.rgb*.87'),('ROUGHNESS','S.a'),('METALLIC','abs(S.a-.23)<.002?.61:.019')]):
 result=custom({'S':surface},'return '+expr+';',3 if j<2 else 1,-550,-690+j*237)
 plug(result,prop)
finish()
ue.log('COFFEE_MATERIAL_OK')
