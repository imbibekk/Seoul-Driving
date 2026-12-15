"""Reuse only the display regions in the original nine-shop artwork."""
import unreal as u
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assets=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder='/Game/Seoul/Materials'
name='M_Displays'
mat=assets.load_asset(folder+'/'+name) if assets.does_asset_exist(folder+'/'+name) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
edit.delete_all_material_expressions(mat)
def node(kind,x,y,**opts):
 e=edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
 for k,v in opts.items():e.set_editor_property(k,v)
 return e
def connect(a,b,pin):assert edit.connect_material_expressions(a,'',b,pin)
def put(e,key):assert edit.connect_material_property(e,'',getattr(u.MaterialProperty,'MP_'+key))
def multiply(a,b,y):
 c=node('Multiply',-250,y);connect(a,c,'A');connect(b,c,'B');return c
inputs=[]
for key in ['Tex','Eye','Heading']:
 e=u.CustomInput();e.set_editor_property('input_name',key);inputs.append(e)
uv=node('Custom',-980,-220,code=(root/'Tools/display.ush').read_text(),inputs=inputs,output_type=u.CustomMaterialOutputType.CMOT_FLOAT2)
connect(node('TextureCoordinate',-1460,-380),uv,'Tex')
connect(node('CameraVectorWS',-1460,-215),uv,'Eye')
connect(node('VertexColor',-1460,-52),uv,'Heading')
sample=node('TextureSample',-700,-220,texture=assets.load_asset('/Game/Seoul/Textures/shops'))
connect(uv,sample,'')
put(multiply(sample,node('Constant',-510,170,r=.48),-305),'BASE_COLOR')
put(multiply(sample,node('Constant',-509,280,r=1.85),-75),'EMISSIVE_COLOR')
put(node('Constant',-219,225,r=.154),'ROUGHNESS')
put(node('Constant',-213,390,r=.26),'METALLIC')
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat,False)
u.log('DISPLAYS_OK')
