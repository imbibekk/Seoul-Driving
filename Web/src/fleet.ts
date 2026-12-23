import * as T from 'three';
import {snowedIn} from './settled-snow';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {MeshoptDecoder} from 'three/addons/libs/meshopt_decoder.module.js';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {WheelMotion,wheelSteer,type Axles} from './vehicle-wheels';
import {worldStyle} from './world-style';
import {mapArrived,playable} from './startup';
/**
 * Vehicles exported from the native Unreal project (SM_Car*Drive, SM_Fleet* and their SM_RoadRim* wheels).
 * Hub positions come from Seoul/Tools/motors.py and fleet.py. Here -z is forward and +x is right.
 */
export type FleetKind='fastback'|'sedan'|'taxi'|'crossover'|'hatch'|'truck';
export const FLEET:Record<FleetKind,{body:string;rim:string;axles:Axles}>={
 fastback:{body:'CarPaintDrive',rim:'RoadRimCarPaint',axles:{front:-1.506,rear:1.294,halfTrack:.774,radius:.344}},
 sedan:{body:'CarWhiteDrive',rim:'RoadRimCarWhite',axles:{front:-1.474,rear:1.315,halfTrack:.785,radius:.354}},
 taxi:{body:'CarTaxiDrive',rim:'RoadRimCarTaxi',axles:{front:-1.423,rear:1.289,halfTrack:.764,radius:.339}},
 crossover:{body:'FleetCrossover',rim:'RoadRimCrossover',axles:{front:-1.411,rear:1.411,halfTrack:.799,radius:.355}},
 hatch:{body:'FleetHatch',rim:'RoadRimHatch',axles:{front:-1.241,rear:1.241,halfTrack:.739,radius:.303}},
 truck:{body:'FleetDelivery',rim:'RoadRimDelivery',axles:{front:-1.409,rear:1.409,halfTrack:.743,radius:.304}},
};
/** Seoul traffic by body type. Taxis are chosen by the traffic simulation itself. */
export function fleetKind(id:number):FleetKind{const h=Math.abs(Math.sin(id*78.233+3.1)*43758.5453)%1;return h<.12?'fastback':h<.36?'sedan':h<.68?'crossover':h<.88?'hatch':'truck';}
type Part={role:'paint'|'solid'|'brake'|'plate'|'decal';geometry:T.BufferGeometry;material:T.Material};
type Model={parts:Part[];rim:T.BufferGeometry;rimMaterial:T.Material;axles:Axles};
const models=new Map<FleetKind,Model>();let loading:Promise<void>|undefined;
export const fleetReady=()=>models.size===Object.keys(FLEET).length;

/** Plain-coloured trim shares one draw. Each vertex carries its own metalness, roughness and lamp glow. */
function solidMaterial(){
 const m=new T.MeshStandardMaterial({vertexColors:true,metalness:1,roughness:1});
 m.onBeforeCompile=s=>{s.uniforms.fleetNight=worldStyle.night;
  s.vertexShader='attribute vec3 surface;varying vec3 vSurface;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vSurface=surface;');
  s.fragmentShader='uniform float fleetNight;varying vec3 vSurface;\n'+s.fragmentShader.replace('#include <roughnessmap_fragment>','float roughnessFactor=vSurface.y;').replace('#include <metalnessmap_fragment>','float metalnessFactor=vSurface.x;').replace('#include <emissivemap_fragment>','totalEmissiveRadiance+=vec3(.86,.93,1.)*vSurface.z*(.35+5.*fleetNight);');};
 m.customProgramCacheKey=()=>'fleet-solid';return m;
}
const solid=solidMaterial(),signs:T.MeshStandardMaterial[]=[];
const PLATE_COLS=4,PLATE_ROWS=16,LETTERS='가나다라마거너더러머버서어저고노도로모보소오조구누두루무부수우주';
/** Registration text in the current Korean formats: private 123가 4567, commercial 서울 33바 4567 on yellow. */
export function plateText(slot:number,commercial:boolean){const h=(k:number)=>Math.abs(Math.sin(slot*12.9898+k*78.233)*43758.5453)%1,tail=String(1000+Math.floor(h(2)*9000));
 return commercial?`서울 ${31+Math.floor(h(1)*7)}${'바사아자'[Math.floor(h(3)*4)]} ${tail}`:`${100+Math.floor(h(1)*590)}${LETTERS[Math.floor(h(3)*LETTERS.length)]} ${tail}`;}
