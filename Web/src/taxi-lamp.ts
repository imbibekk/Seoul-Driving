import * as T from 'three';
import {busHead,busFaceMaterial,busPassenger,busRiderMaterial} from './bus-heads';
import {worldStyle} from './world-style';

export const TAXI_ORANGE='#c87a50';
let lens:T.MeshStandardMaterial|undefined;
function lampMaterial(){
 if(lens)return lens;
 const canvas=document.createElement('canvas');canvas.width=512;canvas.height=128;
 const c=canvas.getContext('2d')!;
 c.fillStyle='#f0eee3';c.fillRect(0,0,512,128);c.textAlign='center';c.textBaseline='middle';
 c.font='bold 78px sans-serif';c.fillStyle='#18537b';c.fillText('서 울',128,69);
 c.fillStyle='#284352';c.font='bold 73px sans-serif';c.fillText('TAXI',384,69);
 c.fillStyle='#242b30';c.fillRect(0,121,512,7);
 const map=new T.CanvasTexture(canvas);map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;
 lens=new T.MeshStandardMaterial({map,emissiveMap:map,emissive:'#ffffff',roughness:.42});
 lens.onBeforeCompile=shader=>{
  shader.uniforms.taxiNight=worldStyle.night;
  shader.vertexShader='attribute float available; varying float taxiAvailable;\n'+shader.vertexShader;
  shader.vertexShader=shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n taxiAvailable=available;');
  shader.fragmentShader='uniform float taxiNight;varying float taxiAvailable;\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace('#include <emissivemap_fragment>','#include <emissivemap_fragment>\n totalEmissiveRadiance*=taxiAvailable*(.18+.74*taxiNight);');
 };
 return lens;
}
export function taxiLamps(limit:number){
 const pos:number[]=[],uv:number[]=[],idx:number[]=[];
 // Five rings form a shallow gasket and a tapered moulded lens. UVs are
 // viewed from outside each face so the Hangul and Latin lettering read forward.
 const rings=[[.303,.140,1.568],[.312,.144,1.587],[.305,.142,1.598],[.247,.102,1.753],[.228,.091,1.765]];
 function corner(x:number,z:number){return [[-x+.035,-z],[x-.035,-z],[x,-z+.034],[x,z-.034],[x-.035,z],[-x+.035,z],[-x,z-.034],[-x,-z+.034]];}
 for(let k=1;k<rings.length;k++){
  const [x0,z0,y0]=rings[k-1],[x1,z1,y1]=rings[k],a=corner(x0,z0),b=corner(x1,z1);
  for(let side=0;side<8;side++){
   const next=(side+1)%8,i=pos.length/3;
   for(const [point,y] of [[a[side],y0],[b[side],y1],[a[next],y0],[b[next],y1]] as [number[],number][]){
    const [x,z]=point;pos.push(x,y,z-.03);
    if(k===1)uv.push(.004,.02);
    else if(side===0||side===4){const front=side===0;uv.push((front?.25:.75)+(front?-x:x)*.79,.09+(y-1.587)*4.8);}
    else uv.push(.005,.78);
   }
   idx.push(i,i+1,i+2,i+2,i+1,i+3);
  }
 }
 const [x,z,y]=rings[rings.length-1],base=pos.length/3;
 for(const [xx,zz] of corner(x,z)){pos.push(xx,y,zz-.03);uv.push(.005,.78);}
 for(let j=1;j<7;j++)idx.push(base,base+j+1,base+j);
 const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(pos,3));g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.setIndex(idx);g.computeVertexNormals();
 g.setAttribute('available',new T.InstancedBufferAttribute(new Float32Array(limit),1).setUsage(T.DynamicDrawUsage));
 const mesh=new T.InstancedMesh(g,lampMaterial(),limit);mesh.count=0;mesh.frustumCulled=false;mesh.castShadow=true;mesh.name='Seoul taxi roof lamps';return mesh;
}
export function taxiPaint(id:number){return Math.floor(id/6)%4===1?'#c2c8cb':TAXI_ORANGE;}
export function taxiStatus(id:number){
 return (['vacant','reserved','occupied'] as const)[Math.floor(id/6)%3];
}
export function addTaxiLamp(mesh:T.InstancedMesh,matrix:T.Matrix4,id:number){
 const i=mesh.count++,light=mesh.geometry.getAttribute('available');
 light.setX(i,Number(taxiStatus(id)==='vacant'));light.needsUpdate=true;mesh.setMatrixAt(i,matrix);
}
export function taxiPassenger(scene:T.Scene,capacity:number){
 const head=busHead(3),cloth=new T.MeshStandardMaterial({color:'#546279',roughness:.94});
 const native=busPassenger(1);
 const torso=new T.SphereGeometry(1,14,9).scale(.202,.18,.112).translate(.382,1.114,.448);
 const shapes:T.InstancedMesh[]=[native?new T.InstancedMesh(native.scale(.88,.88,.88).translate(.385,.70,.44),busRiderMaterial,capacity):new T.InstancedMesh(torso,cloth,capacity)];
 if(native){head?.dispose();}
 else if(head)shapes.push(new T.InstancedMesh(head.scale(.94,.94,.94).rotateY(-.15).translate(.385,1.211,.44),busFaceMaterial,capacity));
 else shapes.push(new T.InstancedMesh(new T.SphereGeometry(1,14,10).scale(.10,.13,.105).translate(.385,1.36,.44),cloth,capacity));
 for(const mesh of shapes){mesh.name='Taxi rear passenger';mesh.count=0;mesh.frustumCulled=false;mesh.receiveShadow=true;scene.add(mesh);}
 return shapes;
}
let statusMaterial:T.MeshBasicMaterial|undefined;
export function taxiDisplays(capacity:number){
 if(!statusMaterial){
  const canvas=document.createElement('canvas');canvas.width=256;canvas.height=64;
  const c=canvas.getContext('2d')!;c.fillStyle='#101714';c.fillRect(0,0,256,64);
  c.textAlign='center';c.textBaseline='middle';c.font='bold 54px sans-serif';
  c.fillStyle='#ff402b';c.fillText('빈차',64,34);c.fillStyle='#4ce77a';c.fillText('예약',192,34);
  for(let x=0;x<256;x+=4){c.fillStyle='rgba(10,17,13,.26)';c.fillRect(x,0,1,64);}
  const map=new T.CanvasTexture(canvas);map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;
  statusMaterial=new T.MeshBasicMaterial({map,toneMapped:false});
  statusMaterial.onBeforeCompile=s=>{
   s.vertexShader='attribute float reserved; attribute float distant; varying vec2 taxiDisplayState;\n'+s.vertexShader;
   s.vertexShader=s.vertexShader.replace('#include <begin_vertex>',`#include <begin_vertex>
    taxiDisplayState=vec2(reserved,distant);
    if(distant>.5)transformed.z=-1.22+(transformed.y-1.04)*(.80/.52)-.006;`);
   s.fragmentShader='varying vec2 taxiDisplayState;\n'+s.fragmentShader;
   s.fragmentShader=s.fragmentShader.replace('#include <map_fragment>',`#include <map_fragment>
    if(taxiDisplayState.y>.5)diffuseColor.rgb=mix(vec3(.46,.022,.009),vec3(.019,.40,.074),taxiDisplayState.x);`);
   s.vertexShader=s.vertexShader.replace('#include <uv_vertex>','#include <uv_vertex>\n vMapUv.x=(clamp(uv.x,.01,.99)+reserved)*.5;');
  };
 }
 const geo=new T.PlaneGeometry(.31,.105).rotateY(Math.PI).translate(.25,1.413,-.535);
 geo.setAttribute('distant',new T.InstancedBufferAttribute(new Float32Array(capacity),1).setUsage(T.DynamicDrawUsage));
 geo.setAttribute('reserved',new T.InstancedBufferAttribute(new Float32Array(capacity),1).setUsage(T.DynamicDrawUsage));
 const mesh=new T.InstancedMesh(geo,statusMaterial,capacity);mesh.name='Taxi windshield displays';mesh.frustumCulled=false;mesh.count=0;return mesh;
}
export function addTaxiDisplay(mesh:T.InstancedMesh,matrix:T.Matrix4,id:number,distant=false){
 if(taxiStatus(id)==='occupied')return;
 const i=mesh.count++,flag=mesh.geometry.getAttribute('reserved');
 const detail=mesh.geometry.getAttribute('distant');detail.setX(i,Number(distant));detail.needsUpdate=true;
 flag.setX(i,Number(taxiStatus(id)==='reserved'));flag.needsUpdate=true;
 mesh.setMatrixAt(i,matrix);mesh.instanceMatrix.needsUpdate=true;
}
