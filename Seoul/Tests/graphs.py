"""Evaluate the importer's material-builder functions using stand-in graph nodes.
This tests graph topology and asset names without simulating an Unreal shader compiler.
"""
from pathlib import Path
from types import SimpleNamespace
import ast,json
root=Path(__file__).resolve().parents[1]
spec=json.loads((root/'Reference/scene.json').read_text())
spec['materials'].update(json.loads((root/'Reference/courier.json').read_text()))
tree=ast.parse((root/'Tools/bake.py').read_text())
tree.body=[f for f in tree.body if isinstance(f,ast.FunctionDef) and f.name in ['material','rgb']]
stored={}
class Node:
 def __init__(self,kind):
  self.kind=kind;self.inputs={};self.options={}
 def set_editor_property(self,k,v):self.options[k]=v
 def dependencies(self):
  yield self
  for n in self.inputs.values():yield from n.dependencies()
class Enums:
 def __getattr__(self,name):return name
class Editor:
 def delete_all_material_expressions(self,m):
  m.inputs.clear()
 def create_material_expression(self,m,kind,x,y):return Node(kind.removeprefix('MaterialExpression'))
 def connect_material_expressions(self,a,source,b,slot):
  valid={'Add':['A','B'],'DotProduct':['A','B'],'OneMinus':[''],'Frac':[''],'Sine':[''],'Multiply':['A','B'],'LinearInterpolate':['A','B','Alpha'],'TextureSample':[''],'ComponentMask':[''],'Desaturation':['']}
  assert slot in valid[b.kind] and slot not in b.inputs and source=='',(b.kind,slot)
  b.inputs[slot]=a;return True
 def connect_material_property(self,e,source,prop):
  assert prop not in current.inputs
  current.inputs[prop]=e;return True
 def recompile_material(self,m):
  assert m is current
def create(key,*args):
 global current
 current=Node(key)
 return current
def texture(name):
 assert (root/'Content/Seoul/Data'/name).is_file()
 return name
ue=Enums();ue.WorldPositionIncludedOffsets=Enums();ue.BlendMode=Enums();ue.TranslucencyLightingMode=Enums();ue.MaterialSamplerType=Enums();ue.MaterialProperty=Enums()
ue.LinearColor=lambda *v:v
ue.MaterialFactoryNew=lambda:None
args=dict(store=lambda m:stored.update({m.kind:m}),ue=ue,out='/Game/Seoul/',
 edit=Editor(),texture=texture,assets=SimpleNamespace(does_asset_exist=lambda _:False),factory=SimpleNamespace(create_asset=create))
