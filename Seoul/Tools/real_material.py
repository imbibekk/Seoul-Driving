"""Rebake only RoofSkin after season_material.py. Sloped faces use course coordinates in metres."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
source=(root/'Tools/after_rain.py').read_text()
exec(source.split("graph('RainRoad')")[0])
graph('RoofSkin')
inputs=dict(Coord=node('TextureCoordinate',-1340,-390),Tint=node('VertexColor',-1340,-180),Frost=param('Frost',-1470,374),Stone=node('TextureObject',-1590,50,texture=assets.load_asset(out+'Textures/concrete_wall_006_diff')),Rake=node('TextureCoordinate',-1430,580,coordinate_index=1),Covering=node('TextureCoordinate',-1450,770,coordinate_index=2))
roof=custom(inputs,'''
float3 c=Texture2DSample(Stone,StoneSampler,Coord*.2).rgb;
float3 body=(c*.82+.18)*Tint.rgb;
float mode=Covering.x;
float2 grid=Rake/float2(mode<1.5?.235:mode<2.5?.145:.42,mode<1.5?.342:.58);
float falloff=1.-smoothstep(.25,.85,max(fwidth(grid.x),fwidth(grid.y)));
float x=frac(grid.x),y=frac(grid.y);
float2 cell=floor(grid);
float rnd=frac(52.982*frac(dot(cell,float2(.06711056,.00583715))));
float barrel=.905+.155*cos(6.283185*(x-.16))-.25*smoothstep(.34,.49,abs(x-.5));
float overlap=.58+.51*smoothstep(.025,.125,y)-.22*smoothstep(.88,.99,y);
float shade=barrel*overlap*(.913+.21*rnd);
if(mode>1.5)shade=mode<2.5?.92+.139*cos(x*6.283185):(.79+.23*smoothstep(.019,.069,x))*overlap;
float mask=step(.5,mode)*falloff;
body*=lerp(1.,shade*1.12,mask);
float snow=saturate(Frost*1.27);
return lerp(body,float3(.78,.84,.941)*(.73+.48*c.r)*lerp(1.,.63+.37*shade,mask),snow);
''',3,-715,-139)
plug(roof,'BASE_COLOR');plug(val(.71),'ROUGHNESS');plug(val(.035,-422,815),'METALLIC');finish()
ue.log('REGISTER_MATERIAL_READY')
