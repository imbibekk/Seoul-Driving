"""Bake the tower glazing and adjust the height distribution of atmospheric haze."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/bake.py').read_text().split('def spawn(')[0])
key='M_TowerGlass'
path=out+'Materials/'+key
m=assets.load_asset(path) if assets.does_asset_exist(path) else factory.create_asset(key,out+'Materials',ue.Material,ue.MaterialFactoryNew())
edit.delete_all_material_expressions(m)
def node(cl,x,y,**props):
 a=edit.create_material_expression(m,getattr(ue,'MaterialExpression'+cl),x,y)
 for n,v in props.items():a.set_editor_property(n,v)
 return a
def join(a,b,pin):assert edit.connect_material_expressions(a,'',b,pin),pin
def plug(a,n):assert edit.connect_material_property(a,'',getattr(ue.MaterialProperty,'MP_'+n))
args={'Pos':node('TextureCoordinate',-1270,-550),'BaseTint':node('VertexColor',-1270,-310),'Sight':node('CameraVectorWS',-1270,-120),'Facing':node('PixelNormalWS',-1270,66)}
pins=[]
for n in args:
 v=ue.CustomInput();v.set_editor_property('input_name',n);pins.append(v)
e=node('Custom',-775,-298,code=(root/'Tools/tower.ush').read_text(),inputs=pins,output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
for k,v in args.items():join(v,e,k)
plug(e,'BASE_COLOR');plug(node('Constant',-297,102,r=.177),'ROUGHNESS')
plug(node('Constant',-293,254,r=.48),'METALLIC')
glow=node('Multiply',-260,-153)
join(e,glow,'A');join(node('Constant',-453,-27,r=.16),glow,'B');plug(glow,'EMISSIVE_COLOR')
m.set_editor_property('two_sided',True)
edit.recompile_material(m);store(m)
assert ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world().get_name()=='City'
for a in actors.get_all_level_actors():
 if isinstance(a,ue.ExponentialHeightFog):
  fog=a.get_component_by_class(ue.ExponentialHeightFogComponent)
  fog.set_fog_height_falloff(.085);fog.set_fog_density(.0145)
  fog.set_fog_inscattering_color(ue.LinearColor(.245,.312,.39,1.))
assert level.save_current_level()
ue.log('TOWER_OK')
