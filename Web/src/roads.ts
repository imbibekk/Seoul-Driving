import {STRAIGHT_ARROW,LEFT_ARROW,STRAIGHT_RIGHT_ARROW} from './road-markings';
export {STRAIGHT_ARROW,LEFT_ARROW,STRAIGHT_RIGHT_ARROW} from './road-markings';
import * as T from 'three';
import {appendSajikRoad,onSajikRoad} from './sajik-junction';
import {appendJongnoRoad,inSejongJoin,inJongnoRoad} from './jongno-junction';
import {styleMaterial} from './world-style';
import {createDraper} from './drape';
import type {Road} from './city';
import {addRoadFilm} from './wet-road';
import {boulevardAsphalt,overlapsBoulevard} from './boulevard-surface';
const DIVIDED=new Set(['motorway','trunk','primary','secondary','tertiary']);
// Metre-scale ribbons retain crisp markings at eye level without larger map textures.
export function roadGeometry(roads:Road[],height:(x:number,z:number)=>number,skipCore=false,withJongno=false){
 const drape=createDraper(height);
 const asphalt:number[]=[],white:number[]=[],yellow:number[]=[],blue:number[]=[],rose:number[]=[];
 const vehicleRoads=roads.filter(r=>!['footway','path','pedestrian','cycleway','steps','bridleway'].includes(r.kind));
 const joints=new Map<string,number>();
 for(const r of vehicleRoads)for(let i=1;i<r.points.length;i++){if(Math.hypot(r.points[i][0]-r.points[i-1][0],r.points[i][1]-r.points[i-1][1])<.02)continue;for(const p of [r.points[i-1],r.points[i]]){const k=p.join(',');joints.set(k,(joints.get(k)||0)+1);}}
 function ribbon(out:number[],a:number[],b:number[],width:number,offset:number,lift:number){
  const dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz);if(len<.02)return;
  const nx=dz/len,nz=-dx/len,steps=Math.max(1,Math.ceil(len/2));
  const across=Math.max(1,Math.ceil(width/2));
  for(let n=0;n<steps;n++)for(let k=0;k<across;k++){const t0=n/steps,t1=(n+1)/steps;const point=(t:number,side:number)=>{const x=a[0]+dx*t+nx*(offset+side*width),z=a[1]+dz*t+nz*(offset+side*width);return [x,height(x,z)+lift,z];};const lo=k/across-.5,hi=(k+1)/across-.5,p=point(t0,lo),q=point(t0,hi),r=point(t1,hi),s=point(t1,lo);if(out!==asphalt){
   const x=(p[0]+r[0])/2,z=(p[2]+r[2])/2;
   if(inJongnoRoad(x,z)||onSajikRoad(x,z)||(out===yellow&&inSejongJoin(x,z,4)))continue;
  }if(skipCore&&Math.abs((p[0]+r[0])/2)<700&&Math.abs((p[2]+r[2])/2)<900)continue;drape.append(out,[p[0],p[2]],[r[0],r[2]],[q[0],q[2]],lift);drape.append(out,[p[0],p[2]],[s[0],s[2]],[r[0],r[2]],lift);}

 }
 // Convex polygon fan, wound so normals face up for the shared lit paint material.
 function fill(out:number[],pts:number[][],lift:number){if(pts.every(([x,z])=>inJongnoRoad(x,z)||onSajikRoad(x,z)))return;for(let k=1;k+1<pts.length;k++){const p=pts[0],q=pts[k],r=pts[k+1],up=(q[1]-p[1])*(r[0]-p[0])-(q[0]-p[0])*(r[1]-p[1]);if(Math.abs(up)<1e-9)continue;if(up>0)drape.append(out,p,q,r,lift);else drape.append(out,p,r,q,lift);}}
 // Shared way endpoints need an asphalt junction surface too; otherwise the underlying map shows through.
 const junctionWidths=new Map<string,number>();
 for(const road of vehicleRoads)for(const p of road.points){const k=p.join(',');if((joints.get(k)||0)>=3)junctionWidths.set(k,Math.max(junctionWidths.get(k)||0,road.width/2));}
 for(const [key,radius] of junctionWidths){const [x,z]=key.split(',').map(Number);if(skipCore&&Math.abs(x)<700&&Math.abs(z)<900)continue;for(let j=0;j<24;j++){const a=j/24*Math.PI*2,b=(j+1)/24*Math.PI*2,ax=x+Math.cos(a)*radius,az=z+Math.sin(a)*radius,bx=x+Math.cos(b)*radius,bz=z+Math.sin(b)*radius;drape.append(asphalt,[x,z],[bx,bz],[ax,az],.19);}}
 for(const road of vehicleRoads){let distance=0;
  // Along-road positions of junctions (way ends or interior shared nodes), for approach markings.
  const junctionsAt:number[]=[];{let total=0;const isJ=(p:number[])=>(joints.get(p.join(','))||0)>=3;if(isJ(road.points[0]))junctionsAt.push(0);for(let i=1;i<road.points.length;i++){const l=Math.hypot(road.points[i][0]-road.points[i-1][0],road.points[i][1]-road.points[i-1][1]);if(l<.02)continue;total+=l;if(isJ(road.points[i]))junctionsAt.push(total);}}
  const clearance=road.width*.7;
  // Round joins fill the outer wedge of bends, sharing the same world-space material coordinates.
  for(let i=1;i<road.points.length-1;i++){const [x,z]=road.points[i];if(Math.hypot(x-road.points[i-1][0],z-road.points[i-1][1])<.02||Math.hypot(x-road.points[i+1][0],z-road.points[i+1][1])<.02)continue;if(skipCore&&Math.abs(x)<700&&Math.abs(z)<900)continue;const radius=road.width/2;for(let j=0;j<16;j++){const a=j/16*Math.PI*2,b=(j+1)/16*Math.PI*2,ax=x+Math.cos(a)*radius,az=z+Math.sin(a)*radius,bx=x+Math.cos(b)*radius,bz=z+Math.sin(b)*radius;drape.append(asphalt,[x,z],[bx,bz],[ax,az],.19);}}

  for(let i=1;i<road.points.length;i++){const a=road.points[i-1],b=road.points[i],dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz);if(len<.02)continue;ribbon(asphalt,a,b,road.width,0,.19);
   // Korean convention: opposing traffic is separated by solid double yellow; a mapped divided
   // carriageway carries one solid yellow on its median (left) edge, so twin carriageways read as a pair. Bus-only lanes use blue.
   const busway=road.kind==='busway',divided=road.oneway&&DIVIDED.has(road.kind);
   if(road.width>=7||(busway&&road.width>=3)){const jointA=(joints.get(a.join(','))||0)>=3,jointB=(joints.get(b.join(','))||0)>=3,trimA=jointA?Math.min(road.width*.7,len*.4):0,trimB=jointB?Math.min(road.width*.7,len*.4):0;const point=(d:number)=>[a[0]+dx*d/len,a[1]+dz*d/len];
    const pa=point(trimA),pb=point(len-trimB);
    if(busway){for(const side of [-1,1])ribbon(blue,pa,pb,.15,side*(road.width/2-.25),.214);distance+=len;continue;}
    if(!road.oneway){ribbon(yellow,pa,pb,.15,-.17,.215);ribbon(yellow,pa,pb,.15,.17,.215);}
    else if(divided)ribbon(yellow,pa,pb,.15,road.width/2-.3,.215);
    for(const side of divided?[-1]:[-1,1])ribbon(white,pa,pb,.15,side*(road.width/2-.25),.213);
    // Korean urban lane lines: 15 cm wide, 3 m paint / 5 m gap. Approaching a junction they turn solid
    // (진로변경제한선) and each lane carries a direction arrow; two-way roads split lanes evenly per direction.
    let lanes=Math.max(2,road.lanes||Math.round(road.width/3.3));if(!road.oneway)lanes=Math.max(2,2*Math.round(lanes/2));
    const laneWidth=road.width/lanes;
    const solidZone=(forward:boolean):[number,number]|undefined=>{for(const j of junctionsAt){const lo=forward?j-clearance-30-distance:j+clearance-distance,hi=forward?j-clearance-distance:j+clearance+30-distance,a0=Math.max(lo,trimA),a1=Math.min(hi,len-trimB);if(a1>a0+.5)return [a0,a1];}return undefined;};
    for(let lane=1;lane<lanes;lane++){const offset=-road.width/2+lane*laneWidth;if(!road.oneway&&Math.abs(offset)<.6)continue;const solid=solidZone(road.oneway||offset<0);
     if(solid)ribbon(white,point(solid[0]),point(solid[1]),.15,offset,.215);
     for(let d=Math.floor((distance+trimA)/8)*8-distance;d<len-trimB;d+=8){const start=Math.max(d,trimA),end=Math.min(d+3,len-trimB);const pieces=solid?[[start,Math.min(end,solid[0])],[Math.max(start,solid[1]),end]]:[[start,end]];for(const [s0,s1] of pieces)if(s1>s0+.05)ribbon(white,point(s0),point(s1),.15,offset,.215);}}
   }distance+=len;
  }
  // Each approach lane carries a direction arrow 9 m before the junction mouth.
  if(DIVIDED.has(road.kind)&&road.width>=9&&road.kind!=='busway'){
   let lanes=Math.max(2,road.lanes||Math.round(road.width/3.3));if(!road.oneway)lanes=Math.max(2,2*Math.round(lanes/2));const laneWidth=road.width/lanes;
   const at=(target:number)=>{let total=0;for(let i=1;i<road.points.length;i++){const a=road.points[i-1],b=road.points[i],l=Math.hypot(b[0]-a[0],b[1]-a[1]);if(l<.02)continue;if(target<=total+l){const t=(target-total)/l;return {x:a[0]+(b[0]-a[0])*t,z:a[1]+(b[1]-a[1])*t,ux:(b[0]-a[0])/l,uz:(b[1]-a[1])/l};}total+=l;}return undefined;};
   for(let n=0;n<junctionsAt.length;n++)for(const forward of road.oneway?[true]:[true,false]){
    const j=junctionsAt[n],tip=forward?j-clearance-9:j+clearance+9,tail=forward?tip-5:tip+5,other=forward?junctionsAt[n-1]:junctionsAt[n+1];
    if(forward?(tail<(other??0)+(other===undefined?0:clearance+6)||tail<0):(other!==undefined&&tail>other-clearance-6))continue;
    const p=at(tip),q=at(tail);if(!p||!q)continue;
    const vx=(p.x-q.x)/5,vz=(p.z-q.z)/5,vl=Math.hypot(vx,vz);if(vl<.8)continue;// skip sharp bends
    const ux=vx/vl,uz=vz/vl,lx=uz,lz=-ux,count=road.oneway?lanes:lanes/2,sx=p.ux,sz=p.uz,nx=sz,nz=-sx;
    for(let k=0;k<count;k++){// k=0 is the leftmost (median-side) lane of this direction.
     const offset=forward?(road.oneway?road.width/2-(k+.5)*laneWidth:-(k+.5)*laneWidth):(k+.5)*laneWidth,ox=p.x+nx*offset,oz=p.z+nz*offset;
     const shape=count>=3&&k===0?LEFT_ARROW:count>=2&&k===count-1?STRAIGHT_RIGHT_ARROW:STRAIGHT_ARROW;
     for(const poly of shape)fill(white,poly.map(([s,t])=>[ox+ux*(s-5)+lx*t,oz+uz*(s-5)+lz*t]),.216);
    }}
  }
 }
 if(withJongno){appendJongnoRoad({asphalt,white,yellow,rose},height);appendSajikRoad({asphalt,white,yellow,blue},height);}
 return withJongno?{asphalt,white,yellow,blue,rose}:{asphalt,white,yellow,blue};
}
let materials:T.MeshStandardMaterial[]|undefined,wetness=0;
/** Thermoplastic paint wears unevenly under tyres: a small tiling grain map darkens and speckles the lines. */
function paintWear(){
 const n=192,data=new Uint8Array(n*n*4);let seed=7;
 const random=()=>(seed=(seed*16807)%2147483647)/2147483647;
 const grid=Array.from({length:24*24},random),blend=T.MathUtils.lerp;
 const lattice=(x:number,y:number)=>grid[(y%24)*24+x%24];
 for(let y=0;y<n;y++)for(let x=0;x<n;x++){
  const ix=x>>3,iy=y>>3,u=T.MathUtils.smoothstep((x%8)/8,0,1),v=T.MathUtils.smoothstep((y%8)/8,0,1);
  const age=blend(blend(lattice(ix,iy),lattice(ix+1,iy),u),blend(lattice(ix,iy+1),lattice(ix+1,iy+1),u),v);
  const grain=random(),chip=grain<.018+.10*age**2?.64+random()*.18:1;
  const value=Math.round(255*(.89+.10*age)*(.96+.04*random())*chip),i=(y*n+x)*4;
  data[i]=data[i+1]=data[i+2]=value;data[i+3]=255;
 }
 const map=new T.DataTexture(data,n,n);map.wrapS=map.wrapT=T.RepeatWrapping;map.colorSpace=T.SRGBColorSpace;
 map.magFilter=T.LinearFilter;map.minFilter=T.LinearMipmapLinearFilter;map.generateMipmaps=true;map.anisotropy=8;map.needsUpdate=true;return map;
}
let whitePaint:T.MeshStandardMaterial|undefined;
export function whiteRoadPaint(){
 if(!whitePaint){
  whitePaint=new T.MeshStandardMaterial({color:'#ecece3',roughness:.8,side:T.DoubleSide,map:paintWear(),polygonOffset:true,polygonOffsetFactor:-2,polygonOffsetUnits:-2});
  styleMaterial(whitePaint,{surface:true});addRoadFilm(whitePaint,false);whitePaint.userData.sharedRoad=whitePaint.userData.keepUv=true;
 }
 return whitePaint;
}
/** Rain darkens asphalt and makes it reflect the sky and street lights. */
let slush=0,pilotAsphalt:T.MeshStandardMaterial|undefined;
export function setRoadWetness(w:number,snow=slush){wetness=Math.max(0,Math.min(1,w));slush=Math.max(0,Math.min(1,snow));if(!materials)return;for(const a of pilotAsphalt?[materials[0],pilotAsphalt]:[materials[0]]){a.roughness=.96-.5*wetness;a.color.set('#aaaeb1').multiplyScalar(1-.28*wetness).lerp(new T.Color('#d4d8dc'),.35*slush);a.envMapIntensity=1+1.2*wetness;}}
export function makeRoadDetails(roads:Road[],height:(x:number,z:number)=>number=()=>0,skipCore=false,prepared?:{asphalt:number[]|Float32Array;white:number[]|Float32Array;yellow:number[]|Float32Array;blue?:number[]|Float32Array;rose?:number[]|Float32Array},withJongno=false){
 if(!materials){const asphalt=new T.MeshStandardMaterial({color:'#303438',roughness:.96,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-1,side:T.DoubleSide});
  const loader=new T.TextureLoader();const load=(name:string,color=false)=>{const t=loader.load('./materials/asphalt_02_'+name+'.jpg');t.wrapS=t.wrapT=T.RepeatWrapping;t.anisotropy=16;if(color)t.colorSpace=T.SRGBColorSpace;return t;};asphalt.color.set('#aaaeb1');asphalt.map=load('diff',true);asphalt.normalMap=load('normal');asphalt.normalScale.set(.4,.4);asphalt.roughnessMap=load('rough');
  // Real Seoul asphalt is never one flat grey: resurfacing, patching and oil staining leave broad
  // tonal variation every few tens of metres. Two octaves of world-space value noise break up tiling.
  asphalt.onBeforeCompile=shader=>{shader.fragmentShader=shader.fragmentShader.replace('#include <common>','#include <common>\nfloat roadHash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}\nfloat roadNoise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(roadHash(i),roadHash(i+vec2(1,0)),f.x),mix(roadHash(i+vec2(0,1)),roadHash(i+1.),f.x),f.y);}').replace('#include <map_fragment>',T.ShaderChunk.map_fragment.replace('vec4 sampledDiffuseColor = texture2D( map, vMapUv );','vec4 sampledDiffuseColor = mix(texture2D(map,vMapUv),texture2D(map,mat2(.73,-1.13,1.13,.73)*vMapUv+vec2(.37,.61)),.5);\n sampledDiffuseColor.rgb*=mix(.8,1.12,roadNoise(vMapUv*.085)*.65+roadNoise(vMapUv*.37+7.3)*.35);'));};
  materials=[asphalt,whiteRoadPaint(),new T.MeshStandardMaterial({color:'#e9b12d',roughness:.8,side:T.DoubleSide}),new T.MeshStandardMaterial({color:'#2f6fd0',roughness:.8,side:T.DoubleSide}),new T.MeshStandardMaterial({color:'#bd677c',roughness:.88,side:T.DoubleSide})];
  const wear=whiteRoadPaint().map;materials.forEach((m,i)=>{if(i===1)return;styleMaterial(m,{surface:true});m.userData.sharedRoad=true;if(i){addRoadFilm(m,false);m.map=wear;m.polygonOffset=true;m.polygonOffsetFactor=-2;m.polygonOffsetUnits=-2;}});
  setRoadWetness(wetness);
 }
 if(withJongno)pilotAsphalt??=boulevardAsphalt(materials[0],roads);
 const arrays=prepared||roadGeometry(roads,height,skipCore,withJongno),group=new T.Group();
 [arrays.asphalt,arrays.white,arrays.yellow,arrays.blue||[],arrays.rose||[]].forEach((positions,i)=>{if(!positions.length)return;const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(positions instanceof Float32Array?positions:new Float32Array(positions),3));const uv:number[]=[];for(let n=0;n<positions.length;n+=3)uv.push(positions[n]/2,positions[n+2]/2);g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.computeVertexNormals();let material=materials![i];
  if(i===0&&pilotAsphalt){g.computeBoundingBox();if(overlapsBoulevard(g.boundingBox!))material=pilotAsphalt;}
  const mesh=new T.Mesh(g,material);mesh.receiveShadow=true;group.add(mesh);});return group;
}
