import * as T from 'three';
import {texture} from './materials';
import {groundSeason} from './natural-ground';
import {inside} from './simulation';
import type {TreeInstance} from './trees';
import {styleMaterial} from './world-style';

/** Expose soil around accepted trunks. The lawn meshes themselves clip
 * the blend at the edge of the paving and keep it off the walking aisle. */
export function kyoboPlanting(rings:number[][][]){
 const points=rings.map(r=>r.map(([x,z])=>({x,z})));
 const bounds=new T.Box2();
 for(const ring of points)for(const p of ring)bounds.expandByPoint(new T.Vector2(p.x,p.z));
 const origin=bounds.min,span=bounds.getSize(new T.Vector2());
 const width=Math.max(1,Math.ceil(span.x*8)),height=Math.max(1,Math.ceil(span.y*8));
 const bytes=new Uint8Array(width*height);
 const mask=new T.DataTexture(bytes,width,height,T.RedFormat);
 mask.minFilter=mask.magFilter=T.LinearFilter;mask.needsUpdate=true;
 let previous='';
 const setTrees=(trees:readonly TreeInstance[])=>{
  const inSoil=trees.filter(p=>!p.pit&&p.x>=origin.x&&p.z>=origin.y&&p.x<=bounds.max.x&&p.z<=bounds.max.y&&points.some(r=>inside(p,r)));
  const signature=inSoil.map(p=>[p.x,p.z,p.radius].join(',')).join('/');
  if(signature===previous)return;
  previous=signature;bytes.fill(0);
  for(const tree of inSoil){
   const radius=T.MathUtils.clamp(tree.radius*.34,.49,1.5);
   const x0=Math.floor((tree.x-origin.x-radius)/span.x*width),x1=Math.ceil((tree.x-origin.x+radius)/span.x*width);
   const z0=Math.floor((tree.z-origin.y-radius)/span.y*height),z1=Math.ceil((tree.z-origin.y+radius)/span.y*height);
   for(let z=Math.max(0,z0);z<Math.min(height,z1);z++)for(let x=Math.max(0,x0);x<Math.min(width,x1);x++){
    const dx=origin.x+(x+.5)*span.x/width-tree.x,dz=origin.y+(z+.5)*span.y/height-tree.z;
    const weight=1-T.MathUtils.smoothstep(Math.hypot(dx,dz)/radius,.28,1);
    bytes[z*width+x]=Math.max(bytes[z*width+x],Math.round(255*weight));
   }
  }
  mask.needsUpdate=true;
 };
 const grass=texture('grass_ground_albedo',true),soil=texture('brown_mud_leaves_01_albedo',true);
 const material=styleMaterial(new T.MeshStandardMaterial({map:grass,roughness:1}),{surface:true,snowy:true,lampGain:.24});
 const styled=material.onBeforeCompile,styleKey=material.customProgramCacheKey();
 material.onBeforeCompile=(shader,renderer)=>{
  styled.call(material,shader,renderer);
  Object.assign(shader.uniforms,{soilScan:{value:soil},treeWells:{value:mask},wellBounds:{value:new T.Vector4(origin.x,origin.y,span.x,span.y)},seasonGrass:groundSeason.grass});
  shader.fragmentShader='uniform sampler2D soilScan,treeWells;uniform vec4 wellBounds;uniform vec3 seasonGrass;\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace('#include <map_fragment>',`
   vec2 p=vSeoulWorld.xz;
   vec3 turf=texture2D(map,p/2.51).rgb;
   vec3 soil=texture2D(soilScan,mat2(.8,-.6,.6,.8)*p/1.3).rgb;
   float grassValue=dot(turf,vec3(.2126,.7152,.0722));
   float localTint=clamp((turf.g-turf.r)*2.,-.24,.2);
   vec3 seasonal=seasonGrass*(.25+3.0*grassValue)*(1.+vec3(-.3,.5,-.2)*localTint);
   float wear=texture2D(treeWells,(p-wellBounds.xy)/wellBounds.zw).r;
   float edge=clamp(wear+(grassValue-.16)*1.25,0.,1.);
   diffuseColor.rgb=mix(seasonal,soil*.80,smoothstep(.08,.88,edge)*smoothstep(0.,.18,wear));`);
 };
 material.customProgramCacheKey=()=> styleKey+'-kyobo-planted-strips-v1';
 return {material,setTrees};
}
