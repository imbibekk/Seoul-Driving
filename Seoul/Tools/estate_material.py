"""Build gable paint and high-contrast Korean stencils. Requires the city concrete texture."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('BlockPaint')
ink=texture('BlockInk.png')
ink.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_GRAYSCALE)
ink.set_editor_property('srgb',False)
ink.set_editor_property('never_stream',True)
ink.set_editor_property('filter',ue.TextureFilter.TF_TRILINEAR)
store(ink)
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
m.set_editor_property('opacity_mask_clip_value',.31)
mask=node('TextureSample',-1607,-211,texture=ink,sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
plug(channel(mask,'r',-1117,-211),'OPACITY_MASK')
col=node('VertexColor',-1148,142)
plug(col,'BASE_COLOR')
plug(mul(col,val(.055,-950,407),-521,234),'EMISSIVE_COLOR')
plug(val(.62),'ROUGHNESS')
finish()
graph('Gable')
args=dict(At=node('TextureCoordinate',-1570,-511),Tone=node('VertexColor',-1570,-322),Stone=node('TextureObject',-1710,44,texture=assets.load_asset(out+'Textures/concrete_wall_006_diff')))
pattern=custom(args,'''
float2 uv=At*.116;
float fine=Texture2DSample(Stone,StoneSampler,uv).g;
float film=Texture2DSample(Stone,StoneSampler,uv*float2(4.31,.245)).r;
float wash=Texture2DSample(Stone,StoneSampler,uv*float2(.45,.31)).g;
float2 groove=abs(frac(At/float2(2.41,3.02)+.5)-.5)*float2(2.41,3.02);
float aa=length(fwidth(At))*.40;
float join=(1.-smoothstep(.006,.019+aa,min(groove.x,groove.y)))*(1.-smoothstep(.02,.11,aa));
float dull=1.-.26*exp(-At.y*1.2)*(1.-.75*film);
return Tone.rgb*(.669+.285*fine+.28*film+.145*wash)*(1.-.24*join)*dull;
''',3,-1088,-148)
plug(pattern,'BASE_COLOR')
plug(mul(pattern,val(.065,-854,351),-478,125),'EMISSIVE_COLOR')
plug(val(.664),'ROUGHNESS')
finish()
ue.log('ESTATE_BAKE_OK')
