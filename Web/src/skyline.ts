import {footprintLightKey,windowLightingGLSL} from './window-lighting';
import * as T from 'three';
import {wideFile} from './startup';
import type {Terrain} from './terrain';
import {worldStyle} from './world-style';
/** Distant OSM massing: intentionally simplified, replaced by detailed footprints in loaded tiles. */
export async function makeSkyline(terrain:Terrain){
 const response=await wideFile('seoul-skyline');if(!response.ok)throw Error('Distant skyline unavailable');const rows=await response.json() as number[][];
 const material=new T.MeshStandardMaterial({color:'#a0a5a8',roughness:.85});const mesh=new T.Group(),matrix=new T.Matrix4(),colour=new T.Color();mesh.name='skyline';
 // Undersides are never seen.
 const box=new T.BoxGeometry(1,1,1),faces=[...box.index!.array].filter((_,i)=>i<18||i>=24);
 const squares=new Map<string,number[][]>();for(const row of rows){const k=Math.floor(row[0]/4000)+'_'+Math.floor(row[1]/4000);let list=squares.get(k);if(!list)squares.set(k,list=[]);list.push(row);}
 for(const list of squares.values()){const geometry=box.clone();geometry.setIndex(faces);const part=new T.InstancedMesh(geometry,material,list.length),plans=new Float32Array(list.length*3);
 list.forEach(([x,z,w,d,h,key,datum,rate],i)=>{const base=terrain.height(x,z);plans.set([key??footprintLightKey(x,z),datum??base+.3,rate??Math.max(1,Math.round(h/3.6))/Math.max(.3,h-.3)],i*3);matrix.makeScale(w,h,d);matrix.setPosition(x,base+h/2,z);part.setMatrixAt(i,matrix);part.setColorAt(i,colour.setHSL(.56,.035,.48+(i%7)*.025));});geometry.setAttribute('windowPlan',new T.InstancedBufferAttribute(plans,3));part.computeBoundingSphere();part.castShadow=part.receiveShadow=false;mesh.add(part);}
 const regions=Array.from({length:25},()=>new T.Vector4(1e9,1e9,1e9,1e9));
 material.onBeforeCompile=shader=>{shader.uniforms.loadedRegions={value:regions};shader.uniforms.uSkyNight=worldStyle.night;shader.vertexShader='attribute vec3 windowPlan;varying vec3 vWindowPlan;uniform vec4 loadedRegions[25];varying vec3 vSkyWorld;varying vec3 vSkyNormal;\n'+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvWindowPlan=windowPlan;vSkyWorld=(modelMatrix*instanceMatrix*vec4(transformed,1.0)).xyz;vSkyNormal=normalize(mat3(modelMatrix*instanceMatrix)*objectNormal);');
  shader.fragmentShader='varying vec3 vWindowPlan;uniform float uSkyNight;varying vec3 vSkyWorld;varying vec3 vSkyNormal;\n'+windowLightingGLSL+shader.fragmentShader.replace('#include <emissivemap_fragment>',`#include <emissivemap_fragment>
  if(abs(vSkyNormal.y)<.5){
   float along=dot(vSkyWorld.xz,windowTangent(vSkyNormal));
   vec2 cell=vec2(along/3.2,(vSkyWorld.y-vWindowPlan.y)*vWindowPlan.z),uv=fract(cell);
   float pane=step(.18,uv.x)*step(uv.x,.82)*step(.22,uv.y)*step(uv.y,.82),aa=clamp(1.-length(fwidth(cell))*2.6,0.,1.);
   pane=mix(.384,pane,aa);
   diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.10,.13,.15),pane*.5*(1.-uSkyNight));diffuseColor.rgb*=mix(1.,.35,uSkyNight);
   if(uSkyNight>.001)totalEmissiveRadiance+=nightWindow(vSkyWorld,vSkyNormal,vWindowPlan,normalize(cameraPosition-vSkyWorld))*pane*uSkyNight;
  }`);shader.vertexShader=shader.vertexShader.replace('#include <project_vertex>',`#include <project_vertex>
vec2 center=instanceMatrix[3].xz;
for(int i=0;i<25;i++){vec4 r=loadedRegions[i];if(center.x>=r.x&&center.y>=r.y&&center.x<r.z&&center.y<r.w)gl_Position=vec4(2.,2.,2.,1.);}`);};
 return {mesh,setTiles:(bounds:number[][])=>regions.forEach((r,i)=>r.fromArray(bounds[i]||[1e9,1e9,1e9,1e9]))};
}
