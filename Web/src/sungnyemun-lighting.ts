import * as T from 'three';
import {worldStyle} from './world-style';

/** The floodlighting is fitted to the night photograph, in the gate model's
 * local metres. Keep the passage in shadow and light the masonry from below. */
export function sungnyemunMaterial(color:number){
 const material=new T.MeshStandardMaterial({color,roughness:.89});
 const granite=color===0x8f8c84,roof=color===0x303b40||color===0x404a46;
 material.onBeforeCompile=shader=>{
  shader.uniforms.uGateNight=worldStyle.night;
  shader.vertexShader='attribute vec3 gateLocal;varying vec3 vGateLocal;\n'+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vGateLocal=gateLocal;');
  shader.fragmentShader='uniform float uGateNight;varying vec3 vGateLocal;\n'+shader.fragmentShader.replace('#include <emissivemap_fragment>',`#include <emissivemap_fragment>
  vec3 p=vGateLocal;
  ${granite?`
   vec3 n=normalize(cross(dFdx(p),dFdy(p)));
   float along=abs(n.z)>abs(n.x)?p.x:p.z;
   vec2 course=vec2(along/1.34,p.y/.64);course.x+=.5*mod(floor(course.y),2.);
   vec2 d=min(fract(course),1.-fract(course)),fw=max(fwidth(course),vec2(.001));
   float mortar=1.-min(smoothstep(.008-fw.x,.014+fw.x,d.x),smoothstep(.011-fw.y,.023+fw.y,d.y));
   float stone=fract(sin(dot(floor(course),vec2(13.71,49.35)))*14375.7);
   // Wedge-shaped stones around the round arch, above its spring line.
   vec2 arch=vec2(p.x,p.y-3.75);float r=length(arch);
   if(arch.y>=0.&&r>2.48&&r<3.13&&abs(n.z)>.65){
    float wedge=atan(arch.y,arch.x)*4.14;
    float joint=min(fract(wedge),1.-fract(wedge));
    mortar=1.-smoothstep(.012-fwidth(wedge),.028+fwidth(wedge),joint);
    stone=fract(sin(floor(wedge)*12.47)*14375.7);
   }
   float resolved=1.-smoothstep(.10,.75,max(fw.x,fw.y));
   diffuseColor.rgb*=mix(.98,.90+.20*stone-.33*mortar,resolved);
   float frontage=smoothstep(9.65,10.60,abs(p.z));
   float gap=(fract(p.x/5.2+.5)-.5)*5.2,radius=.56+.21*p.y;
   float beam=exp(-gap*gap/(radius*radius))/(1.+.032*p.y*p.y);
   float flood=(.26+.86*beam)*mix(.08,1.,frontage);
   totalEmissiveRadiance+=diffuseColor.rgb*vec3(3.1,1.82,.72)*flood*uGateNight;
  `:roof?`
   // The tile faces remain dark. A little bounced light picks out their eaves.
   vec3 n=normalize(cross(dFdx(p),dFdy(p)));
   totalEmissiveRadiance+=diffuseColor.rgb*vec3(.74,.46,.22)*(.15+.68*(1.-abs(n.y)))*uGateNight;
  `:`
   float bracket=.55+.33*smoothstep(1.5,6.5,abs(p.z));
   totalEmissiveRadiance+=diffuseColor.rgb*vec3(1.72,1.21,.65)*bracket*uGateNight;
  `}
  `);
 };
 material.customProgramCacheKey=()=>`sungnyemun-${granite?'stone':roof?'tiles':'timber'}`;
 return material;
}