let plateMat:T.MeshStandardMaterial|undefined;
/** One texture holds 64 plates, the last 16 commercial. Each instance picks its slot. */
function plateMaterial(){if(plateMat)return plateMat;const c=document.createElement('canvas');c.width=PLATE_COLS*256;c.height=PLATE_ROWS*64;const ctx=c.getContext('2d')!;ctx.textAlign='center';ctx.textBaseline='middle';
 for(let i=0;i<PLATE_COLS*PLATE_ROWS;i++){const x=i%PLATE_COLS*256,y=Math.floor(i/PLATE_COLS)*64,taxi=i>=48;ctx.fillStyle='#15181a';ctx.fillRect(x,y,256,64);ctx.fillStyle=taxi?'#e8b81c':'#eceeea';ctx.fillRect(x+5,y+5,246,54);
  if(!taxi){ctx.fillStyle='#2a56a4';ctx.fillRect(x+5,y+5,20,54);}ctx.fillStyle='#14181b';ctx.font='600 40px "Apple SD Gothic Neo","Malgun Gothic","Noto Sans KR",sans-serif';ctx.fillText(plateText(i,taxi),x+(taxi?128:138),y+34,taxi?232:210);}
 const map=new T.CanvasTexture(c);map.colorSpace=T.SRGBColorSpace;map.flipY=false;map.anisotropy=8;plateMat=new T.MeshStandardMaterial({map,roughness:.5});
 plateMat.onBeforeCompile=s=>{s.vertexShader='attribute float plateSlot;\n'+s.vertexShader.replace('#include <uv_vertex>',`#include <uv_vertex>
 vMapUv=(clamp(uv,.004,.996)+vec2(mod(plateSlot,${PLATE_COLS}.),floor(plateSlot/${PLATE_COLS}.)))/vec2(${PLATE_COLS}.,${PLATE_ROWS}.);`);};
 plateMat.customProgramCacheKey=()=>'fleet-plate';return plateMat;}
