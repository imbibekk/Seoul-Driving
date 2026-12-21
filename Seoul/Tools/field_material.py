"""Rebuild the existing road pass with measured paint masks and add a pigment pass."""
import unreal as ue
from pathlib import Path
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
# Keep the seasonal inputs, roof occlusion and night reflections from the released game.
exec((root/'Tools/light_material.py').read_text().split("season=read('season_material.py')")[0])
graph('FieldPaint')
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
m.set_editor_property('opacity_mask_clip_value',.41)
args=dict(Coord=node('TextureCoordinate',-2950,-650,coordinate_index=0),Mode=node('TextureCoordinate',-2950,-350,coordinate_index=1),
          Ink=node('VertexColor',-3210,430),Frost=param('Frost',-1910,1480),Grit=tex('Boulevard_Masks','MASKS',y=1250),
          TypeFace=tex('MetroHangul','MASKS',y=1480),Number=tex('FiveKmh_Masks','MASKS',y=1720))
init();rainfall()
mask=custom({k:args[k] for k in ('Coord','Mode','TypeFace','Number')},'''
float kan=Texture2DSample(TypeFace,TypeFaceSampler,Coord).r;
float2 number=Texture2DSample(Number,NumberSampler,Coord).rg;
float r=Mode.x>1.5?number.g:0.;
float dots=Mode.y>0.?1.-step(3.94,frac(Coord.x/9.)*9.):1.;
float a=Mode.x<.5?dots:Mode.x<1.5?kan:max(number.r,number.g);
return float2(a,r);
''',2,-1630,315)
plug(channel(mask,'r',-364,44),'OPACITY_MASK')
pigment=custom(dict(World=loc,Ink=args['Ink'],Grit=args['Grit'],Mask=mask,Frost=args['Frost'],Wet=wet),'''
float3 grain=Texture2DSample(Grit,GritSampler,World.xy*.00476).rgb;
float3 paint=lerp(Ink.rgb,float3(.69,.057,.025),Mask.g);
float age=saturate(.76+1.55*(grain.r-.5)+.99*(grain.b-.5));
float3 colour=paint*(.48+.47*age)*(.97-.18*Wet);
colour=lerp(colour,float3(.57,.63,.68),.69*saturate(Frost));
return float4(colour,.51+.22*grain.g);
''',4,-1310,-830)
shine=custom(dict(S=pigment,Night=param('Dusk',-1630,2210)),'return S.rgb*Night*.076;',3,-752,980)
floorlight(pigment,shine,'road')
ue.log('FIELD_PAINT_READY')
