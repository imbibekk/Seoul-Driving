"""Build a metallic, colour-adjustable clear coat over the existing silver sedan."""
from pathlib import Path
import unreal as ue
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
exec((root/'Tools/after_rain.py').read_text().split("graph('RainRoad')")[0])
graph('KerbPaint')
body=sample('CarWhite','COLOR',-530)
packed=sample('CarWhite_Surface_Masks','MASKS',-107)
normal=sample('CarWhite_nor_gl','NORMAL',285)
paint=node('VectorParameter',-1730,560,parameter_name='Lacquer',default_value=ue.LinearColor(.8,.8,.8,1.))
tint=custom(dict(Pigment=paint,C=body,M=packed),"""
float value=dot(C.rgb,float3(.212,.715,.073));
float neutral=1.-smoothstep(.065,.24,max(C.r,max(C.g,C.b))-min(C.r,min(C.g,C.b)));
float mask=neutral*smoothstep(.042,.198,value)*(1.-smoothstep(.52,.76,M.g));
float3 coat=Pigment.rgb*clamp(.12+1.48*value,.0,1.15)+.035*value;
return float4(lerp(C.rgb,coat,mask),mask);
""",4,-1177,-341)
for i,(name,code) in enumerate([('BASE_COLOR','V.rgb'),('METALLIC','lerp(M.b,.51,V.a)'),('ROUGHNESS','lerp(M.g,.164,V.a)'),('AMBIENT_OCCLUSION','M.r')]):
 plug(custom(dict(V=tint,M=packed),'return '+code+';',3 if i==0 else 1,-527,-613+i*245),name)
plug(normal,'NORMAL')
finish()
ue.log('KERB_PAINT_CREATED')