const TURN=new T.Matrix4().makeRotationY(Math.PI/2);
/** Unquantized, non-indexed copy in car space. Exported models face +x. */
function plain(mesh:T.Mesh){
 const source=mesh.geometry.index?mesh.geometry.toNonIndexed():mesh.geometry,g=new T.BufferGeometry();
 for(const [name,size] of [['position',3],['normal',3],['uv',2]] as const){
  const a=source.getAttribute(name),n=source.getAttribute('position').count,out=new Float32Array(n*size);
  if(a)for(let i=0;i<n;i++){out[i*size]=a.getX(i);out[i*size+1]=a.getY(i);if(size===3)out[i*size+2]=a.getZ(i);}
  g.setAttribute(name,new T.BufferAttribute(out,size));
 }
 return g.applyMatrix4(new T.Matrix4().multiplyMatrices(TURN,mesh.matrixWorld));
}
function solidPart(g:T.BufferGeometry,m:T.MeshStandardMaterial){
 const n=g.getAttribute('position').count,color=new Float32Array(n*3),surface=new Float32Array(n*3),glass=/Glass|Smoke/.test(m.name),lamp=/LED|BusLight/.test(m.name);
 const c=glass?new T.Color('#0b0f12'):m.color,metal=glass?0:m.metalness,rough=glass?.04:m.roughness;
 for(let i=0;i<n;i++){c.toArray(color,i*3);surface[i*3]=metal;surface[i*3+1]=rough;surface[i*3+2]=lamp?1:0;}
 g.setAttribute('color',new T.BufferAttribute(color,3));g.setAttribute('surface',new T.BufferAttribute(surface,3));g.deleteAttribute('uv');return g;
}
async function loadModel(loader:GLTFLoader,kind:FleetKind){
 const spec=FLEET[kind],[body,rim]=await Promise.all([spec.body,spec.rim].map(n=>loader.loadAsync(`./models/fleet/${n}.glb`)));
 const collect=(root:T.Object3D)=>{root.updateMatrixWorld(true);const list:{g:T.BufferGeometry;m:T.MeshStandardMaterial}[]=[];root.traverse(o=>{if(o instanceof T.Mesh)list.push({g:plain(o),m:o.material as T.MeshStandardMaterial});});return list;};
 const parts:Part[]=[],trim:T.BufferGeometry[]=[],brake:T.BufferGeometry[]=[];
 for(const {g,m} of collect(body.scene)){
  if(m.map&&/Plate/.test(m.name))parts.push({role:'plate',geometry:g,material:new T.MeshStandardMaterial({map:m.map,roughness:.5})});
  else if(m.map&&/Lettering|Sign/.test(m.name)){const lit=/Sign/.test(m.name),decal=new T.MeshStandardMaterial({map:m.map,roughness:.45,emissive:lit?'#ffffff':'#000000',emissiveMap:lit?m.map:null});if(lit)signs.push(decal);parts.push({role:'decal',geometry:g,material:decal});}
  else if(m.map||/Coat/.test(m.name)){
   const paint=new T.MeshPhysicalMaterial({map:m.map,normalMap:m.normalMap,roughnessMap:m.roughnessMap,metalnessMap:m.metalnessMap,color:'#ffffff',roughness:m.map?.85:.32,metalness:m.map?.8:.35,clearcoat:.9,clearcoatRoughness:.06});
   parts.push({role:'paint',geometry:g,material:paint});
  }else if(/Diode/.test(m.name)){g.deleteAttribute('uv');brake.push(g);}
  else trim.push(solidPart(g,m));
 }
 if(trim.length)parts.push({role:'solid',geometry:mergeGeometries(trim),material:solid});
 if(brake.length)parts.push({role:'brake',geometry:mergeGeometries(brake),material:new T.MeshBasicMaterial({color:'#ffffff'})});
 models.set(kind,{parts,rim:mergeGeometries(collect(rim.scene).map(({g,m})=>solidPart(g,m))),rimMaterial:solid,axles:spec.axles});
}
export function loadFleet(){return loading??=(async()=>{await mapArrived;const loader=new GLTFLoader().setMeshoptDecoder(MeshoptDecoder);await Promise.all((Object.keys(FLEET) as FleetKind[]).map(k=>loadModel(loader,k)));})();}

