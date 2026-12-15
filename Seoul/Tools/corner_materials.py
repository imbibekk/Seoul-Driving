"""Run from UE 5.7 after after_rain.py. All materials use the city's Dusk parameter."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('CornerType')
texture('CornerType.png')
m.set_editor_property('two_sided',True)
a=sample('CornerType','COLOR',-628)
plug(a,'BASE_COLOR')
plug(mul(a,lerp(val(.09),val(.68),param('Dusk',-930,142),-573,66),-266,-195),'EMISSIVE_COLOR')
plug(val(.68),'ROUGHNESS')
finish()
graph('AtriumPane')
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('translucency_lighting_mode',ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
m.set_editor_property('two_sided',True)
plug(node('VertexColor',-768,-420),'BASE_COLOR')
f=node('Fresnel',-1105,40)
plug(lerp(val(.132,-1000,-190),val(.51,-1000,-12),f,-566,97),'OPACITY')
plug(val(.09),'ROUGHNESS');plug(val(.23,-510,550),'METALLIC');finish()
def architecture_args():
 return dict(Shade=node('VertexColor',-1850,-950),FaceDir=node('PixelNormalWS',-1850,-700),Location=node('WorldPosition',-1850,-460,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),Stone=node('TextureObject',-1850,-200,texture=assets.load_asset(out+'Textures/concrete_wall_006_diff')))
graph('AtriumFinish')
m.set_editor_property('two_sided',True)
args=architecture_args()
args.update(Marble=node('TextureObject',-1850,22,texture=assets.load_asset(out+'Textures/granite_tile_Diffuse')),Sky=param('Dusk',-1850,230),Sight=node('CameraVectorWS',-1850,390))
light=custom(args,(root/'Tools/atrium.ush').read_text(),4,-1100,-389)
plug(mul(args['Shade'],val(.48,-1265,-1135),-786,-865),'BASE_COLOR')
plug(channel(light,'rgb',-492,-553),'EMISSIVE_COLOR');plug(channel(light,'a',-453,88),'ROUGHNESS');finish()
graph('PalaceStone')
m.set_editor_property('two_sided',True)
args=architecture_args()
args.update(Wet=param('Wet',-1850,56),DistanceToView=node('PixelDepth',-1850,226))
stone=custom(args,(root/'Tools/stonework.ush').read_text(),3,-1136,-637)
plug(stone,'BASE_COLOR')
strength=lerp(val(.075,-1140,-219),val(.38,-1156,1),param('Dusk',-1150,270),-770,55)
cold=node('Constant3Vector',-827,-365,constant=ue.LinearColor(1.,.795,.577,1.))
plug(mul(mul(stone,cold,-551,-345),strength,-292,-138),'EMISSIVE_COLOR')
plug(lerp(val(.735),val(.385,-762,413),args['Wet'],-397,210),'ROUGHNESS');finish()
graph('KyoboRibbon')
m.set_editor_property('two_sided',True)
a=node('VertexColor',-1224,-422)
uv=node('TextureCoordinate',-1224,-173)
plug(mul(a,val(.52,-975,-614),-410,-486),'BASE_COLOR')
plug(custom(dict(Shade=a,Local=uv,Sky=param('Dusk',-1165,167),Sight=node('CameraVectorWS',-1234,390)),'''
float2 cell=float2(floor(Local.x/1.55),floor((Local.y-4.18)/3.532));
float stripe=frac((Local.y-4.18)/3.532);
float zone=frac(sin(dot(floor(cell*float2(.26,1.)),float2(113.71,45.12)))*1289.39);
float unit=frac(sin(dot(cell,float2(45.42,15.99)))*7452.3);
float light=step(.68,zone+.13*unit)*step(.03,stripe)*step(stripe,.47)*step(4.22,Local.y)*step(Local.y,81.9);
float blinds=.49+.51*step(.11,abs(stripe-.24)+unit*.19);
float3 warm=lerp(float3(1.26,.67,.30),float3(.65,.83,1.),step(.76,zone));
return light*warm*Sky*blinds*(.26+.48*unit)+Shade.rgb*(.07+.21*saturate(-Sight.z))*(1.-.85*Sky);
''',3,-602,-115),'EMISSIVE_COLOR')
plug(val(.18),'ROUGHNESS');plug(val(.35,-470,563),'METALLIC');finish()
ue.log('CORNER_MATERIALS_OK')
