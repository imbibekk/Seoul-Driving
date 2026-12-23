import * as T from 'three';
export const roofSnow={value:0};
/** Weathering for flat roofs: rain ponds that dry to a dark rim, dust, roller-coat patches and worn-through urethane. World metres. */
export function weatherRoof<M extends T.Material>(material:M):M{material.onBeforeCompile=sh=>{sh.uniforms.uRoofSnow=roofSnow;sh.vertexShader='varying vec3 vRoof;\n'+sh.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vRoof=(modelMatrix*vec4(position,1.)).xyz;');
 sh.fragmentShader=`uniform float uRoofSnow;varying vec3 vRoof;
float rfHash(vec2 p){vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float rfNoise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(rfHash(i),rfHash(i+vec2(1,0)),f.x),mix(rfHash(i+vec2(0,1)),rfHash(i+vec2(1,1)),f.x),f.y);}
float rfFbm(vec2 p){return .53*rfNoise(p)+.29*rfNoise(p*2.1+7.)+.18*rfNoise(p*4.7+3.);}
`+sh.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
 {
  // Height differs from roof to roof, so neighbours never share a pattern.
  vec2 rp=vRoof.xz+floor(vRoof.y*3.)*17.3;float px=max(fwidth(vRoof.x),fwidth(vRoof.z));
  float dust=rfFbm(rp*.09),pond=rfFbm(rp*.16+31.),coat=rfNoise(rp*vec2(.55,.08)+11.),fine=mix(rfFbm(rp*2.6),.5,smoothstep(.15,.6,px));
  vec3 base=diffuseColor.rgb*.72;float grey=dot(base,vec3(.3,.59,.11));
  base=mix(base,vec3(grey)*vec3(1.02,1.,.94),.18+.4*smoothstep(.45,.75,dust));
  base*=(.74+.44*dust)*(.9+.2*fine)*(.94+.12*coat);
  float wet=smoothstep(.5,.68,pond),rim=wet*(1.-smoothstep(.66,.8,pond));
  base=mix(base,base*vec3(.74,.73,.70),wet*.55);base*=1.-.1*rim;
  base=mix(base,vec3(.25,.245,.23),smoothstep(.58,.82,rfFbm(rp*.33+77.))*.4);
  diffuseColor.rgb=base;
 }
 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.78,.8,.84),uRoofSnow);`);};material.customProgramCacheKey=()=>'roof-weathered';return material;}