const BRAKE_ON=new T.Color(7,.32,.14),BRAKE_OFF=new T.Color(.16,.006,.005),FLIP=new T.Matrix4().makeRotationY(Math.PI),white=new T.Color('#ffffff');
/** Instanced vehicles for one traffic system. Meshes are created on first use, after the models have loaded. */
export class FleetLayer{
 private sets?:Record<FleetKind,{parts:{role:Part['role'];mesh:T.InstancedMesh;slots?:T.InstancedBufferAttribute}[];rim:T.InstancedMesh;count:number}>;
 private motion=new WeakMap<object,{motion:WheelMotion;kind:FleetKind}>();private frame=0;
 private steer=new T.Matrix4();private roll=new T.Matrix4();private placed=new T.Matrix4();
 /** standing: parked cars, which gather snow. */
 constructor(private scene:T.Scene,private capacity:number,private name:string,private standing=false){}
 begin(){this.frame++;for(const sign of signs)sign.emissiveIntensity=.2+1.1*worldStyle.night.value;
  if(!this.sets&&fleetReady()){const sets={} as NonNullable<FleetLayer['sets']>;this.sets=sets;
   for(const [kind,model] of models){const make=(g:T.BufferGeometry,m:T.Material,n:number,label:string)=>{const mesh=new T.InstancedMesh(g,m,n);mesh.name=`${this.name} ${kind} ${label}`;mesh.castShadow=mesh.receiveShadow=true;mesh.frustumCulled=false;mesh.count=0;mesh.instanceMatrix.setUsage(T.DynamicDrawUsage);this.scene.add(mesh);return mesh;};
    sets[kind]={count:0,rim:make(model.rim,model.rimMaterial,this.capacity*4,'wheels'),parts:model.parts.map(p=>{if(p.role==='plate'){const g=p.geometry.clone(),slots=new T.InstancedBufferAttribute(new Float32Array(this.capacity),1).setUsage(T.DynamicDrawUsage);g.setAttribute('plateSlot',slots);const mesh=make(g,plateMaterial(),this.capacity,p.role);mesh.castShadow=false;return {role:p.role,mesh,slots};}
     const mesh=make(p.geometry,this.standing&&(p.role==='paint'||p.role==='solid')?snowedIn(p.material):p.material,this.capacity,p.role);if(p.role==='brake'||p.role==='decal')mesh.castShadow=false;return {role:p.role,mesh};})};}}
  if(this.sets)for(const s of Object.values(this.sets)){s.count=0;s.rim.count=0;}
  return !!this.sets;}
 add(matrix:T.Matrix4,kind:FleetKind,paint:T.Color,serial:number,braking=false,moving?:{id:object;x:number;z:number;yaw:number}){
  const set=this.sets?.[kind];if(!set||set.count>=this.capacity)return false;const i=set.count++;
  for(const {role,mesh,slots} of set.parts){mesh.setMatrixAt(i,matrix);if(slots)slots.setX(i,kind==='taxi'||kind==='truck'?48+Math.abs(serial)%16:Math.abs(serial*7)%48);else if(role==='paint')mesh.setColorAt(i,kind==='taxi'?white:paint);else if(role==='brake')mesh.setColorAt(i,braking?BRAKE_ON:BRAKE_OFF);}
  const a=FLEET[kind].axles;let spin:readonly number[]=[0,0,0,0],curvature=0;
  if(moving){let s=this.motion.get(moving.id);if(!s||s.kind!==kind)this.motion.set(moving.id,s={motion:new WheelMotion(a),kind});s.motion.observe(moving,this.frame);spin=s.motion.spin;curvature=s.motion.curvature;}
  for(let w=0;w<4;w++){const side=w<2?-1:1,x=side*a.halfTrack,front=w%2===0;
   this.steer.makeRotationY(front?-wheelSteer(curvature,x,a.rear-a.front):0).setPosition(x,a.radius,front?a.front:a.rear);
   this.placed.multiplyMatrices(matrix,this.steer).multiply(this.roll.makeRotationX(spin[w]));if(side<0)this.placed.multiply(FLIP);
   set.rim.setMatrixAt(set.rim.count++,this.placed);}
  return true;}
 finish(){if(!this.sets)return;for(const s of Object.values(this.sets)){for(const {mesh,slots} of s.parts){if(slots)slots.needsUpdate=true;mesh.count=s.count;mesh.visible=s.count>0;mesh.instanceMatrix.needsUpdate=true;if(mesh.instanceColor)mesh.instanceColor.needsUpdate=true;}s.rim.visible=s.rim.count>0;s.rim.instanceMatrix.needsUpdate=true;}}
}
/** Swaps the player's procedural sedan for the native build's fastback, keeping the existing chassis, steering and brake hooks. */
export async function fitPlayerCar(car:T.Group,kind:FleetKind='fastback'){
 await loadFleet();const model=models.get(kind)!,chassis=car.userData.chassis as T.Group;
 chassis.clear();
 for(const p of model.parts){
  let material=p.material;
  if(p.role==='brake')material=car.userData.brakeMaterial=new T.MeshStandardMaterial({color:'#3a0605',roughness:.3,emissive:new T.Color(4.6,.2,.09),emissiveIntensity:.05});
  const mesh=new T.Mesh(p.geometry,material);mesh.name='Player '+p.role;mesh.castShadow=p.role!=='brake'&&p.role!=='plate'&&p.role!=='decal';mesh.receiveShadow=true;chassis.add(mesh);
 }
 for(const pivot of car.userData.wheels as T.Group[]){const side=Math.sign(pivot.position.x),front=!!pivot.userData.front,a=model.axles;
  pivot.position.set(side*a.halfTrack,a.radius,front?a.front:a.rear);
  const spin=pivot.children[0];spin.clear();const wheel=new T.Mesh(model.rim,model.rimMaterial);wheel.rotation.y=side<0?Math.PI:0;wheel.castShadow=wheel.receiveShadow=true;spin.add(wheel);}
}

