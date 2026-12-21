"""Generate city materials after light_bake.py. Rebuild the material graphs in the editor."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/light_material.py').read_text())
graph('BeaconGlass')
m.set_editor_property('two_sided',True)
args=dict(Pos=node('TextureCoordinate',-1370,-550),BaseTint=node('VertexColor',-1370,-310),Sight=node('CameraVectorWS',-1370,-120),Facing=node('PixelNormalWS',-1370,66))
world=node('WorldPosition',-2570,-640,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
dusk=param('Dusk',-1440,510)
glass=custom(dict(**args,**light_vectors(),WorldPos=world,Dusk=dusk,Heights=tex('CitySilhouette','LINEAR_GRAYSCALE')),read('sky_gold.ush'),3,-843,-553)
plug(glass,'BASE_COLOR');plug(val(.146),'ROUGHNESS');plug(val(.429,-240,840),'METALLIC')
plug(custom(dict(Pos=args['Pos'],BaseTint=args['BaseTint'],Surface=glass,Sky=dusk,UseTime=param('UseTime',-1630,1090)),read('beacon.ush'),3,-437,-320),'EMISSIVE_COLOR')
finish()
for name in ('FestivalPoint','DeckGlass'):
 graph(name)
 m.set_editor_property('two_sided',True)
 m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
 paint=node('VertexColor',-1150,0)
 if name=='DeckGlass':
  m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
  fres=node('Fresnel',-1200,320)
  plug(custom(dict(F=fres),'return .058+.31*F;',1,-550,320),'OPACITY')
  plug(custom(dict(C=paint,F=fres),'return C.rgb*(.23+F*.62);',3,-500,-110),'EMISSIVE_COLOR')
 else:
  plug(mul(paint,val(7.,-980,320),-520,57),'EMISSIVE_COLOR')
 finish()
ue.log('SEOUL_SKY_OK')
