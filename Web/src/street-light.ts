import * as T from 'three';
import {cityField} from './glazing';
import {FullScreenQuad} from 'three/addons/postprocessing/Pass.js';
/**
 * Indirect light between buildings. Unreal traces this every frame; here it is baked into a map of the streets around the
 * player from the same height field the windows reflect, a strip per frame, whenever the player or the sun has moved enough.
 *
 * r: share of the sky seen from the surface. g: sunlight returned by nearby ground and façades.
 * b: height of the surface, m. a: height of the surrounding roofs above it, m.
 */
const SIZE=768,STRIPS=12,GRID=64;
export const streetLight={map:{value:new T.DataTexture(new Uint8Array(4),1,1) as T.Texture},rect:{value:new T.Vector4(0,0,1536,0)}};
streetLight.map.value.needsUpdate=true;
/** Lamps and headlights as seen by everything that stands in the street. rect: centre x, z, side in m, strength. ground: street height at the player. */
export const lampGlow={map:{value:new T.DataTexture(new Uint8Array(4),1,1) as T.Texture},rect:{value:new T.Vector4(0,0,512,0)},ground:{value:0}};
lampGlow.map.value.needsUpdate=true;
const chunk=T.ShaderChunk as unknown as Record<string,string>;
chunk.lights_pars_begin=`uniform sampler2D uStreetLight,uLampGlow;uniform vec4 uStreetRect,uLampRect;uniform float uLampGround;\n`+chunk.lights_pars_begin;
chunk.lights_fragment_end=`#if defined( RE_IndirectDiffuse )
if(uStreetRect.w>.001){
 vec3 streetAt=cameraPosition+(vec4(geometryPosition,0.)*viewMatrix).xyz,streetN=inverseTransformDirection(geometryNormal,viewMatrix);
 // Walls look at the street in front of them, not at the roof above.
 vec2 streetUv=(streetAt.xz+streetN.xz*2.6-uStreetRect.xy)/uStreetRect.z+.5;vec2 rim=smoothstep(.5,.44,abs(streetUv-.5));
 float inside=rim.x*rim.y*uStreetRect.w;
 if(inside>0.){
  vec4 s=texture2D(uStreetLight,streetUv);float rise=clamp((streetAt.y-s.b)/max(s.a,3.),0.,1.);
  float open=mix(s.r,1.,rise*rise*(3.-2.*rise)),returned=s.g*(1.-rise*.75);
  // Light that bounces more than once keeps the deepest streets from going black.
  float sky=mix(1.,mix(.32,1.14,open),inside);
  irradiance*=sky;
  #if NUM_DIR_LIGHTS > 0
   irradiance+=directionalLights[0].color*vec3(1.,.93,.83)*returned*inside*(2.3-.9*streetN.y);
  #endif
  #if defined( RE_IndirectSpecular )
   iblIrradiance*=sky;radiance*=mix(1.,sky,.6);
  #endif
 }
}
if(uLampRect.w>.001){
 vec3 lampAt=cameraPosition+(vec4(geometryPosition,0.)*viewMatrix).xyz,lampN=inverseTransformDirection(geometryNormal,viewMatrix);
 vec2 lampUv=(lampAt.xz+lampN.xz*1.5-uLampRect.xy)/uLampRect.z+.5;vec2 lampRim=smoothstep(.5,.42,abs(lampUv-.5));
 float height=lampAt.y-uLampGround,reach=lampRim.x*lampRim.y*uLampRect.w/(1.+pow(max(height-5.,0.)/6.,2.));
 if(reach>.004){
  vec3 glow=texture2D(uLampGlow,lampUv).rgb;
  // Junctions sit under many lamps; the eye and the camera both adapt to that.
  glow/=1.+2.2*glow.g;
  #ifdef SEOUL_LAMP_SURFACE
  // Roads and pavements already carry the bright pool under each lamp; this joins the pools up.
  irradiance+=glow*PI*reach*.8;
  #else
  float side=3./uLampRect.z;
  // The map brightens toward the nearest lamp, which hangs about 9 m up.
  vec2 toward=vec2(texture2D(uLampGlow,lampUv+vec2(side,0.)).g-texture2D(uLampGlow,lampUv-vec2(side,0.)).g,texture2D(uLampGlow,lampUv+vec2(0.,side)).g-texture2D(uLampGlow,lampUv-vec2(0.,side)).g);
  vec3 from=normalize(vec3(toward/(glow.g+.02)*2.2,clamp((9.-height)/7.,-.8,1.)).xzy);
  // Direct light on the side that faces the lamp, and a softer return from the lit road and walls.
  irradiance+=glow*PI*reach*(1.05*max(dot(lampN,from),0.)+.34);
  #endif
 }
}
#endif
`+chunk.lights_fragment_end;
// Every lit built-in material gets the shared uniforms, whatever else it customises.
const clone=T.UniformsUtils.clone;
T.UniformsUtils.clone=((source:Record<string,T.IUniform>)=>{const u=clone(source) as Record<string,T.IUniform>;if(source.directionalLights){u.uStreetLight=streetLight.map;u.uStreetRect=streetLight.rect;u.uLampGlow=lampGlow.map;u.uLampRect=lampGlow.rect;u.uLampGround=lampGlow.ground;}return u;}) as typeof T.UniformsUtils.clone;

const COMMON=`uniform sampler2D field,ground;uniform vec3 rect,sun;varying vec2 vUv;
 float land(vec2 p){return texture2D(ground,p).r;}
 float roof(vec2 p){float v=texture2D(field,p).r;return v>.002?v*640.-60.:-999.;}`;
