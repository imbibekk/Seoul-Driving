import * as T from 'three';
import {lyingSnowGLSL} from './lying-snow';
import {worldStyle} from './world-style';
export type SnowRest='car'|'branch'|'roof'|'slope'|'giwa'|'hedge';
/** How level a surface must be before snow stays (from, to), and how thickly it covers. 'slope' skips dead-level faces, which are often indoor floors. */
const REST:Record<SnowRest,[number,number,number]>={car:[.42,.86,.94],branch:[.35,.8,.85],roof:[.3,.6,.88],slope:[.3,.6,.88],giwa:[.3,.6,.9],hedge:[.25,.8,.92]};
/** Lets lying snow rest on the upper faces of a material. Colours and lamps underneath are unchanged when there is no snow. */
export function settleSnow<M extends T.Material>(material:M,rest:SnowRest):M{
 const before=material.onBeforeCompile.bind(material),key=material.customProgramCacheKey.bind(material),[from,to,most]=REST[rest];
 material.onBeforeCompile=(s,r)=>{before(s,r);s.uniforms.uSettled=worldStyle.snow;
  s.vertexShader='varying vec3 vSettled;\n'+s.vertexShader.replace('#include <project_vertex>',`#include <project_vertex>
   vec4 settled=vec4(transformed,1.);
   #ifdef USE_INSTANCING
   settled=instanceMatrix*settled;
   #endif
   vSettled=(modelMatrix*settled).xyz;`);
  s.fragmentShader='uniform float uSettled;varying vec3 vSettled;\n'+(s.fragmentShader.includes('float lsHash(')?'':lyingSnowGLSL)+s.fragmentShader.replace('#include <normal_fragment_maps>',`#include <normal_fragment_maps>
  ${rest==='hedge'?`{// Clipped foliage: leaf-sized light and dark, gaps between shoots, and a surface that is never quite smooth.
   vec3 hp=vSettled;vec2 ha=vec2(hp.x+hp.z*.31,hp.y*1.3+hp.z*.77),hb=hp.xz*1.07+hp.y*.41;float hx=max(length(dFdx(hp)),length(dFdy(hp))),leaf=1.-smoothstep(.008,.05,hx),clump=1.-smoothstep(.08,.4,hx);
   float l0=lsNoise(ha*34.)*.5+lsNoise(hb*41.)*.5,c0=lsNoise(ha*7.)*.5+lsNoise(hb*8.)*.5;
   diffuseColor.rgb*=mix(1.,.45+1.1*smoothstep(.25,.75,l0),leaf)*mix(1.,.62+.76*c0,clump);diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*vec3(1.35,1.18,.7),smoothstep(.5,.8,c0)*.5);
   normal=normalize(normal+(viewMatrix*vec4(l0-.5,lsNoise(hb*29.+7.)-.5,lsNoise(ha*31.+3.)-.5,0.)).xyz*.9*leaf);roughnessFactor=1.;}`:''}
  if(uSettled>.001){
   ${rest==='roof'||rest==='giwa'?`// Tiled roofs are modelled as two-sided sheets, so the side in view decides, not the stored normal.
   // Measured from the camera, because world metres are too coarse for this far across the city.
   vec3 sheet=normalize(cross(dFdx(vViewPosition),dFdy(vViewPosition)));float level=dot(sheet,normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz))*sign(dot(sheet,vViewPosition));`:'float level=dot(normalize(normal),normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz));'}vec2 sq=vSettled.xz+vSettled.y*.37;
   float ragged=lsNoise(sq*${rest==='car'?'5.':rest==='branch'||rest==='hedge'?'9.':'1.3'})*.6+lsNoise(sq*${rest==='car'?'17.':rest==='branch'||rest==='hedge'?'31.':'5.'})*.4;
   float lay=uSettled*smoothstep(${from.toFixed(2)},${to.toFixed(2)},level+(ragged-.5)*.28)*${most.toFixed(2)}${rest==='slope'?'*(1.-smoothstep(.985,.997,level))':''};
   float shade=1.;
   ${rest==='giwa'?`// Snow fills the channels between the rows of round cover tiles; the rows stand proud, thinly dusted and dark along their lee side.
   float row=vMapUv.x*4.,cap=fract(row),seen=1.-smoothstep(.25,.9,fwidth(row));
   float proud=smoothstep(.60,.70,cap)*(1.-smoothstep(.93,1.,cap)),lee=smoothstep(.58,.66,cap)*(1.-smoothstep(.70,.80,cap));
   lay*=1.-mix(.16,proud*(.32+.5*ragged)+lee*.3,seen);shade=1.-mix(.04,.22*lee,seen);`:''}
   diffuseColor.rgb=mix(diffuseColor.rgb,shade*vec3(.84,.865,.91)*(.9+.12*ragged),lay);roughnessFactor=mix(roughnessFactor,.92,lay);metalnessFactor*=1.-lay;
  }`).replace('#include <lights_physical_fragment>',`#include <lights_physical_fragment>
  #ifdef USE_CLEARCOAT
  if(uSettled>.001)material.clearcoat*=1.-uSettled*smoothstep(${from.toFixed(2)},${to.toFixed(2)},dot(normalize(normal),normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz)));
  #endif`);};
 material.customProgramCacheKey=()=>key()+'-settled-'+rest;return material;
}
const parked=new WeakMap<T.Material,T.Material>();
/** A copy for cars that have stood through the snowfall; the ones being driven keep the original. */
export function snowedIn<M extends T.Material>(material:M):M{let m=parked.get(material) as M|undefined;if(!m){m=material.clone() as M;m.onBeforeCompile=material.onBeforeCompile;m.customProgramCacheKey=material.customProgramCacheKey;settleSnow(m,'car');parked.set(material,m);}return m;}
