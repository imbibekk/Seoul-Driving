"""A small, edge-faded ground decal for movable street actors."""
import unreal as ue
assets=ue.EditorAssetLibrary
edit=ue.MaterialEditingLibrary
directory='/Game/Seoul/Materials'
name='M_ContactShade'
path=directory+'/'+name
m=assets.load_asset(path) if assets.does_asset_exist(path) else ue.AssetToolsHelpers.get_asset_tools().create_asset(name,directory,ue.Material,ue.MaterialFactoryNew())
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('material_domain',ue.MaterialDomain.MD_DEFERRED_DECAL)
edit.delete_all_material_expressions(m)
def node(kind,x,y,**opts):
 v=edit.create_material_expression(m,getattr(ue,'MaterialExpression'+kind),x,y)
 for k,val in opts.items():v.set_editor_property(k,val)
 return v
def attach(a,b,pin=''):
 if not edit.connect_material_expressions(a,'',b,pin):raise RuntimeError(str(b)+' '+pin)
uv=node('TextureCoordinate',-1300,100)
origin=node('Constant2Vector',-1300,350,r=.5,g=.5)
dist=node('Distance',-1080,200)
attach(uv,dist,'A');attach(origin,dist,'B')
scale=node('Multiply',-900,200,const_b=2.)
attach(dist,scale,'A')
saturate=node('Saturate',-715,200)
attach(scale,saturate)
fade=node('OneMinus',-525,200)
attach(saturate,fade)
alpha=node('Multiply',-286,200,const_b=.89)
attach(fade,alpha,'A')
tint=node('Constant3Vector',-322,-120,constant=ue.LinearColor(.002,.003,.005,1.))
if not edit.connect_material_property(tint,'',ue.MaterialProperty.MP_BASE_COLOR):raise RuntimeError('Decal shade')
if not edit.connect_material_property(alpha,'',ue.MaterialProperty.MP_OPACITY):raise RuntimeError('Decal opacity')
edit.recompile_material(m)
if not assets.save_loaded_asset(m,False):raise RuntimeError('Decal material')
ue.log('SEOUL_DECAL_OK')
