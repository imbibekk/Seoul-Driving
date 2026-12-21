import * as T from 'three';
import type {Road} from './city';
import {addRoadFilm} from './wet-road';
import {appendJongnoRoad} from './jongno-junction';
import {appendSajikRoad} from './sajik-junction';

const minX=-96,minZ=-200,width=192,depth=768,pixelsPerMetre=2;

export function overlapsBoulevard(bounds:T.Box3){
 return bounds.min.x<minX+width&&bounds.max.x>minX&&bounds.min.z<minZ+depth&&bounds.max.z>minZ;
}

/** Each channel stays fixed to the mapped road as tiles and cameras move.
 * Red bounds the photographed boulevard finish. Green follows likely wheel paths. */
function roadMask(roads:Road[]){
 const canvas=document.createElement('canvas');
 canvas.width=width*pixelsPerMetre;canvas.height=depth*pixelsPerMetre;
 const ctx=canvas.getContext('2d')!;
 ctx.fillStyle='black';ctx.fillRect(0,0,canvas.width,canvas.height);
 ctx.scale(pixelsPerMetre,pixelsPerMetre);ctx.translate(-minX,-minZ);
 const streets=roads.filter(r=>r.name==='세종대로'&&r.width>=7&&!r.bridge&&(r.layer??0)===0&&r.points.length>=2);
 ctx.lineCap='round';ctx.lineJoin='round';ctx.strokeStyle='#ff0000';
 for(const r of streets){
  ctx.beginPath();r.points.forEach(([x,z],i)=>i?ctx.lineTo(x,z):ctx.moveTo(x,z));
  ctx.lineWidth=r.width;ctx.stroke();
 }
 // Use the same triangles as the through-junction surfaces, including the
 // narrow join between the mapped carriageways. Avoid painting wheel paths across turns.
 const junction={asphalt:[] as number[],white:[] as number[],yellow:[] as number[],blue:[] as number[]};
 appendJongnoRoad(junction,()=>0);appendSajikRoad(junction,()=>0);
 ctx.globalCompositeOperation='source-over';ctx.fillStyle='#ff0000';ctx.beginPath();
 for(let i=0;i<junction.asphalt.length;i+=9){
  const p=junction.asphalt;ctx.moveTo(p[i],p[i+2]);ctx.lineTo(p[i+3],p[i+5]);ctx.lineTo(p[i+6],p[i+8]);ctx.closePath();
 }
 ctx.fill('nonzero');
 // Draw a continuous track through bends. Per-channel max keeps a tile/way
 // boundary or a shared endpoint from darkening the same track twice.
 ctx.globalCompositeOperation='lighten';ctx.strokeStyle='#008000';ctx.lineWidth=.78;
 for(const r of streets){
  const points=r.points.filter((p,i,list)=>i===0||Math.hypot(p[0]-list[i-1][0],p[1]-list[i-1][1])>.001);
  if(points.length<2)continue;
  const normals=points.slice(1).map(([x,z],i)=>{
   const dx=x-points[i][0],dz=z-points[i][1],len=Math.hypot(dx,dz);return [-dz/len,dx/len];
  });
  const lanes=Math.max(2,r.lanes||Math.round(r.width/3.3));
  for(let lane=0;lane<lanes;lane++)for(const tyre of [-.79,.79]){
   const off=(lane+.5)*r.width/lanes-r.width/2+tyre;ctx.beginPath();
   points.forEach(([x,z],i)=>{
    const a=normals[Math.max(0,i-1)],b=normals[Math.min(i,normals.length-1)];
    const factor=off/Math.max(.5,1+a[0]*b[0]+a[1]*b[1]);
    const px=x+(a[0]+b[0])*factor,pz=z+(a[1]+b[1])*factor;
    if(i===0)ctx.moveTo(px,pz);else ctx.lineTo(px,pz);
   });ctx.stroke();
  }
 }
 const tex=new T.CanvasTexture(canvas);tex.flipY=false;tex.colorSpace=T.NoColorSpace;
 return tex;
}

export function boulevardAsphalt(base:T.MeshStandardMaterial,roads:Road[]){
 const material=base.clone(),loader=new T.TextureLoader();
 function load(file:string,color:boolean){
  const t=loader.load('./materials/'+file+'.webp');t.wrapS=t.wrapT=T.RepeatWrapping;
  t.anisotropy=8;if(color)t.colorSpace=T.SRGBColorSpace;return t;
 }
 const mask=roadMask(roads),grain=load('sejong-asphalt',true),surface=load('sejong-asphalt-surface',false);
 material.name='Sejong-daero asphalt';
 material.onBeforeCompile=(shader,renderer)=>{
  base.onBeforeCompile(shader,renderer);
  Object.assign(shader.uniforms,{boulevardMask:{value:mask},boulevardGrain:{value:grain},boulevardSurface:{value:surface}});
  shader.fragmentShader=shader.fragmentShader.replace('#include <common>',`#include <common>
   uniform sampler2D boulevardMask,boulevardGrain,boulevardSurface;`)
   .replace('diffuseColor *= sampledDiffuseColor;',`
    vec2 metres=vSeoulWorld.xz;
    vec2 maskUv=(metres-vec2(${minX}.,${minZ}.))/vec2(${width}.,${depth}.);
    vec2 margin=min(maskUv,1.-maskUv)*vec2(${width}.,${depth}.);
    vec2 route=texture2D(boulevardMask,maskUv).rg;
    float fresh=route.r*smoothstep(0.,12.,min(margin.x,margin.y));
    float track=route.g*fresh;
    vec2 stoneUv=metres/2.1;
    vec3 stones=texture2D(boulevardGrain,stoneUv).rgb;
    stones=max(vec3(.007),(stones-vec3(.060))*1.38+vec3(.060));
    vec3 roadDetail=texture2D(boulevardSurface,stoneUv).rgb;
    float tone=mix(.94,1.07,roadNoise(metres*.044));
    sampledDiffuseColor.rgb=mix(sampledDiffuseColor.rgb,stones*2.65*tone*(1.-.105*track),fresh);
    diffuseColor *= sampledDiffuseColor;`)
   .replace('#include <roughnessmap_fragment>',T.ShaderChunk.roughnessmap_fragment.replace('roughnessFactor *= texelRoughness.g;',
    'roughnessFactor *= mix(texelRoughness.g, mix(.74,1.,roadDetail.b)-.06*track,fresh);'))
   .replace('#include <normal_fragment_maps>',T.ShaderChunk.normal_fragment_maps.replace('mapN.xy *= normalScale;',`
     vec2 pebble=(roadDetail.rg*2.-1.)*.63;
     mapN=normalize(mix(mapN, vec3(pebble,sqrt(max(.001,1.-dot(pebble,pebble)))),fresh));
     mapN.xy *= normalScale;`));
 };
 material.customProgramCacheKey=()=>base.customProgramCacheKey()+'-sejong-grain-v1';
 addRoadFilm(material,true);
 return material;
}
