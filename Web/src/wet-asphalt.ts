import {windowLightingGLSL} from './window-lighting';
import {glazingGLSL} from './glazing';
import * as T from 'three';
/**
 * Standing water on every street, after the native build's Tools/boulevard.ush. Pools collect in broad low spots, their surface is
 * flat and glossy, and raindrops ring them. The sky comes from the scene environment and loaded buildings hide it, so a puddle
 * mirrors its own street without another scene render.
 */
export const roadWater={wet:{value:0},rain:{value:0},slush:{value:0}};
/** Expects roadNoise() in the shader and vSeoulWorld from styleMaterial. */
export function addStandingWater(material:T.MeshStandardMaterial){
 const before=material.onBeforeCompile.bind(material),key=material.customProgramCacheKey.bind(material);
 material.onBeforeCompile=(shader,renderer)=>{before(shader,renderer);Object.assign(shader.uniforms,{uRoadWet:roadWater.wet,uRoadRain:roadWater.rain,uRoadSlush:roadWater.slush});
  shader.fragmentShader='uniform float uRoadWet,uRoadRain,uRoadSlush;\n'+windowLightingGLSL+glazingGLSL+shader.fragmentShader
  .replace('#include <normal_fragment_maps>',`#include <normal_fragment_maps>
  float pool=0.;vec3 waterNormal=vec3(0.,1.,0.);
  if(uRoadWet>.01){
   vec2 wp=vSeoulWorld.xz;float low=roadNoise(wp*.16)*.62+roadNoise(wp*.53+4.1)*.27+roadNoise(wp*2.1)*.11;
   pool=smoothstep(.47,.60,low+.06*(uRoadWet-1.))*uRoadWet;
   float range=length(cameraPosition-vSeoulWorld),film=uRoadWet*(.45+.4*roadNoise(wp*.9+11.));
   // Rings from individual drops, each cell on its own clock.
   if(uRoadRain>.01&&range<32.)for(int k=0;k<2;k++){
    vec2 g=wp*(1.9+float(k)*.8)+float(k)*7.3,id=floor(g);float rate=1.1+roadHash(id),clock=uSeoulTime*rate+roadHash(id+3.7),age=fract(clock);
    vec2 centre=.3+.4*vec2(roadHash(id+floor(clock)),roadHash(id+floor(clock)+9.1)),d=fract(g)-centre;float r=length(d),edge=r-age*.3;
    waterNormal.xz+=d/max(r,.001)*sin(edge*62.)*exp(-edge*edge*900.)*(1.-age)*.3*uRoadRain*(1.-range/32.);
   }
   waterNormal=normalize(waterNormal+vec3(roadNoise(wp*3.+uSeoulTime*.35)-.5,0.,roadNoise(wp*3.-uSeoulTime*.3+5.)-.5)*.012);
   normal=normalize(mix(normal,(viewMatrix*vec4(waterNormal,0.)).xyz,max(pool,film*.72)));
   roughnessFactor=mix(mix(roughnessFactor,.3,film),.045,pool);diffuseColor.rgb*=1.-.3*pool;
  }
  // Salted streets stay open: traffic churns the snow into thin grey slush that gathers in patches.
  if(uRoadSlush>.01){
   vec2 sp=vSeoulWorld.xz;float fine=1.-smoothstep(.03,.2,max(length(dFdx(sp)),length(dFdy(sp))));
   float heap=roadNoise(sp*.11+7.)*.4+roadNoise(sp*.8+2.)*.25+mix(.5,roadNoise(sp*5.)*.5+roadNoise(sp*14.)*.5,fine)*.35,mush=smoothstep(.40,.85,heap)*uRoadSlush;
   diffuseColor.rgb=mix(diffuseColor.rgb*(1.-.28*uRoadSlush),vec3(.25,.257,.268)*(.75+.5*mix(.5,roadNoise(sp*17.),fine)),mush*.6);roughnessFactor=mix(roughnessFactor,.62,mush);
  }`)
  .replace('#include <lights_fragment_maps>',`#include <lights_fragment_maps>
  #if defined(USE_ENVMAP)&&defined(RE_IndirectSpecular)&&NUM_DIR_LIGHTS>0
  if(uRoadWet>.01){
   vec3 roadRay=reflect(normalize(vSeoulWorld-cameraPosition),normalize(waterNormal+(1.-pool)*vec3(roadNoise(vSeoulWorld.xz*9.)-.5,0.,roadNoise(vSeoulWorld.xz*9.+31.)-.5)*.16));roadRay.y=abs(roadRay.y)+.002;
   vec4 street=mirroredCity(vSeoulWorld,vec3(0.),roadRay,directionalLights[0].color,(vec4(directionalLights[0].direction,0.)*viewMatrix).xyz,uSeoulNight);
   // Aggregate under a thin film scatters the image, so only pools hold a clear one.
   vec3 scattered=mix(street.rgb,radiance,.45);
   radiance=mix(radiance,mix(scattered,street.rgb,pool)*mix(1.25,1.5,uSeoulNight),street.a*uRoadWet*mix(.45,.9,pool));
   // Street lamps smear toward the viewer on the wet surface.
   vec2 glowUv=(vSeoulWorld.xz+roadRay.xz*7.-uSeoulRect.xy)/uSeoulRect.zw+.5;
   if(uSeoulNight>.01&&min(glowUv.x,glowUv.y)>0.&&max(glowUv.x,glowUv.y)<1.)radiance+=texture2D(uSeoulLamp,glowUv).rgb*uSeoulNight*uRoadWet*(1.1+1.6*pool);
  }
  #endif`);
 };
 material.customProgramCacheKey=()=>key()+'-standing-water-v2';
}