const farModels=new Map<FleetKind,T.BufferGeometry>();let farLoading:Promise<void>|undefined;
/** Light single-mesh versions with colour, trim and wheels baked in by pipeline/bake_far_cars.mjs. */
export function loadFarFleet(){return farLoading??=(async()=>{await playable;const loader=new GLTFLoader();await Promise.all((Object.keys(FLEET) as FleetKind[]).map(async k=>{
 const model=await loader.loadAsync(`./models/fleet/${FLEET[k].body}Far.glb`);model.scene.updateMatrixWorld(true);
 model.scene.traverse(o=>{if(o instanceof T.Mesh){const g=(o.geometry as T.BufferGeometry).clone();g.setAttribute('surface',g.getAttribute('_surface'));g.deleteAttribute('_surface');farModels.set(k,g.applyMatrix4(new T.Matrix4().multiplyMatrices(TURN,o.matrixWorld)));}});}));})();}
const farMaterial=new T.MeshStandardMaterial({vertexColors:true,metalness:1,roughness:1});
farMaterial.onBeforeCompile=s=>{s.uniforms.fleetNight=worldStyle.night;
 s.vertexShader='attribute vec4 surface;varying vec3 vSurface;\n'+s.vertexShader.replace('#include <color_vertex>',`vColor=vec4(color.rgb,1.);vSurface=surface.xyz;
 #ifdef USE_INSTANCING_COLOR
 vColor.rgb*=mix(vec3(1.),instanceColor.rgb,surface.w);
 #endif`);
 s.fragmentShader='uniform float fleetNight;varying vec3 vSurface;\n'+s.fragmentShader.replace('#include <roughnessmap_fragment>','float roughnessFactor=vSurface.y;').replace('#include <metalnessmap_fragment>','float metalnessFactor=vSurface.x;').replace('#include <emissivemap_fragment>','totalEmissiveRadiance+=vec3(.86,.93,1.)*vSurface.z*(.35+5.*fleetNight);');};
farMaterial.customProgramCacheKey=()=>'fleet-far';
/** Distant vehicles: one draw per body type. */
export class FarFleet{
 private meshes?:Record<FleetKind,T.InstancedMesh>;
 constructor(private scene:T.Scene,private capacity:number,private name:string,private standing=false){void loadFarFleet().catch(()=>{});}
 begin(){if(!this.meshes&&farModels.size===Object.keys(FLEET).length){this.meshes={} as Record<FleetKind,T.InstancedMesh>;
   for(const [kind,g] of farModels){const m=this.meshes[kind]=new T.InstancedMesh(g,this.standing?snowedIn(farMaterial):farMaterial,this.capacity);m.name=`${this.name} distant ${kind}`;m.castShadow=m.receiveShadow=true;m.frustumCulled=false;m.instanceMatrix.setUsage(T.DynamicDrawUsage);m.setColorAt(0,white);this.scene.add(m);}}
  if(this.meshes)for(const m of Object.values(this.meshes))m.count=0;return !!this.meshes;}
 add(matrix:T.Matrix4,kind:FleetKind,paint:T.Color){const m=this.meshes?.[kind];if(!m||m.count>=this.capacity)return false;m.setMatrixAt(m.count,matrix);m.setColorAt(m.count++,kind==='taxi'?white:paint);return true;}
 finish(){if(this.meshes)for(const m of Object.values(this.meshes)){m.visible=m.count>0;m.instanceMatrix.needsUpdate=true;if(m.instanceColor)m.instanceColor.needsUpdate=true;}}
}
