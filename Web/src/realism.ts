import * as T from 'three';
/**
 * Scene-wide light transport shared by every built-in material. Imported before any material compiles.
 *
 * - The sun uses two shadow ranges: a fine one around the player and a coarse one for distant blocks. The second
 *   light adds no energy. It only supplies the shadow map that takes over where the fine range ends.
 * - Fog is exponential height fog with forward scattering toward the sun, driven by the existing near/far values.
 */
const chunk=T.ShaderChunk as unknown as Record<string,string>;
const COORD='vDirectionalShadowCoord',near=`getShadow(directionalShadowMap[0],directionalLightShadows[0].shadowMapSize,directionalLightShadows[0].shadowIntensity,directionalLightShadows[0].shadowBias,directionalLightShadows[0].shadowRadius,${COORD}[0])`,
 far=`getShadow(directionalShadowMap[1],directionalLightShadows[1].shadowMapSize,directionalLightShadows[1].shadowIntensity,directionalLightShadows[1].shadowBias,directionalLightShadows[1].shadowRadius,${COORD}[1])`;
export function cascadeChunk(source:string){
 const open=source.indexOf('#if ( NUM_DIR_LIGHTS > 0 ) && defined( RE_Direct )'),close=source.indexOf('#pragma unroll_loop_end',open);
 if(open<0||close<0)throw new Error('Unexpected Three.js light chunk');
 const end=source.indexOf('#endif',close)+'#endif'.length,original=source.slice(open,end);
 return source.slice(0,open)+`#if defined( RE_Direct ) && defined( USE_SHADOWMAP ) && NUM_DIR_LIGHT_SHADOWS == 2
 {
  getDirectionalLightInfo( directionalLights[0], directLight );
  if(receiveShadow&&dot(geometryNormal,directLight.direction)>0.){
   vec3 cq=abs(${COORD}[0].xyz/${COORD}[0].w-.5)*2.;
   float outer=smoothstep(.82,.98,max(cq.x,cq.y)),lit=1.;
   if(outer<1.)lit=${near};
   if(outer>0.)lit=mix(lit,${far},outer);
   directLight.color*=lit;
  }
  RE_Direct( directLight, geometryPosition, geometryNormal, geometryViewDir, geometryClearcoatNormal, material, reflectedLight );
 }
#else
${original}
#endif`+source.slice(end);
}
chunk.lights_fragment_begin=cascadeChunk(chunk.lights_fragment_begin);
chunk.fog_pars_vertex=chunk.fog_pars_vertex.replace('varying float vFogDepth;','varying float vFogDepth;\n varying vec3 vFogView;');
chunk.fog_vertex=chunk.fog_vertex.replace('vFogDepth = - mvPosition.z;','vFogDepth = - mvPosition.z;\n vFogView = mvPosition.xyz;');
chunk.fog_pars_fragment=chunk.fog_pars_fragment.replace('varying float vFogDepth;','varying float vFogDepth;\n varying vec3 vFogView;');
chunk.fog_fragment=`#ifdef USE_FOG
 #ifdef FOG_EXP2
  float fogFactor=1.-exp(-fogDensity*fogDensity*vFogDepth*vFogDepth);
  gl_FragColor.rgb=mix(gl_FragColor.rgb,fogColor,fogFactor);
 #else
 {
  // Optical depth through air that thins with height. fogFar keeps its meaning as the distance where detail is lost.
  float hazeLength=length(vFogView),rise=(vec4(vFogView,0.)*viewMatrix).y/420.;
  float thin=abs(rise)>.001?(1.-exp(-rise))/rise:1.-rise*.5;
  float depth=2.3/fogFar*hazeLength*thin*exp(-max(cameraPosition.y,0.)/420.);
  float fogFactor=1.-exp(-depth);
  fogFactor=max(fogFactor,smoothstep(fogFar*.8,fogFar*1.6,hazeLength));
  vec3 inscatter=fogColor;
  #if (defined(STANDARD)||defined(LAMBERT)||defined(PHONG))&&NUM_DIR_LIGHTS>0
   float toward=max(dot(normalize(vFogView),directionalLights[0].direction),0.);
   inscatter+=directionalLights[0].color*(.035*pow(toward,4.)+.06*pow(toward,24.));
  #endif
  gl_FragColor.rgb=mix(gl_FragColor.rgb,inscatter,fogFactor);
 }
 #endif
#endif`;