exec(compile(tree,'bake.py','exec'),args)
for key,d in spec['materials'].items():
 args['material'](key,d)
 m=stored['M_'+key]
 assert {'MP_BASE_COLOR','MP_METALLIC','MP_ROUGHNESS'}<=m.inputs.keys()
 assert ('MP_EMISSIVE_COLOR' in m.inputs)==bool(d['glow'])
 assert ('MP_NORMAL' in m.inputs)==bool(d['pbr'] or 'surface' in d)
 if 'surface' in d:
  n=m.inputs['MP_NORMAL']
  assert n.options['texture']==d['surface']['normal'] and n.options['sampler_type']=='SAMPLERTYPE_NORMAL'
  for param,green in [('MP_ROUGHNESS',True),('MP_METALLIC',False)]:
   mask=m.inputs[param]
   assert mask.kind=='ComponentMask' and mask.options==dict(r=False,g=green,b=not green,a=False)
   t=mask.inputs['']
   assert t.options['texture']==d['surface']['packed'] and t.options['sampler_type']=='SAMPLERTYPE_MASKS'
  assert m.inputs['MP_ROUGHNESS'].inputs[''] is m.inputs['MP_METALLIC'].inputs['']
 if 'cutout' in d:
  assert m.options['blend_mode']=='BLEND_MASKED' and m.options['two_sided']
  assert m.inputs['MP_OPACITY_MASK'].inputs[''].options['texture']==d['cutout']
  if 'breeze' not in d:assert 'MP_WORLD_POSITION_OFFSET' not in m.inputs
 if 'breeze' in d:
  wind=m.inputs['MP_WORLD_POSITION_OFFSET']
  assert wind.kind=='Multiply'
  assert [n.kind for n in wind.dependencies()].count('Sine')==2
  assert all(n.options['world_position_shader_offset']=='WPT_EXCLUDE_ALL_SHADER_OFFSETS' for n in wind.dependencies() if n.kind=='WorldPosition')
  assert wind.inputs['B'].inputs['A'].inputs[''].inputs[''].inputs[''].options['v_tiling']==4.
 if 'opacity' in d:
  assert m.options['blend_mode']=='BLEND_TRANSLUCENT' and m.options['two_sided']
  assert m.options['translucency_lighting_mode']=='TLM_SURFACE_PER_PIXEL_LIGHTING'
  assert 0<m.inputs['MP_OPACITY'].options['r']==d['opacity']<1
 if 'cloth' in d:
  base=m.inputs['MP_BASE_COLOR']
  assert base.kind=='LinearInterpolate' and set(base.inputs)=={'A','B','Alpha'}
  sources=[n.options['texture'] for n in base.dependencies() if n.kind=='TextureSample']
  assert set(sources)=={d['tex'],d['cloth']['mask']}
 if 'weather' in d:
  for prop,channel in [('MP_BASE_COLOR','b'),('MP_NORMAL','g'),('MP_ROUGHNESS','r')]:
   nodes=list(m.inputs[prop].dependencies())
   mask=next(n for n in nodes if n.kind=='TextureSample' and n.options['texture']==d['weather']['tex'])
   sample=next(n for n in nodes if n.kind=='ComponentMask' and n.inputs[''] is mask)
   assert sample.options[channel] and sum(sample.options.values())==1
   uv=mask.inputs['']
   assert uv.kind=='TextureCoordinate' and uv.options['u_tiling']==uv.options['v_tiling']==d['weather']['scale']
print(len(stored),'material graphs assembled with stand-in nodes. Clothing and pavement channels verified')

# Compare the actual graph emitted by the importer to the displacement used to
# render the two camera moves. Keep metres and Unreal centimetres separate.
import numpy as np
import sys
sys.path.insert(0,str(root/'Tools'))
from breeze import breeze
rng=np.random.default_rng(8234)
pos=rng.uniform([-300,-209,1],[285,348,13],(384,3))
uv=rng.random((384,2))
def evaluate(node,t):
 kind=node.kind
 opt=node.options
 args={k:evaluate(v,t) for k,v in node.inputs.items()}
 if kind=='TextureCoordinate':return uv*[opt['u_tiling'],opt['v_tiling']]
 if kind=='ComponentMask':
  return args[''][:,[i for i,k in enumerate('rgba') if opt[k]]]
 if kind=='WorldPosition':return pos*100.
 if kind=='Time':return t
 if kind=='Constant':return opt['r']
 if kind=='Constant3Vector':return np.asarray(opt['constant'])[:3]
 if kind=='OneMinus':return 1.-args['']
 if kind=='Frac':return np.mod(args[''],1.)
 if kind=='Sine':return np.sin((2*np.pi/opt['period'])*args[''])
 if kind=='Multiply':return args['A']*args['B']
 if kind=='DotProduct':return np.sum(args['A']*args['B'],axis=-1,keepdims=True)
 if kind=='Add':return args['A']+args['B']
 raise KeyError(kind)
for key in ('Shade','Sun','Bud'):
 wind=stored['M_'+key].inputs['MP_WORLD_POSITION_OFFSET']
 for t in (0.,1./24.,71./24.,3.,143./24.,68.73):
  expected=breeze(pos,uv,t,spec['materials'][key]['breeze'])
  np.testing.assert_allclose(evaluate(wind,t)*.01,expected,atol=1e-9)
print('All three leaf graphs match the offline calculation at 384 points and six times.')
