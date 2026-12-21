import * as T from 'three';
import {outfitIndex,outfitMaterial} from './commuter-look';
import {commuterBag} from './commuter-bags';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import type {BoardingRider,WalkingPose} from './bus-boarding';

const outfits:T.SkinnedMesh[]=[];
let loading:Promise<void>|undefined;
export function loadCommuters(){
 loading??=new GLTFLoader().loadAsync('./models/seoul-commuters.glb').then(model=>{
  const pair=[0,1].map(i=>model.scene.getObjectByName('Commuter'+i));
  if(!pair.every(mesh=>mesh instanceof T.SkinnedMesh))throw Error('Missing commuter outfit');
  outfits.push(...pair as T.SkinnedMesh[]);
 }).catch(error=>{loading=undefined;throw error;});
 return loading;
}

// A planted shoe travels backwards, relative to the pelvis, by exactly the
// distance the walker advances. The returning foot lifts clear of the paving.
export function footstep(distance:number,side:number){
 const cycle=1.28,phase=(distance/cycle+(side<0?.5:0))%1;
 if(phase<.5)return {z:cycle*(phase-.25),lift:0,pitch:0};
 const u=(phase-.5)*2,lift=Math.sin(u*Math.PI);
 return {z:cycle*(.25+.5*u-u*u*(3-2*u)),lift:.092*lift*lift,pitch:.17*Math.sin(u*2*Math.PI)*lift};
}

// Alternate six small steps around the turn. While the pelvis rotates, the
// planted foot keeps its previous heading and location on the paving.
export function turningStep(progress:number,side:number,sign:number){
 const first=side<0?0:1;
 const smooth=(t:number)=>t*t*(3-2*t);
 let heading=0,lift=0;
 for(let beat=first;beat<6;beat+=2){
  const u=T.MathUtils.clamp(progress*6-beat,0,1);
  const target=beat>=4?1:smooth((beat+1)/6);
  heading=T.MathUtils.lerp(heading,target,smooth(u));
  if(u>0&&u<1)lift=.05*Math.sin(Math.PI*u)**2;
 }
 return {yaw:(heading-smooth(progress))*Math.PI*sign,lift};
}

type Joint={bone:T.Bone;rest:T.Vector3};
const down=new T.Vector3(0,-1,0),across=new T.Vector3(),direction=new T.Vector3(),pole=new T.Vector3();
const bend=new T.Vector3(),from=new T.Vector3(),to=new T.Vector3();
const palm=new T.Vector3(),wrist=new T.Vector3(),origin=new T.Vector3();

// Each deform bone has its own rest pivot under the same root. The solver
// retains the artist's upper/lower limb lengths while aiming at the prop.
function aim(joint:Joint,child:Joint,a:T.Vector3,b:T.Vector3){
 joint.bone.position.copy(a);
 joint.bone.quaternion.setFromUnitVectors(from.subVectors(child.rest,joint.rest).normalize(),to.subVectors(b,a).normalize());
}
function chain(upper:Joint,lower:Joint,end:Joint,start:T.Vector3,target:T.Vector3,poleZ:number){
 direction.subVectors(target,start);
 const a=upper.rest.distanceTo(lower.rest),b=lower.rest.distanceTo(end.rest);
 const d=T.MathUtils.clamp(direction.length(),Math.abs(a-b)+.0001,a+b-.0001);
 direction.normalize();pole.set(0,0,poleZ).addScaledVector(direction,-poleZ*direction.z);
 if(pole.lengthSq()<.0001)pole.copy(down).addScaledVector(direction,direction.y);
 pole.normalize();
 const along=(a*a-b*b+d*d)/(2*d);
 bend.copy(start).addScaledVector(direction,along).addScaledVector(pole,Math.sqrt(Math.max(0,a*a-along*along)));
 end.bone.position.copy(start).addScaledVector(direction,d);
 aim(upper,lower,start,bend);aim(lower,end,bend,end.bone.position);
}

