"""Asset generator for the streamed city. Run after the streets and masonry assets."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('SeoulFront')
field=texture('CitySilhouette.png')
field.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_GRAYSCALE)
field.set_editor_property('srgb',False)
field.set_editor_property('never_stream',True)
field.set_editor_property('mip_gen_settings',ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
field.set_editor_property('filter',ue.TextureFilter.TF_BILINEAR)
store(field)
args=dict(Location=node('WorldPosition',-2690,-1250,world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),Eye=node('CameraVectorWS',-2690,-995),Dusk=param('Dusk',-2690,-766),Paint=node('VertexColor',-2690,-514))
for i,k in enumerate(['Grid','Along','ScaleM','Code']):args[k]=node('TextureCoordinate',-2690,-234+204*i,coordinate_index=i)
for i,(k,t) in enumerate([('TileBrick','brick_wall_001_diff'),('Aggregate','concrete_wall_006_diff'),('Elevations','CitySilhouette')]):
 args[k]=node('TextureObject',-2140,341*i+452,texture=assets.load_asset(out+'Textures/'+t),sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE if t=='CitySilhouette' else ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
# RGB carries the surveyed wall colour. Store the glass percentage
# in the free alpha byte so half-precision UVs never shift a jamb.
pct=node('Multiply',-2040,-845,const_b=2.55)
assert edit.connect_material_expressions(args['Paint'],'A',pct,'A')
args['GlassRatio']=pct
skin=custom(args,(root/'Tools/facade.ush').read_text(),4,-1430,-611)
for i,(pin,code) in enumerate([('BASE_COLOR','S.rgb*(1.-.87*S.a)'),('EMISSIVE_COLOR','S.rgb*lerp(.046,.81,S.a)'),('ROUGHNESS','lerp(.756,.124,S.a)'),('METALLIC','lerp(.056,.35,S.a)')]):
 v=custom(dict(S=skin),'return '+code+';',3 if i<2 else 1,-736,-790+i*258)
 plug(v,pin)
finish()
ue.log('FRONT_MATERIAL_OK')
