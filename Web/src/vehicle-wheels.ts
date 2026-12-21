import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';

export type Axles={radius:number;halfTrack:number;front:number;rear:number};
export const sedanAxles:Axles={radius:.35,halfTrack:.803,front:-1.36,rear:1.38};
export const busAxles:Axles={radius:.52,halfTrack:1.09,front:-2.84,rear:3};
type Kind='sedan'|'busFront'|'busRear';
const wheelMeshes=new Map<string,T.BufferGeometry>();
const material=new T.MeshStandardMaterial({vertexColors:true,side:T.DoubleSide,roughness:.8,metalness:.05});
// The rubber and metal share a draw call. Their vertex colors also distinguish
// the dull sidewall from the brighter machined face.
material.onBeforeCompile=shader=>{
 shader.fragmentShader=shader.fragmentShader.replace('#include <roughnessmap_fragment>',
  '#include <roughnessmap_fragment>\n roughnessFactor=mix(.87,.34,smoothstep(.026,.16,vColor.r));')
 .replace('#include <metalnessmap_fragment>','#include <metalnessmap_fragment>\n metalnessFactor=.72*smoothstep(.026,.16,vColor.r);');
};
export function vehicleWheel(kind:Kind,compact=false){
 const key=kind+(compact?'-compact':'');
 const cached=wheelMeshes.get(key);if(cached)return cached;
 const car=kind==='sedan',r=car?.35:.52,w=car?.103:.135,bead=car?.224:.303;
 const parts:T.BufferGeometry[]=[];
 function add(g:T.BufferGeometry,color:string){
  const geometry=g.index?g.toNonIndexed():g;if(g!==geometry)g.dispose();
  geometry.deleteAttribute('uv');
  const tint=new T.Color(color),rgb=new Float32Array(geometry.attributes.position.count*3);
  for(let i=0;i<rgb.length;i+=3)tint.toArray(rgb,i);
  geometry.setAttribute('color',new T.BufferAttribute(rgb,3));parts.push(geometry);
 }
 // (radius, axial coordinate), revolved onto an axle pointing outwards along +X.
 function ring(section:number[][],color:string){
  add(new T.LatheGeometry(section.map(([radius,x])=>new T.Vector2(radius,x)),compact?20:48).rotateZ(-Math.PI/2),color);
 }
 function disc(radius:number,x:number,depth:number,color:string,n=28,y=0,z=0){
  add(new T.CylinderGeometry(radius,radius,depth,n).rotateZ(-Math.PI/2).translate(x,y,z),color);
 }
 const tread=compact?[[r,-w*.70],[r,w*.70]]:[[r,-w*.70],[r,-w*.41],[r*.985,-w*.38],[r,-w*.32],
  [r,-w*.04],[r*.985,0],[r,w*.05],[r,w*.34],[r*.985,w*.39],[r,w*.44],[r,w*.70]];
 ring([[bead,-w],[r*.86,-w],[r*.965,-w*.90],...tread,[r*.966,w*.90],[r*.89,w],[r*.81,w*1.045],[bead,w],[bead,-w]],'#282a2c');
 if(!compact)ring([[r*.85,w*1.020],[r*.856,w*1.04],[r*.862,w*1.020]],'#424448');
 ring([[bead*.91,w*.74],[bead*.945,w*1.08],[bead,w*1.08],[bead*1.014,w],[bead*.965,w*.66]],'#a4a9aa');
 disc(bead*.94,w*.32,.012,'#33373a');
 if(car){
  disc(.158,w*.50,.014,'#697074');
  // Five split spokes leave the recessed brake disc visible between the forks.
  for(let i=0;i<5;i++)for(const side of [-1,1]){
   const points=[],indices=[];
   for(const [rad,spread,halfWidth,depth] of [[.054,.012,.17,.116],[.112,.13,.105,.12],[.202,.209,.071,.11],[.217,.214,.067,.102]]){
    for(const x of [depth-.025,depth])for(const e of [-1,1]){
     const a=i*2*Math.PI/5+side*spread+e*halfWidth;
     points.push(x,rad*Math.cos(a),rad*Math.sin(a));
    }
   }
   for(let j=0;j<3;j++)for(const [a,b] of [[0,1],[1,3],[3,2],[2,0]]){
    const k=j*4;indices.push(k+a,k+a+4,k+b,k+b,k+a+4,k+b+4);
   }
   const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(points,3));g.setIndex(indices);g.computeVertexNormals();add(g,'#b1b7bb');
  }
  disc(.064,.112,.03,'#99a1a5');
 }else{
  const rear=kind==='busRear';
  const x=rear?.098:.169;
  ring([[.106,x-.043],[.156,x-.018],[.177,x-.014]],'#959ea2');
  ring([[.244,x-.01],[.277,x+.004],[.294,.147],[.30,.135]],'#a5adb1');
  // Recessed ventilation openings in the pressed steel wheel centre.
  const v:number[]=[],idx:number[]=[];
  for(let i=0;i<10;i++){
   const segments=compact?8:16,centre=i*Math.PI/5,start=v.length/3;
   for(let j=0;j<segments;j++){
    const t=j*Math.PI*2/segments,c=Math.cos(t),s=Math.sin(t),edge=Math.max(Math.abs(c),Math.abs(s));
    const outer=.2085+.0385*s/edge,outerAngle=centre+.1*Math.PI*c/edge;
    const inner=.2085+.027*s,innerAngle=centre+.125*c;
    v.push(x-.012,outer*Math.cos(outerAngle),outer*Math.sin(outerAngle),
     x-.013,inner*Math.cos(innerAngle),inner*Math.sin(innerAngle),
     x-.032,inner*Math.cos(innerAngle),inner*Math.sin(innerAngle));
    const k=start+j*3,n=start+((j+1)%segments)*3;
    idx.push(k,k+1,n,k+1,n+1,n,k+1,k+2,n+1,k+2,n+2,n+1);
   }
  }
  const web=new T.BufferGeometry();web.setAttribute('position',new T.Float32BufferAttribute(v,3));web.setIndex(idx);web.computeVertexNormals();add(web,'#a6adb0');
  disc(.119,x-.019,.057,'#7c858a');
  if(!rear)ring([[.001,.182],[.062,.182],[.088,.172],[.116,.163]],'#899297');
  if(rear)ring([[.001,.178],[.064,.178],[.091,.166],[.102,.145],[.111,x]],'#969da1');
 }
 const count=car?5:10,boltRing=car?.044:.143;
 for(let i=0;i<count;i++){
  const a=2*Math.PI*i/count;
  disc(car?.011:.017,car?.132:kind==='busFront'?.166:.098,.024,'#606970',6,boltRing*Math.cos(a),boltRing*Math.sin(a));
 }
 // Short black valve with a metal base, just inside the outer flange.
 disc(.009,w*1.08,.02,'#45494a',7,bead*.48,bead*.78);
 const geo=mergeGeometries(parts);parts.forEach(g=>g.dispose());wheelMeshes.set(key,geo);return geo;
}
export {material as wheelMaterial};

