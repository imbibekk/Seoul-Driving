import * as T from 'three';
import {Reflector} from 'three/addons/objects/Reflector.js';

// The starter boulevard is flat. Clip just above its highest paint so the
// underside of a crossing cannot hide the scene from the reflected camera.
const filmY=.254;
export const roadFilm={
 map:{value:null as T.Texture|null},projection:{value:new T.Matrix4()},amount:{value:0}
};
export function filmStrength(wet:number,snow:number){
 return T.MathUtils.smoothstep(wet,.10,.88)*(1-T.MathUtils.smoothstep(snow,.04,.70));
}
export function canReflectRoad(eye:T.Vector3,overview:boolean,film:number){
 return !overview&&film>.001&&eye.y>filmY+.05&&eye.y<45&&eye.x> -115&&eye.x<115&&eye.z> -215&&eye.z<590;
}

export class WetRoadReflection{
 private mirror?:Reflector;
 private group=new T.Group();
 private last=-Infinity;
 private hidden:T.Object3D[]=[];
 private bounds=new T.Sphere();
 private eye=new T.Vector3();
 private direction=new T.Quaternion();
 draws=0;
 update(renderer:T.WebGLRenderer,scene:T.Scene,camera:T.PerspectiveCamera,overview:boolean,detailed:boolean,film:number,weather:T.Object3D){
  if(!canReflectRoad(camera.position,overview,film)){
   roadFilm.amount.value=0;this.last=-Infinity;return;
  }
  const now=performance.now();
  if(!this.mirror){
   this.mirror=new Reflector(new T.BufferGeometry(),{multisample:0});
   this.mirror.position.y=filmY;this.mirror.rotation.x=-Math.PI/2;this.mirror.updateMatrixWorld();
   const texture=this.mirror.getRenderTarget().texture;
   texture.generateMipmaps=true;texture.minFilter=T.LinearMipmapLinearFilter;
  }
  const mirror=this.mirror,target=mirror.getRenderTarget();
  const maxSide=detailed?640:400,scale=Math.min(1,maxSide/Math.max(renderer.domElement.width,renderer.domElement.height));
  const w=Math.max(1,Math.round(renderer.domElement.width*scale)),h=Math.max(1,Math.round(renderer.domElement.height*scale));
  const resized=w!==target.width||h!==target.height;
  const cut=this.eye.distanceToSquared(camera.position)>.04||this.direction.angleTo(camera.quaternion)>.03;
  roadFilm.amount.value=film;
  // The film is reprojected each frame, so a moving view tolerates a slightly older image. Only a jump redraws at once.
  const jumped=this.eye.distanceToSquared(camera.position)>100||this.direction.angleTo(camera.quaternion)>.35;
  if(!resized&&!jumped&&now-this.last<(cut?(detailed?40:60):(detailed?70:110)))return;
  target.setSize(w,h);
  camera.updateMatrixWorld();
  // Never sample the texture currently attached to the framebuffer, even on
  // clipped road triangles. Falling rain is drawn only in the player's view.
  roadFilm.map.value=null;roadFilm.amount.value=0;
  const visible=weather.visible;weather.visible=false;
  const previousTarget=renderer.getRenderTarget(),xr=renderer.xr.enabled,shadow=renderer.shadowMap.autoUpdate;
  try{
   scene.traverseVisible(o=>{
    if(!(o instanceof T.Mesh))return;
    const m=o.material as T.Material;
    // Road receivers are already below the oblique near plane. Omit those
    // draws and distant tree batches, whose crowns are sub-pixel in the film.
    let omit=o.userData.omitWetReflection||m.userData?.sharedRoad;
    if(!omit&&o.frustumCulled){
     const sphere=o instanceof T.InstancedMesh?o.boundingSphere:o.geometry.boundingSphere;
     if(sphere){this.bounds.copy(sphere).applyMatrix4(o.matrixWorld);omit=this.bounds.distanceToPoint(camera.position)>390;}
    }
    if(omit){this.hidden.push(o);o.visible=false;}
   });
   mirror.onBeforeRender(renderer,scene,camera,mirror.geometry,mirror.material as T.Material,this.group);
   roadFilm.projection.value.multiplyMatrices(mirror.camera.projectionMatrix,mirror.camera.matrixWorldInverse);
   roadFilm.map.value=target.texture;roadFilm.amount.value=film;
   this.last=now;this.eye.copy(camera.position);this.direction.copy(camera.quaternion);this.draws++;
  }finally{
   for(const o of this.hidden)o.visible=true;
   this.hidden.length=0;
   weather.visible=visible;renderer.xr.enabled=xr;renderer.shadowMap.autoUpdate=shadow;
   if(renderer.getRenderTarget()!==previousTarget)renderer.setRenderTarget(previousTarget);
  }
 }
}

export function addRoadFilm(material:T.MeshStandardMaterial,asphalt:boolean){
 const previous=material.onBeforeCompile.bind(material),key=material.customProgramCacheKey.bind(material);
 const coverage=asphalt?'fresh':'0.38*(1.-smoothstep(.04,.09,abs(vSeoulWorld.y-.22)))';
 material.onBeforeCompile=(shader,renderer)=>{
  previous(shader,renderer);
  Object.assign(shader.uniforms,{wetRoadView:roadFilm.map,wetRoadProjection:roadFilm.projection,wetRoadAmount:roadFilm.amount});
  shader.fragmentShader=shader.fragmentShader.replace('#include <common>',`#include <common>
   uniform sampler2D wetRoadView;
   uniform mat4 wetRoadProjection;
   uniform float wetRoadAmount;`).replace('#include <opaque_fragment>',`
   if(wetRoadAmount>.001){
    vec4 projected=wetRoadProjection*vec4(vSeoulWorld.x,${filmY},vSeoulWorld.z,1.);
    vec3 eyeRay=cameraPosition-vSeoulWorld;
    vec2 uv=projected.xy/max(.001,projected.w)*.5+.5;
    float edge=min(min(uv.x,uv.y),min(1.-uv.x,1.-uv.y));
    float weight=wetRoadAmount*(${coverage})*smoothstep(.002,.035,edge)
      *(1.-smoothstep(80.,160.,length(eyeRay)))*step(.001,projected.w);
    if(weight>.001){
     // Rough aggregate breaks up the water film. Distant shopfronts and their
     // lights read as broad shapes while nearby tyres stay anchored.
     float grazing=1.-clamp(eyeRay.y/max(length(eyeRay),.01),0.,1.);
     ${asphalt?`float broad=roadNoise(vSeoulWorld.xz*vec2(.34,.19));
     float film=clamp(.30+.39*broad+.19*track+.19*(1.-roadDetail.b),.16,.83);
     vec2 offset=(roadDetail.rg-.5)*.011;`:`float film=.53;
     vec2 offset=vec2(0.);`}
     float lod=.65+(1.-film)*1.0;
     vec2 vertical=vec2(0.,.0012+.0022*grazing);
     vec3 reflected=.50*textureLod(wetRoadView,uv+offset,lod).rgb
       +.25*(textureLod(wetRoadView,uv+offset-vertical,lod).rgb+textureLod(wetRoadView,uv+offset+vertical,lod).rgb);
     outgoingLight=mix(outgoingLight,reflected,weight*film*(.0204+.9796*pow(grazing,5.)));
    }
   }
   #include <opaque_fragment>`);
 };
 material.customProgramCacheKey=()=>key()+'-wet-film-'+coverage;
}
