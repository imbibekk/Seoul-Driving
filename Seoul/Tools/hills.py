"""Run in the Unreal editor to build hillside shading and instanced crown meshes."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/bake.py').read_text().split('def spawn(')[0])
for k in ('HillPine','HillOak','Basin'):
 name='M_'+k;path=out+'Materials/'+name
 m=assets.load_asset(path) if assets.does_asset_exist(path) else factory.create_asset(name,out+'Materials',ue.Material,ue.MaterialFactoryNew())
 edit.delete_all_material_expressions(m)
 def node(cl,x,y,**props):
  a=edit.create_material_expression(m,getattr(ue,'MaterialExpression'+cl),x,y)
  for n,v in props.items():a.set_editor_property(n,v)
  return a
 def join(a,b,pin):assert edit.connect_material_expressions(a,'',b,pin),pin
 def plug(a,n):assert edit.connect_material_property(a,'',getattr(ue.MaterialProperty,'MP_'+n))
 args={'Coord':node('TextureCoordinate',-1400,-480),'NoiseTex':node('TextureObject',-1400,-175,texture=assets.load_asset(out+'Textures/concrete_wall_006_diff'))}
 if k!='Basin':
  m.set_editor_property('used_with_instanced_static_meshes',True)
  args['Seed']=node('PerInstanceRandom',-1400,-290)
  code=(root/'Tools/crown.ush').read_text().replace('PINE','1.' if k=='HillPine' else '0.')
 else:
  args['Climate']=node('VertexColor',-1400,-295)
  code=(root/'Tools/basin.ush').read_text()
 ins=[]
 for key in args:
  v=ue.CustomInput();v.set_editor_property('input_name',key);ins.append(v)
 e=node('Custom',-790,-300,code=code,inputs=ins,output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
 for n,a in args.items():join(a,e,n)
 plug(e,'BASE_COLOR');plug(node('Constant',-235,115,r=.93),'ROUGHNESS')
 edit.recompile_material(m);store(m)
 if k!='Basin':
  meshname='Crown'+k[4:]
  if not assets.does_asset_exist(out+'Meshes/SM_'+meshname):
   mesh=ue.SeoulBakeLibrary.bake_group(str(src/'Metro/Grove'),meshname)
   assert mesh;store(mesh)
ue.log('HILLS_OK')
