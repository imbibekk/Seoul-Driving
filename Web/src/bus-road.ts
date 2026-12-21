import * as T from 'three';
import {busRoofCover} from './bus-roof';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {busAxles,sedanAxles,type Axles} from './vehicle-wheels';
import {busEntranceDrop,type BusSuspension} from './bus-suspension';
import {roadSurfaceLift} from './jongno-junction';

const right=new T.Vector3(),back=new T.Vector3(),up=new T.Vector3();
/** Fit the tyre contact plane to the two axle centres and the rear track. */
function roadMatrix(out:T.Matrix4,x:number,z:number,yaw:number,height:(x:number,z:number)=>number,axles:Axles){
 const c=Math.cos(yaw),s=Math.sin(yaw);
 const at=(u:number,v:number)=>{
  const xx=x+c*u-s*v,zz=z+s*u+c*v;return height(xx,zz)+roadSurfaceLift(xx,zz);
 };
 const {front:f,rear:r,halfTrack}=axles,base=r-f;
 const left=at(-halfTrack,r),rightHeight=at(halfTrack,r),rear=(left+rightHeight)/2,front=at(0,f);
 right.set(c,(rightHeight-left)/(2*halfTrack),s).normalize();
 back.set(-s,(rear-front)/base,c).normalize();
 up.crossVectors(back,right).normalize();back.crossVectors(right,up).normalize();
 return out.makeBasis(right,up,back).setPosition(x,front-(rear-front)*f/base,z);
}

export function busRoadMatrix(out:T.Matrix4,x:number,z:number,yaw:number,height:(x:number,z:number)=>number){return roadMatrix(out,x,z,yaw,height,busAxles);}
export function sedanRoadMatrix(out:T.Matrix4,x:number,z:number,yaw:number,height:(x:number,z:number)=>number){return roadMatrix(out,x,z,yaw,height,sedanAxles);}

export const BUS_DETAIL_DISTANCE=140;
export const BUS_SILL_X=1.25;
export const BUS_FLOOR_Y=.35;
// Rotation about the coach roll centre keeps the hubs and shadow on the axle plane.
const bodyAngles=new T.Euler(),kneelOffset=new T.Matrix4();
export function busBodyOffset(out:T.Matrix4,ride:BusSuspension|undefined,kneel=0) {
 const rollCentre=.70;
 out.makeRotationFromEuler(bodyAngles.set(ride?.pitch.value??0,0,ride?.roll.value??0,'ZXY'));
 const e=out.elements;
 out.setPosition(-e[4]*rollCentre,rollCentre*(1-e[5]),-e[6]*rollCentre);
 if(kneel>0){
  // Rotate about the opposite sill so both its position and height are preserved.
  kneelOffset.makeRotationZ(-Math.asin(kneel*busEntranceDrop/(2*BUS_SILL_X)));
  const c=kneelOffset.elements[0],s=kneelOffset.elements[1];
  kneelOffset.setPosition(-BUS_SILL_X*(1-c)+BUS_FLOOR_Y*s,
   BUS_FLOOR_Y*(1-c)+BUS_SILL_X*s,0);
  out.multiply(kneelOffset);
 }
 return out;
}
/** At 140 m the large colour breaks and two axles carry the silhouette. */
export function distantBus(color:string,capacity:number){
 const parts:T.BufferGeometry[]=[];
 function add(shape:T.BufferGeometry,tint:string){
  const geo=shape.toNonIndexed();shape.dispose();geo.deleteAttribute('uv');const rgb=new T.Color(tint),count=geo.getAttribute('position').count,colors=new Float32Array(count*3);
  for(let i=0;i<count;i++)rgb.toArray(colors,i*3);
  geo.setAttribute('color',new T.BufferAttribute(colors,3));parts.push(geo);
 }
 function block(w:number,h:number,d:number,x:number,y:number,z:number,tint:string){
  add(new T.BoxGeometry(w,h,d).translate(x,y,z),tint);
 }
 block(2.43,1.94,10.01,0,1.98,0,color);
 block(2.40,.51,9.94,0,.77,0,color);
 add(busRoofCover(),color);
 block(1.74,.28,3.75,0,3.115,1.76,'#d6d9d6');
 block(2.22,1.37,.045,0,1.94,-5.018,'#3c515e');
 block(2.19,.83,.045,0,2.28,5.018,'#384c56');
 block(1.95,.23,.045,0,2.75,-5.018,'#222c31');
 for(const side of [-1,1]){
  block(.025,.87,9.47,side*1.222,2.2,0,'#415762');
  for(const z of [-4.135,-.06])if(side>0)block(.03,1.93,1.18,1.237,1.51,z,'#33464e');
  for(const z of [-2.84,3])add(new T.CylinderGeometry(.52,.52,.20,12).rotateZ(Math.PI/2).translate(side*1.13,.52,z),'#272c30');
  block(.27,.14,.035,side*.96,.82,5.04,'#b33d34');
  block(.22,.21,.035,side*1.02,.78,-5.04,'#d6d6c4');
 }
 const geometry=mergeGeometries(parts);parts.forEach(g=>g.dispose());
 const mesh=new T.InstancedMesh(geometry,new T.MeshStandardMaterial({vertexColors:true,roughness:.55}),Math.max(1,capacity));
 mesh.count=0;mesh.receiveShadow=true;mesh.frustumCulled=false;mesh.name='Distant Seoul buses';
 return mesh;
}