const right=new T.Vector3(),up=new T.Vector3(),forward=new T.Vector3(),snapped=new T.Vector3(),worldUp=new T.Vector3(0,1,0);
/** Moves a shadow light in whole texels so stationary shadow edges do not crawl as the player drives. */
export function aimShadow(light:T.DirectionalLight,centre:T.Vector3,offset:T.Vector3){
 const cam=light.shadow.camera,texel=(cam.right-cam.left)/light.shadow.mapSize.x;
 forward.copy(offset).normalize();right.crossVectors(worldUp,forward).normalize();up.crossVectors(forward,right);
 const a=Math.round(centre.dot(right)/texel)*texel,b=Math.round(centre.dot(up)/texel)*texel;
 snapped.copy(right).multiplyScalar(a).addScaledVector(up,b).addScaledVector(forward,centre.dot(forward));
 light.position.copy(snapped).add(offset);light.target.position.copy(snapped);light.target.updateMatrixWorld();
}
/** Coarse companion shadow for the skyline. Refreshed only when the player or sun has moved enough to matter. */
export class DistantShadow{
 readonly light=new T.DirectionalLight('#000000',0);private at=new T.Vector3(Infinity,0,0);private offset=new T.Vector3();private revision=-1;private refreshed=0;
 constructor(scene:T.Scene,size=2048,reach=850){const l=this.light,c=l.shadow.camera;l.castShadow=true;l.shadow.mapSize.set(size,size);c.left=c.bottom=-reach;c.right=c.top=reach;c.near=1;c.far=3600;l.shadow.bias=-.0006;l.shadow.normalBias=1.1;l.shadow.autoUpdate=false;scene.add(l,l.target);}
 update(centre:T.Vector3,offset:T.Vector3,revision:number,now:number){
  const o=offset.clone().setLength(1800),moved=this.at.distanceTo(centre)>60||this.offset.distanceTo(o)>12;
  if(!moved&&revision===this.revision&&now-this.refreshed<4000)return;
  if(now-this.refreshed<250)return;
  this.at.copy(centre);this.offset.copy(o);this.revision=revision;this.refreshed=now;aimShadow(this.light,centre,o);this.light.shadow.needsUpdate=true;
 }
}
/** Lens and film response before tone mapping: gentle sharpening, contrast, split tone and vignette. */
export const FilmShader={name:'SeoulFilm',uniforms:{tDiffuse:{value:null as T.Texture|null},texel:{value:new T.Vector2()},strength:{value:1},night:{value:0}},
 vertexShader:'varying vec2 vUv;void main(){vUv=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
 fragmentShader:`uniform sampler2D tDiffuse;uniform vec2 texel;uniform float strength,night;varying vec2 vUv;
 vec3 tap(vec2 o){vec3 c=max(texture2D(tDiffuse,vUv+o*texel).rgb,0.);return c/(1.+c);}
 void main(){
  vec3 c=tap(vec2(0.)),n=tap(vec2(0.,1.)),s=tap(vec2(0.,-1.)),e=tap(vec2(1.,0.)),w=tap(vec2(-1.,0.));
  vec3 lo=min(c,min(min(n,s),min(e,w))),hi=max(c,max(max(n,s),max(e,w)));
  c=clamp(c+(4.*c-n-s-e-w)*.11*strength,lo,hi);c=c/max(1.-c,.0005);
  float luma=dot(c,vec3(.2126,.7152,.0722));
  // Contrast pivots on middle grey in log space, so highlights keep their colour and shadows do not clip.
  float graded=.18*pow(max(luma,.00001)/.18,1.+.03*strength);c*=graded/max(luma,.00001);
  c=mix(vec3(graded),c,1.+.01*strength);
  c*=mix(vec3(.965,.995,1.05),vec3(1.025,1.,.965),smoothstep(.03,.7,graded));
  vec2 q=vUv-.5;c*=1.-strength*.3*smoothstep(.16,.62,dot(q,q)*1.25);
  gl_FragColor=vec4(c,1.);
 }`};

/** Rolls the sky photograph so its sun sits at the scene sun's azimuth, takes the scene sun's height from the photograph, and
 * caps the disc: the directional light already carries that energy and would otherwise be counted twice. */
export function alignSky(sky:T.DataTexture,sun:T.Vector3){
 const {width:w,height:h}=sky.image as {width:number;height:number},data=sky.image.data as unknown as Uint16Array;let best=-1,at=0;
 for(let i=0;i<w*h;i++){const v=data[i*4]+data[i*4+1]+data[i*4+2];if(v>best){best=v;at=i;}}
 const u=(at%w+.5)/w,row=Math.floor(at/w),target=Math.atan2(sun.z,sun.x)/(2*Math.PI)+.5,shift=((Math.round((target-u)*w)%w)+w)%w,cap=T.DataUtils.toHalfFloat(14);
 const line=new Uint16Array(w*4);
 for(let y=0;y<h;y++){const start=y*w*4;line.set(data.subarray(start,start+w*4));data.set(line.subarray((w-shift)*4),start);data.set(line.subarray(0,(w-shift)*4),start+shift*4);}
 // Winter air over Seoul is paler than the photograph's, and clipping the disc avoids counting the sun twice.
 const from=T.DataUtils.fromHalfFloat,to=T.DataUtils.toHalfFloat;
 for(let i=0;i<data.length;i+=4){const r=from(Math.min(data[i],cap)),g=from(Math.min(data[i+1],cap)),b=from(Math.min(data[i+2],cap)),l=r*.2126+g*.7152+b*.0722;data[i]=to(r+(l-r)*.34);data[i+1]=to(g+(l-g)*.34);data[i+2]=to(b+(l-b)*.34);}
 const up=sky.flipY?1:-1,elevation=up*(.5-(row+.5)/h)*Math.PI,flat=Math.hypot(sun.x,sun.z);
 if(elevation>.2&&elevation<1.3)sun.y=Math.tan(elevation)*flat;
 sky.needsUpdate=true;return {shift,elevation};
}