const quadVertex='varying vec2 vUv;void main(){vUv=uv;gl_Position=vec4(position.xy,0.,1.);}';
const pass=(fragmentShader:string,uniforms:Record<string,T.IUniform>)=>new FullScreenQuad(new T.ShaderMaterial({vertexShader:quadVertex,fragmentShader,uniforms,depthTest:false,depthWrite:false}));
const target=(type:T.TextureDataType)=>{const t=new T.WebGLRenderTarget(SIZE,SIZE,{type,depthBuffer:false});t.scissorTest=true;return t;};
export class StreetLight{
 private uniforms={field:cityField.map,ground:{value:null as T.Texture|null},rect:{value:new T.Vector3()},sun:{value:new T.Vector3()},sunlit:{value:null as T.Texture|null}};
 private heights=new Float32Array(GRID*GRID);private ground:T.DataTexture;
 private sunlit?:T.WebGLRenderTarget;private maps:T.WebGLRenderTarget[]=[];private front=0;private step=-1;private baked?:T.Texture;private version=-1;private sunAt=new T.Vector3();private goal=new T.Vector3();
 private sunPass?:FullScreenQuad;private lightPass?:FullScreenQuad;
 constructor(){this.ground=new T.DataTexture(new Uint16Array(GRID*GRID),GRID,GRID,T.RedFormat,T.HalfFloatType);this.ground.minFilter=this.ground.magFilter=T.LinearFilter;this.uniforms.ground.value=this.ground;}
 private prepare(){
  this.sunlit=target(T.UnsignedByteType);this.maps=[target(T.HalfFloatType),target(T.HalfFloatType)];this.uniforms.sunlit.value=this.sunlit.texture;
  // Is the ground here in sun, and how far up do façades stay in shade?
  this.sunPass=pass(`${COMMON}void main(){float own=roof(vUv),base=max(own,land(vUv));vec2 d=normalize(sun.xz+1e-5);float climb=sun.y/max(length(sun.xz),.05),block=0.;
   for(int i=1;i<=28;i++){float t=float(i)*(2.+.22*float(i));vec2 q=vUv+d*t/rect.z;block=max(block,roof(q)-base-climb*t);}
   gl_FragColor=vec4(1.-smoothstep(-.5,1.5,block),clamp(block/64.,0.,1.),0.,1.);}`,this.uniforms);
  this.lightPass=pass(`${COMMON}uniform sampler2D sunlit;void main(){
   float own=roof(vUv),base=max(own,land(vUv)),sky=0.,bounce=0.,tall=0.;
   for(int k=0;k<16;k++){float a=(float(k)+.5)*.3926991;vec2 d=vec2(cos(a),sin(a));float slope=0.,near=0.,lit=0.,seen=0.;vec2 hit=vUv;
    for(int i=1;i<=14;i++){float t=float(i)*(1.4+.32*float(i));vec2 q=vUv+d*t/rect.z;float r=roof(q),s=(r-base-1.)/t;
     if(r<-900.){if(slope<.12){float w=1./(1.+t*.22);lit+=texture2D(sunlit,q).r*w;seen+=w;}}
     else if(s>slope){if(slope<.12){hit=vUv+d*max(t-3.,0.)/rect.z;near=1.;}slope=s;tall=max(tall,min(r-base,90.));}}
    float covered=slope*slope/(1.+slope*slope);sky+=1.-covered;
    // Façades that face the sun light the street; the part above the shadow line counts even when the pavement is dark.
    vec2 sh=texture2D(sunlit,hit).rg;float facing=max(dot(-d,normalize(sun.xz+1e-5)),0.);
    bounce+=near*covered*facing*max(sh.r,.65*(1.-smoothstep(.0,.5,sh.g)))*.34;
    bounce+=(seen>0.?lit/seen:0.)*.05*sun.y;}
   gl_FragColor=vec4(sky/16.,bounce/16.,base,max(tall,3.));}`,this.uniforms);
 }
 /** Call once per frame before the scene is drawn. */
 update(renderer:T.WebGLRenderer,toSun:T.Vector3,strength:number,height:(x:number,z:number)=>number){
  const on=cityField.on.value>0;streetLight.rect.value.w=on&&this.baked?strength:0;if(!on)return;
  this.goal.copy(toSun).normalize();const field=cityField.map.value,moved=field!==this.baked||field.version!==this.version||this.goal.distanceTo(this.sunAt)>.04;
  if(this.step<0){if(!moved)return;if(!this.sunlit)this.prepare();
   this.baked=field;this.version=field.version;this.sunAt.copy(this.goal);const r=cityField.rect.value;this.uniforms.rect.value.copy(r);this.uniforms.sun.value.copy(this.goal);
   const data=this.ground.image.data as unknown as Uint16Array;for(let j=0;j<GRID;j++)for(let i=0;i<GRID;i++){this.heights[j*GRID+i]=height(r.x+((i+.5)/GRID-.5)*r.z,r.y+((j+.5)/GRID-.5)*r.z);data[j*GRID+i]=T.DataUtils.toHalfFloat(this.heights[j*GRID+i]);}
   this.ground.needsUpdate=true;this.step=0;}
  const previous=renderer.getRenderTarget(),auto=renderer.autoClear;renderer.autoClear=false;
  const back=this.maps[1-this.front],lighting=this.step>=STRIPS,strip=this.step%STRIPS,out=lighting?back:this.sunlit!,tall=SIZE/STRIPS;
  out.scissor.set(0,strip*tall,SIZE,tall);renderer.setRenderTarget(out);(lighting?this.lightPass:this.sunPass)!.render(renderer);
  renderer.setRenderTarget(previous);renderer.autoClear=auto;
  if(++this.step<STRIPS*2)return;
  this.step=-1;this.front=1-this.front;streetLight.map.value=back.texture;const r=this.uniforms.rect.value;streetLight.rect.value.set(r.x,r.y,r.z,strength);
 }
}
