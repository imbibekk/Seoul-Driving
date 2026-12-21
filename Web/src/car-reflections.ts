import * as T from 'three';

// Five street-level captures looking in every direction. The southmost
// panorama occupies the first (top) row of the texture.
const probes=[[22,475],[24,362],[15,230],[13,76],[11,-70]];
export function routeReflection(x:number,z:number,daylight:number,out:T.Vector3){
 let i=0;
 while(i<probes.length-2&&z<probes[i+1][1])i++;
 const [ax,az]=probes[i],[bx,bz]=probes[i+1];
 const t=T.MathUtils.clamp((az-z)/(az-bz),0,1);
 const distance=Math.hypot(x-T.MathUtils.lerp(ax,bx,t),z-T.MathUtils.lerp(az,bz,t));
 return out.set(i,t,daylight*(1-T.MathUtils.smoothstep(distance,18,65)));
}

let ready=false,streetMap:T.Texture|undefined;
function routeMap(){
 if(streetMap)return streetMap;
 const map=new T.TextureLoader().load('./materials/sejong-reflections.webp',()=>{ready=true;});
 map.colorSpace=T.SRGBColorSpace;map.flipY=false;map.wrapS=T.RepeatWrapping;
 map.generateMipmaps=false;map.minFilter=T.LinearFilter;
 streetMap=map;return map;
}

export function carReflections(paint:T.MeshPhysicalMaterial,glass:T.MeshPhysicalMaterial,glassStrength=.86,fleet=false){
 const sample={value:new T.Vector3()},map=routeMap();
 for(const [material,strength] of [[paint,.24],[glass,glassStrength]] as const){
  material.onBeforeCompile=shader=>{
   shader.uniforms.seoulStreetMap={value:map};shader.uniforms.seoulProbe=sample;
   if(fleet){
    shader.vertexShader='attribute vec3 fleetProbe; varying vec3 seoulProbe;\n'+shader.vertexShader;
    shader.vertexShader=shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n seoulProbe=fleetProbe;');
   }
   shader.fragmentShader='uniform sampler2D seoulStreetMap;\n'+(fleet?'varying':'uniform')+' vec3 seoulProbe;\n'+shader.fragmentShader;
   shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`
    if(seoulProbe.z>.001){
     vec3 reflected=inverseTransformDirection(reflect(-normalize(vViewPosition),normal),viewMatrix);
     vec2 uv=equirectUv(reflected);
     // Half of one texel within a 256-pixel panorama row.
     uv.y=clamp(1.-uv.y,.5/256.,1.-.5/256.);
     vec2 atlasUV=vec2(uv.x,(seoulProbe.x+uv.y)/5.);
     vec3 local=mix(texture2D(seoulStreetMap,atlasUV).rgb,texture2D(seoulStreetMap,atlasUV+vec2(0.,.2)).rgb,seoulProbe.y);
     float grazing=1.-clamp(dot(normalize(vViewPosition),normal),0.,1.);
     float reflection=${strength.toFixed(2)}*(.14+.74*grazing*grazing)*seoulProbe.z;
     outgoingLight=mix(outgoingLight,local,reflection);
    }
    #include <opaque_fragment>`);
  };
  material.customProgramCacheKey=()=>`seoul-sedan-reflection-${strength}-${fleet}`;
 }
 return (x:number,z:number,daylight:number)=>routeReflection(x,z,ready?daylight:0,sample.value);
}

// The paint and glass of each instanced car must sample the same street as
// that car, even when the driver looks across the junction at another block.
export function trafficReflections(paint:T.MeshPhysicalMaterial,glass:T.MeshPhysicalMaterial,capacity:number){
 const cells=new T.InstancedBufferAttribute(new Float32Array(capacity*3),3).setUsage(T.DynamicDrawUsage);
 const sample=carReflections(paint,glass,.96,true);
 return {
  bind(g:T.BufferGeometry,material:T.Material){
   if(material===paint||material===glass)g.setAttribute('fleetProbe',cells);
  },
  set(slot:number,x:number,z:number,daylight:number){
   const p=sample(x,z,daylight);cells.setXYZ(slot,p.x,p.y,p.z);cells.needsUpdate=true;
  }
 };
}
