"""Rebuild the tile coverage, roof and facade materials in the Unreal editor."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/bake.py').read_text().split('def spawn(')[0])
data=src/'Metro'
for k in ('Villa','Business'):
 tex=texture(k+'.png')
 tex.set_editor_property('power_of_two_mode',ue.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
 tex.set_editor_property('never_stream',True)
 store(tex)
for k in ('Villa','Business','Ground','Roof'):
 key='M_'+k+('Field' if k=='Ground' else 'Skin')
 path=out+'Materials/'+key
 m=assets.load_asset(path) if assets.does_asset_exist(path) else factory.create_asset(key,out+'Materials',ue.Material,ue.MaterialFactoryNew())
 edit.delete_all_material_expressions(m)
 def node(kind,x,y,**opts):
  a=edit.create_material_expression(m,getattr(ue,'MaterialExpression'+kind),x,y)
  for n,v in opts.items():a.set_editor_property(n,v)
  return a
 def join(a,b,pin):assert edit.connect_material_expressions(a,'',b,pin),(key,pin)
 def plug(a,name):assert edit.connect_material_property(a,'',getattr(ue.MaterialProperty,'MP_'+name)),(key,name)
 def sheet(name,i):return node('TextureObject',-1540,195*i,texture=assets.load_asset(out+'Textures/'+name))
 args={'Coord':node('TextureCoordinate',-1500,-620)}
 if k!='Ground':args['Tint']=node('VertexColor',-1500,-470)
 if k!='Roof':args['EyeDir']=node('CameraVectorWS',-1500,-305)
 if k=='Ground':
  args['ViewDistance']=node('PixelDepth',-1880,-260)
  args['PhaseTime']=node('Time',-1500,-120)
  args['Coverage']=node('TextureObjectParameter',-1500,0,texture=assets.load_asset(out+'Textures/Pavement_Masks'),parameter_name='Coverage',sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
  for i,(n,t) in enumerate([('Pavers','square_concrete_pavers_Diffuse'),('Lawn','grass_ground_albedo'),('Stone','concrete_wall_006_diff'),('RoadTex','asphalt_02_diff')]):args[n]=sheet(t,i+1)
  code=(root/'Tools/ground.ush').read_text()
 elif k=='Roof':
  args['Stone']=sheet('concrete_wall_006_diff',0)
  code='float3 c=Texture2DSample(Stone,StoneSampler,Coord*.2).rgb;return float4((c*.82+.18)*Tint.rgb,.68);'
 else:
  args['Sheet']=sheet(k,0)
  code=(root/'Tools/wall.ush').read_text().replace('OFFICE',str(int(k=='Business'))+'.0')
 inputs=[]
 for n in args:
  v=ue.CustomInput();v.set_editor_property('input_name',n);inputs.append(v)
 e=node('Custom',-850,-340,code=code,inputs=inputs,output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4)
 for n,v in args.items():join(v,e,n)
 rgbout=node('ComponentMask',-520,-450,r=True,g=True,b=True,a=False);join(e,rgbout,'');plug(rgbout,'BASE_COLOR')
 rough=node('ComponentMask',-465,0,r=False,g=False,b=False,a=True);join(e,rough,'');plug(rough,'ROUGHNESS')
 plug(node('Constant',-246,280,r={'Villa':.08,'Business':.26,'Ground':.035,'Roof':.04}[k]),'METALLIC')
 if k in ('Villa','Business'):
  glow=node('Multiply',-250,-185)
  join(rgbout,glow,'A');join(node('Constant',-510,-223,r=.105 if k=='Business' else .052),glow,'B')
  plug(glow,'EMISSIVE_COLOR')
 edit.recompile_material(m);store(m)
ue.log('SKINS_OK')