export function wheelSteer(curvature:number,x:number,wheelbase:number){
 return Math.max(-.77,Math.min(.77,Math.atan2(wheelbase*curvature,Math.max(.20,1-x*curvature))));
}
const tau=Math.PI*2;
export class WheelMotion{
 readonly spin=[0,0,0,0];
 curvature=0;
 private previous?:{x:number;z:number;yaw:number;frame:number};
 constructor(readonly axles:Axles){}
 advance(distance:number,turn:number){
  if(Math.abs(distance)<1e-7)return;
  const k=turn/distance,base=this.axles.rear-this.axles.front;
  this.curvature=Math.max(-Math.tan(.64)/base,Math.min(Math.tan(.64)/base,k));
  for(let i=0;i<4;i++){
   const x=(i<2?-1:1)*this.axles.halfTrack;
   const rear=1-x*this.curvature,front=i%2===0;
   this.spin[i]=(this.spin[i]-distance*(front?Math.hypot(rear,base*this.curvature):rear)/this.axles.radius)%tau;
  }
 }
 observe(p:{x:number;z:number;yaw:number},frame:number){
  const previous=this.previous;
  if(previous){
   const dx=p.x-previous.x,dz=p.z-previous.z,length=Math.hypot(dx,dz);
   if(previous.frame===frame-1&&length<5){
    const turn=Math.atan2(Math.sin(p.yaw-previous.yaw),Math.cos(p.yaw-previous.yaw)),mid=previous.yaw+turn/2;
    this.advance(length*Math.sign(dx*Math.sin(mid)-dz*Math.cos(mid)),turn);
   }else this.curvature=0;
   previous.x=p.x;previous.z=p.z;previous.yaw=p.yaw;previous.frame=frame;
  }else this.previous={x:p.x,z:p.z,yaw:p.yaw,frame};
 }
}

