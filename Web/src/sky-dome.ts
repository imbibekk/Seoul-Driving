import * as T from 'three';
/** Gradient sky for hazy, dusty and overcast days: zenith → horizon haze, plus a diffuse glow around the sun. */
export class SkyDome{
 readonly mesh:T.Mesh;
 readonly uniforms={zenith:{value:new T.Color()},horizon:{value:new T.Color()},sunColor:{value:new T.Color()},sunDir:{value:new T.Vector3(0,1,0)},glow:{value:.3}};
 constructor(){
  const material=new T.ShaderMaterial({uniforms:this.uniforms,side:T.BackSide,depthWrite:false,fog:false,toneMapped:false,
   vertexShader:`varying vec3 vDir;void main(){vDir=normalize(position);vec4 p=projectionMatrix*modelViewMatrix*vec4(position,1.);gl_Position=p.xyww;}`,
   fragmentShader:`uniform vec3 zenith,horizon,sunColor,sunDir;uniform float glow;varying vec3 vDir;
   void main(){vec3 d=normalize(vDir);float h=clamp(d.y,0.,1.);vec3 c=mix(horizon,zenith,pow(h,.55));
    float s=max(dot(d,normalize(sunDir)),0.);c+=sunColor*(pow(s,8.)*.35+pow(s,600.)*2.)*glow;
    c=mix(c,horizon*.8,smoothstep(0.,-.25,d.y));gl_FragColor=vec4(c,1.);
    #include <colorspace_fragment>
   }`});
  this.mesh=new T.Mesh(new T.SphereGeometry(14000,32,16),material);this.mesh.frustumCulled=false;this.mesh.renderOrder=-10;this.mesh.visible=false;
 }
 /** Colours are sRGB triplets (0–1). */
 set(zenith:number[],horizon:number[],sunColor:number[],sunDir:T.Vector3,glow:number){const u=this.uniforms;u.zenith.value.setRGB(zenith[0],zenith[1],zenith[2],T.SRGBColorSpace);u.horizon.value.setRGB(horizon[0],horizon[1],horizon[2],T.SRGBColorSpace);u.sunColor.value.setRGB(sunColor[0],sunColor[1],sunColor[2],T.SRGBColorSpace);u.sunDir.value.copy(sunDir);u.glow.value=glow;}
}
