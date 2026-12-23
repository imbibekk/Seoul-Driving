import * as T from 'three';
import {splitMesh} from './split-mesh';
import {NATURAL_GROUND_HEAD,naturalGroundBody,addSeasonUniforms,finishNaturalGround} from './natural-ground';
export type HorizonData={x0:number;z0:number;step:number;cols:number;rows:number;values:number[];baseline:number};
/** Coarse terrain beyond the city limit, so the ring of mountains around the Seoul basin stands on the horizon.
 * Inside the mapped city bounds the mesh drops below the detailed landscape so the two never fight. */
export function makeHorizon(d:HorizonData,inner:number[]){const [ix0,iz0,ix1,iz1]=inner;
 const g=new T.PlaneGeometry((d.cols-1)*d.step,(d.rows-1)*d.step,d.cols-1,d.rows-1);g.rotateX(-Math.PI/2);const p=g.getAttribute('position'),cx=d.x0+(d.cols-1)*d.step/2,cz=d.z0+(d.rows-1)*d.step/2;
 for(let n=0;n<p.count;n++){const i=n%d.cols,j=Math.floor(n/d.cols),x=p.getX(n)+cx,z=p.getZ(n)+cz,inside=x>ix0+150&&x<ix1-150&&z>iz0+150&&z<iz1-150;
  // Lowland and river beyond the city stay flat grey-green; the land falls away by Earth curvature (~8 m at 11 km, 160 m at 45 km).
  const dist=Math.hypot(x,z),curve=dist*dist/(2*6371000);p.setY(n,(d.values[j*d.cols+i]-d.baseline)-curve-(inside?40:3));}
 g.computeVertexNormals();
 const mat=new T.MeshStandardMaterial({color:'#6d8b60',roughness:1});
 mat.onBeforeCompile=shader=>{addSeasonUniforms(shader);shader.vertexShader='varying vec3 vHorizonWorld;\n'+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvHorizonWorld=(modelMatrix*vec4(transformed,1.0)).xyz;');
  shader.fragmentShader='varying vec3 vHorizonWorld;\n'+NATURAL_GROUND_HEAD+'\n'+shader.fragmentShader.replace('#include <normal_fragment_maps>','#include <normal_fragment_maps>\n'+naturalGroundBody('vHorizonWorld',true));shader.fragmentShader=finishNaturalGround(shader.fragmentShader);};
 mat.customProgramCacheKey=()=>'horizon-natural';
 const mesh=new T.Mesh(g,mat);mesh.position.set(cx,0,cz);mesh.receiveShadow=false;mesh.renderOrder=-1;return splitMesh(mesh,15000);}