const flip=new T.Matrix4().makeRotationY(Math.PI);
export class TrafficWheels{
 private sets:Record<Kind,T.InstancedMesh>[];
 private states=new WeakMap<object,{motion:WheelMotion;compact:boolean}>();private frame=0;
 private steering=new T.Matrix4();private rolling=new T.Matrix4();private placed=new T.Matrix4();
 constructor(scene:T.Scene,maxCars:number,maxBuses:number){
  const batch=(kind:Kind,count:number,compact:boolean)=>{
   const mesh=new T.InstancedMesh(vehicleWheel(kind,compact),material,Math.max(1,count));
   mesh.name='Traffic wheels '+kind+(compact?' distant':'');mesh.count=0;mesh.visible=false;mesh.castShadow=mesh.receiveShadow=true;
   mesh.frustumCulled=false;mesh.instanceMatrix.setUsage(T.DynamicDrawUsage);scene.add(mesh);return mesh;
  };
  this.sets=[false,true].map(compact=>({sedan:batch('sedan',4*maxCars,compact),busFront:batch('busFront',2*maxBuses,compact),busRear:batch('busRear',2*maxBuses,compact)}));
 }
 reset(){this.frame++;for(const set of this.sets)for(const mesh of Object.values(set))mesh.count=0;}
 add(id:object,pose:{x:number;z:number;yaw:number},body:T.Matrix4,bus:boolean,distanceSq:number){
  let state=this.states.get(id);
  if(!state){
   state={motion:new WheelMotion(bus?busAxles:sedanAxles),compact:distanceSq>35**2};
   this.states.set(id,state);
  }
  // Keep the current rim when the camera hovers near the detail threshold.
  state.compact=distanceSq>(state.compact?33:37)**2;
  const motion=state.motion;
  motion.observe(pose,this.frame);
  const a=motion.axles;
  for(let i=0;i<4;i++){
   const side=i<2?-1:1,x=side*a.halfTrack,front=i%2===0;
   const mesh=this.sets[state.compact?1:0][bus?(front?'busFront':'busRear'):'sedan'];
   this.steering.makeRotationY(front?-wheelSteer(motion.curvature,x,a.rear-a.front):0);
   this.steering.setPosition(x,a.radius,front?a.front:a.rear);
   this.rolling.makeRotationX(motion.spin[i]);
   this.placed.multiplyMatrices(body,this.steering).multiply(this.rolling);
   if(side<0)this.placed.multiply(flip);
   mesh.setMatrixAt(mesh.count++,this.placed);
  }
 }
 finish(){for(const set of this.sets)for(const mesh of Object.values(set)){mesh.visible=mesh.count>0;if(mesh.count)mesh.instanceMatrix.needsUpdate=true;}}
}