class DressedCommuter{
 readonly mesh:T.SkinnedMesh;
 private body:T.Bone;private limbs;rise=0;
 private outfit;
 private bags=[commuterBag(true),commuterBag(false)];
 readonly hand=new T.Vector3();readonly card=new T.Vector3();
 constructor(template:T.SkinnedMesh,variant:number){
  this.outfit=outfitMaterial(template.material as T.MeshStandardMaterial,variant);
  this.mesh=new T.SkinnedMesh(template.geometry,this.outfit.material);
  this.mesh.name='Dressed commuter';this.mesh.castShadow=this.mesh.receiveShadow=true;this.mesh.frustumCulled=false;
  const joints=new Map<string,Joint>();
  const bones=template.skeleton.bones.map(source=>{
   const bone=new T.Bone();bone.name=source.name.replace(/_\d+$/,'');bone.position.copy(source.position);this.mesh.add(bone);bone.updateMatrixWorld();
   // GLTFLoader uniquifies joint names shared by the two armatures.
   joints.set(bone.name,{bone,rest:bone.position.clone()});return bone;
  });
  this.mesh.bind(new T.Skeleton(bones));this.mesh.add(...this.bags);
  this.body=joints.get('Body')!.bone;
  // Build each finger chain after binding flat rest-space pivots. Every bone
  // has identity rest rotation, so child offsets and bend axes stay local.
  function fingers(side:'L'|'R'){
   const joint=(d:number,j:number)=>joints.get('Digit'+d+j+side)!;
   const hand=joints.get('Hand'+side)!;
   const inward=new T.Vector3().subVectors(joint(5,1).rest,joint(2,1).rest)
    .cross(new T.Vector3().subVectors(joint(3,1).rest,hand.rest)).normalize().multiplyScalar(side==='L'?1:-1);
   const segments=[];
   for(let d=1;d<=5;d++)for(let j=1;j<=3;j++){
    const here=joint(d,j),parent=j===1?hand:joint(d,j-1);
    const ray=j<3?new T.Vector3().subVectors(joint(d,j+1).rest,here.rest):new T.Vector3().subVectors(here.rest,parent.rest);
    const curl=d===1?new T.Vector3().subVectors(joint(2,1).rest,here.rest).normalize():inward;
    const axis=ray.cross(curl).normalize();
    parent.bone.add(here.bone);here.bone.position.subVectors(here.rest,parent.rest);
    segments.push({bone:here.bone,axis,angle:(d===1?.55:1)*[.82,1.0,.70][j-1]});
   }
   return {segments,inward};
  }
  this.limbs=(['L','R'] as const).map((s,i)=>({
   fingers:fingers(s),side:i===0?-1:1,arm:joints.get('Arm'+s)!,forearm:joints.get('Forearm'+s)!,hand:joints.get('Hand'+s)!,
   thigh:joints.get('Thigh'+s)!,shin:joints.get('Shin'+s)!,foot:joints.get('Foot'+s)!,
   ankle:new T.Vector3(),legLength:joints.get('Thigh'+s)!.rest.distanceTo(joints.get('Shin'+s)!.rest)+joints.get('Shin'+s)!.rest.distanceTo(joints.get('Foot'+s)!.rest)-.001,
   palm:new T.Vector3().fromArray(template.userData['palm'+s])
  }));
 }
 pose(p:WalkingPose,base:number,size:number,seed:number,held:boolean,rider?:BoardingRider){
  let bob=.014*p.stride**2;
  for(const l of this.limbs){
   const swing=l.side*p.stride,step=p.stepDistance===undefined?undefined:footstep(p.stepDistance,l.side);
   const turn=p.turnProgress===undefined?undefined:turningStep(p.turnProgress,l.side,p.turnSign??1);
   const weight=p.stepBlend??1,heading=turn?.yaw??0,c=Math.cos(heading),s=Math.sin(heading);
   const boardingFoot=rider?.feet?.[l.side<0?0:1];
   const x=l.side*.103,z=l.foot.rest.z+(boardingFoot?boardingFoot.z/size:step?step.z*weight/size:-swing*.27);
   l.ankle.set(c*x+s*z,l.foot.rest.y+(boardingFoot?.lift??turn?.lift??(step?step.lift*weight:.062*Math.max(0,-swing))),c*z-s*x);
   l.foot.bone.rotation.set((step?.pitch??0)*weight,heading,0,'YXZ');
   const dx=l.ankle.x-l.thigh.rest.x,dz=l.ankle.z-l.thigh.rest.z;
   const maxHeight=Math.sqrt(Math.max(0,l.legLength**2-dx*dx-dz*dz));
   bob=Math.min(bob,l.ankle.y+maxHeight-l.thigh.rest.y);
  }
  this.rise=bob;
  this.mesh.position.set(p.x,base,p.z);this.mesh.rotation.y=p.yaw;this.mesh.scale.setScalar(size);
  if(this.mesh.userData.riderSeed!==seed)this.outfit.apply(seed);
  this.mesh.userData.riderSeed=seed;this.mesh.userData.busId=rider?.busId;
  this.outfit.cabin.value=rider?.cabin??0;
  this.body.position.y=bob;
  for(const [i,bag] of this.bags.entries()){bag.visible=seed%3===i;bag.position.y=bob;bag.rotation.x=.014*p.stride;}
  for(const l of this.limbs){
   const {side}=l,swing=side*p.stride;
   chain(l.thigh,l.shin,l.foot,origin.copy(l.thigh.rest).addScaledVector(down,-bob),l.ankle,-1);
   const reach=side>0?(rider?.tap??0):(rider?.grip??0);
   palm.set(side*.209,.810+bob,.006+swing*.16);
   across.set(side*.12,-1,-.16);
   if(side<0&&held){
    const open=rider?.umbrella??1;
    palm.set(-.211+.041*reach,.825+.32*open+.587*reach+bob,-.035-.12*open-.345*reach);
    across.set(-.05,-.80+.86*open+.92*reach,-.74);
   }else if(reach){
    palm.lerp(to.set(side*(side>0?.24:.17),(side>0?1.052:1.412)+bob,side>0?-.28:-.38),reach);
    across.lerp(to.set(0,-.1,-1),reach);
   }
   const grip=side<0&&held?1:reach*.68;
   for(const finger of l.fingers.segments)finger.bone.quaternion.setFromAxisAngle(finger.axis,finger.angle*(.16+.84*grip));
   // Locate the handle inside the curled fingers, offset from the palm surface.
   const contact=from.copy(l.palm).addScaledVector(l.fingers.inward,.022*grip);
   across.normalize().multiplyScalar(contact.length());wrist.copy(palm).sub(across);
   chain(l.arm,l.forearm,l.hand,origin.copy(l.arm.rest).addScaledVector(down,-bob),wrist,1);
   const gripOffset=(side<0?this.hand:this.card).copy(l.palm).addScaledVector(l.fingers.inward,.022*grip);
   l.hand.bone.quaternion.setFromUnitVectors(from.copy(gripOffset).normalize(),to.copy(across).normalize());
   gripOffset.applyQuaternion(l.hand.bone.quaternion).add(l.hand.bone.position);
  }
 }
}

// Reuse a small pool of textured close-ups; existing instanced people cover the distance.
export class CommuterPool{
 private models:DressedCommuter[][]=[[],[]];private used=[0,0];private count=0;
 constructor(private group:T.Group){}
 reset(){this.used.fill(0);this.count=0;}
 draw(p:WalkingPose,base:number,size:number,seed:number,held:boolean,rider?:BoardingRider){
  if(this.count>=8||outfits.length!==2)return;
  const variant=outfitIndex(seed),index=this.used[variant]++;
  let model=this.models[variant][index];
  if(!model){model=new DressedCommuter(outfits[variant],variant);this.models[variant].push(model);this.group.add(model.mesh);}
  this.count++;model.mesh.visible=true;model.pose(p,base,size,seed,held,rider);return model;
 }
 finish(){for(let v=0;v<2;v++)for(let i=this.used[v];i<this.models[v].length;i++)this.models[v][i].mesh.visible=false;}
}
