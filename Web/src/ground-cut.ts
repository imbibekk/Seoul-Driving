import * as T from 'three';
import {roofed,type Tunnels} from './tunnels';
/**
 * Opens the terrain above cuttings. A texture around the player holds, per half metre, the heights between which ground and surface
 * roads are left out: from just above the sunken road to just above the terrain. Bridges over the cutting stay.
 */
const SIZE=1536,STEP=.5,none=T.DataUtils.toHalfFloat(-2000);
const data=new Uint16Array(SIZE*SIZE*2).fill(none);
const map=new T.DataTexture(data,SIZE,SIZE,T.RGFormat,T.HalfFloatType);map.minFilter=map.magFilter=T.NearestFilter;map.generateMipmaps=false;
const uniforms={uCut:{value:map},uCutBox:{value:new T.Vector3(1e6,1e6,1/(SIZE*STEP))}};
let filled:[number,number][]=[];
export function cutGround<M extends T.Material>(material:M):M{
 if(material.userData.cutGround)return material;material.userData.cutGround=true;
 const before=material.onBeforeCompile.bind(material),key=material.customProgramCacheKey.bind(material);
 material.onBeforeCompile=(shader,renderer)=>{before(shader,renderer);Object.assign(shader.uniforms,uniforms);
  shader.vertexShader='varying vec3 vCutWorld;\n'+shader.vertexShader.replace('#include <project_vertex>','#include <project_vertex>\n vCutWorld=(modelMatrix*vec4(transformed,1.)).xyz;');
  shader.fragmentShader='varying vec3 vCutWorld;uniform sampler2D uCut;uniform vec3 uCutBox;\n'+shader.fragmentShader.replace('#include <clipping_planes_fragment>',`#include <clipping_planes_fragment>
  {vec2 cutUv=(vCutWorld.xz-uCutBox.xy)*uCutBox.z;if(all(greaterThan(cutUv,vec2(0.)))&&all(lessThan(cutUv,vec2(1.)))){vec2 cut=textureLod(uCut,cutUv,0.).rg;if(vCutWorld.y>cut.r&&vCutWorld.y<cut.g)discard;}}`);};
 material.customProgramCacheKey=()=>key()+'|cut';return material;
}
let cx=Infinity,cz=Infinity;
/** Moves the opened area along with the player. Returns true when it changed. */
export function updateGroundCut(tunnels:Tunnels,p:{x:number;z:number},ground:(x:number,z:number)=>number,force=false){
 if(!force&&Math.abs(p.x-cx)<140&&Math.abs(p.z-cz)<140)return false;
 cx=Math.round(p.x);cz=Math.round(p.z);const x0=cx-SIZE*STEP/2,z0=cz-SIZE*STEP/2,strips=tunnels.near(p,SIZE*STEP/2+40);
 if(!strips.length&&!filled.length){uniforms.uCutBox.value.set(x0,z0,1/(SIZE*STEP));return false;}
 for(const [a,b] of filled)data.fill(none,a,b);filled=[];
 for(const s of strips){const D=tunnels.depth(s),reach=s.half+.35;
  for(let i=1;i<s.points.length;i++){const a=s.points[i-1],b=s.points[i],covered=roofed(s,Math.min(D[i-1],D[i]));if(covered||Math.max(D[i-1],D[i])<.12)continue;
   const dx=b[0]-a[0],dz=b[1]-a[1],l=dx*dx+dz*dz||1,ax=Math.max(0,Math.floor((Math.min(a[0],b[0])-reach-x0)/STEP)),bx=Math.min(SIZE-1,Math.ceil((Math.max(a[0],b[0])+reach-x0)/STEP)),az=Math.max(0,Math.floor((Math.min(a[1],b[1])-reach-z0)/STEP)),bz=Math.min(SIZE-1,Math.ceil((Math.max(a[1],b[1])+reach-z0)/STEP));
   for(let j=az;j<=bz;j++){let from=-1,to=-1;for(let k=ax;k<=bx;k++){const x=x0+(k+.5)*STEP,z=z0+(j+.5)*STEP,u=((x-a[0])*dx+(z-a[1])*dz)/l;if(u<-.02&&i>1||u>1.02&&i<s.points.length-1||u<0&&i===1||u>1&&i===s.points.length-1)continue;const t=Math.max(0,Math.min(1,u));if(Math.hypot(a[0]+dx*t-x,a[1]+dz*t-z)>reach)continue;
     const at=(j*SIZE+k)*2,low=T.DataUtils.toHalfFloat(a[2]+(b[2]-a[2])*t+.09),high=T.DataUtils.toHalfFloat(ground(x,z)+1.1);data[at]=low;data[at+1]=high;if(from<0)from=at;to=at+2;}
    if(from>=0)filled.push([from,to]);}}}
 uniforms.uCutBox.value.set(x0,z0,1/(SIZE*STEP));map.needsUpdate=true;return true;
}
