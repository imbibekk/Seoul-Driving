import * as T from 'three';
/** Volumetric cumulus deck (1.4–2.4 km) whose coverage follows the live cloud-cover reading and drifts with the live wind.
 * Raymarched per sky pixel with sun-ward light marching: bright sunlit tops, grey self-shadowed bases, fading into the haze. */
export class CloudLayer{
 readonly mesh:T.Mesh;
 readonly uniforms={coverage:{value:.3},time:{value:0},wind:{value:new T.Vector2(1,0)},sunDir:{value:new T.Vector3(0,1,0)},sunColor:{value:new T.Color(1,1,1)},shade:{value:new T.Color(.6,.62,.66)},horizon:{value:new T.Color(.7,.75,.8)},light:{value:1},offset:{value:new T.Vector2()}};
 constructor(){
  const material=new T.ShaderMaterial({uniforms:this.uniforms,transparent:true,depthWrite:false,fog:false,toneMapped:false,side:T.DoubleSide,
   vertexShader:`varying vec3 vWorld;void main(){vec4 w=modelMatrix*vec4(position,1.);vWorld=w.xyz;gl_Position=projectionMatrix*viewMatrix*w;}`,
   fragmentShader:`uniform float coverage,time,light;uniform vec2 wind,offset;uniform vec3 sunDir,sunColor,shade,horizon;varying vec3 vWorld;
   // Raymarched cumulus slab between 1.4 and 2.4 km: 3D value-noise fbm thresholded by live cloud cover, flat bases and rounded tops,
   // light marched toward the sun for self-shadowing (Beer–Lambert with a powder term) and a forward-scattering silver lining.
   float h3(vec3 p){p=fract(p*.3183099+.1);p*=17.;return fract(p.x*p.y*p.z*(p.x+p.y+p.z));}
   float n3(vec3 x){vec3 i=floor(x),f=fract(x);f=f*f*(3.-2.*f);
    return mix(mix(mix(h3(i),h3(i+vec3(1,0,0)),f.x),mix(h3(i+vec3(0,1,0)),h3(i+vec3(1,1,0)),f.x),f.y),mix(mix(h3(i+vec3(0,0,1)),h3(i+vec3(1,0,1)),f.x),mix(h3(i+vec3(0,1,1)),h3(i+vec3(1,1,1)),f.x),f.y),f.z);}
   const float BASE=1400.,TOP=2400.;
   float density(vec3 p,int oct){float hgt=clamp((p.y-BASE)/(TOP-BASE),0.,1.);vec3 q=p*.00042+vec3(offset.x,0.,offset.y)*1.9;
    float v=0.,a=.55;for(int i=0;i<4;i++){if(i>=oct)break;v+=a*n3(q);q=q*2.13+vec3(5.2,1.3,8.1);a*=.48;}
    float profile=smoothstep(0.,.12,hgt)*smoothstep(1.,.35,hgt);float thr=1.-coverage*.72;
    return clamp((v*profile-thr*profile*.55-thr*.42)*3.2,0.,1.);}
   void main(){vec3 ro=cameraPosition,rd=normalize(vWorld-ro);if(rd.y<.015)discard;
    float t0=max(0.,(BASE-ro.y)/rd.y),t1=(TOP-ro.y)/rd.y;t1=min(t1,t0+5200.);if(t0>26000.)discard;
    const int STEPS=20;float dt=(t1-t0)/float(STEPS),jit=fract(sin(dot(gl_FragCoord.xy,vec2(12.9898,78.233)))*43758.5453);
    float trans=1.;vec3 acc=vec3(0.);vec3 sd=normalize(sunDir);float mu=dot(rd,sd),phase=.65+.9*pow(max(mu,0.),8.);
    for(int i=0;i<STEPS;i++){vec3 p=ro+rd*(t0+(float(i)+jit)*dt);float d=density(p,3);if(d<.003)continue;
     float od=density(p+sd*110.,2)+density(p+sd*320.,2)*.8;float lit=exp(-od*2.2)*(1.-exp(-d*5.));
     float hgt=(p.y-BASE)/(TOP-BASE);vec3 c=mix(shade,sunColor*light,clamp(lit*phase*1.6,0.,1.))+shade*hgt*.18;
     float a=1.-exp(-d*dt*.0065);acc+=trans*a*c;trans*=1.-a;if(trans<.03)break;}
    float alpha=1.-trans;if(alpha<.01)discard;vec3 col=acc/max(alpha,1e-3);
    float dist=t0;col=mix(col,horizon,smoothstep(3000.,20000.,dist)*.85);alpha*=1.-smoothstep(14000.,26000.,dist);
    gl_FragColor=vec4(col,alpha);
    #include <colorspace_fragment>
   }`});
  this.mesh=new T.Mesh(new T.PlaneGeometry(40000,40000,1,1).rotateX(-Math.PI/2),material);this.mesh.frustumCulled=false;this.mesh.renderOrder=-5;this.mesh.visible=false;
 }
 /** Colours are sRGB triplets (0–1). */
 set(coverage:number,sunDir:T.Vector3,sunColor:number[],shade:number[],horizon:number[],light:number,windMs:number){const u=this.uniforms;u.coverage.value=Math.max(0,Math.min(1,coverage));u.sunDir.value.copy(sunDir);u.sunColor.value.setRGB(sunColor[0],sunColor[1],sunColor[2],T.SRGBColorSpace);u.shade.value.setRGB(shade[0],shade[1],shade[2],T.SRGBColorSpace);u.horizon.value.setRGB(horizon[0],horizon[1],horizon[2],T.SRGBColorSpace);u.light.value=light;u.wind.value.set(Math.max(1,windMs),0);}
 update(dt:number,camera:T.Vector3){this.uniforms.time.value+=dt;this.uniforms.offset.value.x+=dt*this.uniforms.wind.value.x*.00042*.5;this.mesh.position.set(camera.x,1650,camera.z);}
}
