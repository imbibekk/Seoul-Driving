import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';

// Draw a prefix and two pairs of digits. A small shared atlas can display
// thousands of fictional numbers without repainting a texture in traffic.
const columns=16,rows=8,commercialStart=108;
let plateMaterial:T.MeshStandardMaterial|undefined;
export function plateGroups(id:number,commercial:boolean){
 const number=1000+((id*157+4861)%9000);
 return [commercial?(commercialStart+id%8):(100+id%8),Math.floor(number/100),number%100];
}
function material(){
 if(plateMaterial)return plateMaterial;
 const canvas=document.createElement('canvas');canvas.width=columns*80;canvas.height=rows*56;
 const ctx=canvas.getContext('2d')!;
 ctx.fillStyle='white';ctx.fillRect(0,0,canvas.width,canvas.height);
 ctx.fillStyle='#171b1c';ctx.textAlign='center';ctx.textBaseline='middle';
 for(let i=0;i<116;i++){
  const x=i%columns*80,y=Math.floor(i/columns)*56;
  if(i<100){
   ctx.font='bold 47px sans-serif';const digits=String(i).padStart(2,'0');
   ctx.fillText(digits[0],x+21,y+30);ctx.fillText(digits[1],x+59,y+30);
  }else if(i<commercialStart){
   ctx.font='bold 40px sans-serif';ctx.fillText((112+i-100)+'가',x+40,y+30,73);
  }else{
   ctx.font='bold 21px sans-serif';ctx.fillText('서',x+11,y+18,18);ctx.fillText('울',x+11,y+38,18);
   ctx.font='bold 45px sans-serif';ctx.fillText((31+i-commercialStart)+'사',x+50,y+30,58);
  }
 }
 const map=new T.CanvasTexture(canvas);map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;
 plateMaterial=new T.MeshStandardMaterial({map,roughness:.43});
 plateMaterial.onBeforeCompile=shader=>{
  shader.vertexShader='attribute vec3 plateCells; attribute float platePart;\n'+shader.vertexShader;
  shader.vertexShader=shader.vertexShader.replace('#include <uv_vertex>',`#include <uv_vertex>
   float cell=platePart<.5?plateCells.x:platePart<1.5?plateCells.y:plateCells.z;
   vMapUv=(vec2(mod(cell,16.),7.-floor(cell/16.))+mix(vec2(.008),vec2(.992),uv))/vec2(16.,8.);`);
 };
 return plateMaterial;
}
const yellow=new T.Color('#efb637'),privatePlate=new T.Color('#e0e4df');
export class TrafficPlates {
 readonly mesh:T.InstancedMesh;
 private cells:T.InstancedBufferAttribute;
 constructor(scene:T.Scene,capacity:number,frontZ:number){
  const parts:T.BufferGeometry[]=[];
  for(const front of [true,false]){
   let left=-.26;
   for(const [i,width] of [.232,.144,.144].entries()){
    const g=new T.PlaneGeometry(width,.13).translate(left+width/2,0,0);
    g.setAttribute('platePart',new T.Float32BufferAttribute([i,i,i,i],1));
    if(front)g.rotateY(Math.PI);
    g.translate(0,front?.55:.524,front?frontZ:2.314);parts.push(g);left+=width;
   }
  }
  const geometry=mergeGeometries(parts);parts.forEach(p=>p.dispose());
  this.cells=new T.InstancedBufferAttribute(new Float32Array(capacity*3),3).setUsage(T.DynamicDrawUsage);
  geometry.setAttribute('plateCells',this.cells);
  this.mesh=new T.InstancedMesh(geometry,material(),capacity);
  this.mesh.instanceMatrix.setUsage(T.DynamicDrawUsage);this.mesh.count=0;this.mesh.frustumCulled=false;
  this.mesh.name='Sedan registration plates';scene.add(this.mesh);
 }
 reset(){this.mesh.count=0;}
 add(pose:T.Matrix4,id:number,taxi:boolean){
  const i=this.mesh.count++,[prefix,first,last]=plateGroups(id,taxi);
  this.cells.setXYZ(i,prefix,first,last);this.mesh.setMatrixAt(i,pose);this.mesh.setColorAt(i,taxi?yellow:privatePlate);
 }
 finish(){this.cells.needsUpdate=this.mesh.instanceMatrix.needsUpdate=true;if(this.mesh.instanceColor)this.mesh.instanceColor.needsUpdate=true;}
}
