"""Import only new city materials. Reuse our existing Hongdae graph helpers."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/bake.py').read_text().split('def spawn(')[0])
data=src/'Metro/Scans'
for k,tex,tint,rough,metal in [
 ('Boulevard','asphalt_02','969da4',.59,.035),
 ('Sidewalk','pavement_03','d1cdc6',.88,.03),
 ('Cement','concrete_wall_006','d9d7cc',.86,.015),
 ('Masonry','brick_wall_001','f4e8da',.82,.01),
 ('Meadow','grass_ground','96ac79',.86,0)]:
 material(k,{'color':tint,'tex':tex+('_albedo.jpg' if k=='Meadow' else '_diff.jpg'),'rough':rough,'metal':metal,'glow':0,'pbr':None if k=='Meadow' else tex})
data=src/'Metro'
theme=texture('MetroHangul.png')
theme.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_MASKS)
theme.set_editor_property('srgb',False)
theme.set_editor_property('never_stream',True);store(theme)
def make(key):
 name='M_'+key;path=out+'Materials/'+name
 m=assets.load_asset(path) if assets.does_asset_exist(path) else factory.create_asset(name,out+'Materials',ue.Material,ue.MaterialFactoryNew())
 edit.delete_all_material_expressions(m)
 def node(kind,x,y,**opts):
  a=edit.create_material_expression(m,getattr(ue,'MaterialExpression'+kind),x,y)
  for k,v in opts.items():a.set_editor_property(k,v)
  return a
 def join(a,b,pin,channel=''):assert edit.connect_material_expressions(a,channel,b,pin),(key,pin)
 def plug(a,name):assert edit.connect_material_property(a,'',getattr(ue.MaterialProperty,'MP_'+name)),(key,name)
 def multiply(a,b,y):
  n=node('Multiply',-310,y);join(a,n,'A');join(b,n,'B');return n
 paint=node('VertexColor',-970,-310)
 rough=.62;metal=.05;glow=0
 if key=='Hangul':
  sample=node('TextureSample',-1150,30,texture=theme,sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
  mask=node('ComponentMask',-740,110,r=True,g=False,b=False,a=False);join(sample,mask,'')
  m.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
  m.set_editor_property('opacity_mask_clip_value',.38);plug(mask,'OPACITY_MASK')
  glow=1.6
 elif key in ['Curtain','Housing','Retail']:
  code=(root/'Tools/rooms.ush').read_text().replace('WINDOW_TYPE',str({'Curtain':0,'Housing':1,'Retail':2}[key]))
  inputs=[]
  for n in ('UV','EyeVector','Axis'):
   a=ue.CustomInput();a.set_editor_property('input_name',n);inputs.append(a)
  effect=node('Custom',-440,-300,code=code,inputs=inputs,output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
  join(node('TextureCoordinate',-1010,-650),effect,'UV')
  join(node('CameraVectorWS',-1020,-480),effect,'EyeVector')
  join(paint,effect,'Axis')
  paint=effect;rough=.165 if key!='Housing' else .28;metal=.41 if key!='Housing' else .15;glow=.32 if key!='Retail' else .84
 elif key=='MetalTint':metal=.68;rough=.215
 elif key=='Acrylic':glow=.25;rough=.36
 elif key=='Heritage':m.set_editor_property('two_sided',True)
 plug(paint,'BASE_COLOR')
 if glow:plug(multiply(paint,node('Constant',-545,260,r=glow),123),'EMISSIVE_COLOR')
 plug(node('Constant',-200,346,r=rough),'ROUGHNESS')
 plug(node('Constant',-200,483,r=metal),'METALLIC')
 edit.recompile_material(m);store(m)
for key in ['Hangul','Acrylic','Heritage','MetalTint','Curtain','Housing','Retail']:make(key)
ue.log('STREET_PALETTE_OK')
