import * as T from 'three';
import {settleSnow} from './settled-snow';
import {RoundedBoxGeometry} from 'three/addons/geometries/RoundedBoxGeometry.js';
import {sejongPlaza,type Road} from './city';
import {RoadIndex,projectToRoad} from './road-index';
import {terracePoint,terraceRise} from './woldae';
import {courtHeight} from './uijeongbu';
import {onSajikRoad} from './sajik-junction';
import {jongnoCurbs,overlapsJongno} from './jongno-junction';
import {blocked,distanceSegment,inside,type Obstacle,type Point} from './simulation';
import type {TreeInstance} from './trees';
import type {BoardingRider,WalkingPose} from './bus-boarding';
import {commuterLook,commuterFace} from './commuter-look';
import {CommuterPool} from './commuters';
import {Citizens} from './citizens';
import {RainUmbrellas} from './rain-umbrellas';
import {busFaceMaterial,busHead} from './bus-heads';

export type Walk={a:Point;b:Point;length:number;seed:number;surveyed:boolean;site?:'terrace'|'court';/** City tile route: level with the ground unless raised paving is built there. */ street?:boolean};
const plazaRing=sejongPlaza.map(([x,z])=>({x,z}));
const hash=(x:number,z:number)=>Math.abs(Math.imul(Math.round(x*19),73856093)^Math.imul(Math.round(z*23),19349663))>>>0;
const west=(x:number,z:number)=>x>=-16&&x<=-14&&z>=470&&z<=500;
export const braced=(t:TreeInstance)=>!!t.pit&&t.species===2&&west(t.x,t.z);
export const plantingBeds=[{x:-21.9,z:477,length:8.1},{x:-21.6,z:488.8,length:8.7}];

/** Short continuous walking runs. Keep the entire sweep of a person clear,
 * including the space their shoulders sweep past grates and planting. */
export function sidewalkWalks(roads:Road[],obstacles:Obstacle[],trees:readonly TreeInstance[]):Walk[]{
 const index=new RoadIndex(roads,0,260,440);
 const localTrees=trees.filter(t=>Math.abs(t.x)<84&&t.z> -216&&t.z<545);
 const paths:Walk[]=[];
 function segment(ax:number,az:number,bx:number,bz:number,surveyed=false,site?:Walk['site']){
  const dx=bx-ax,dz=bz-az,length=Math.hypot(dx,dz);
  if(length<6||length>800)return;
  const ux=dx/length,uz=dz/length,steps=Math.ceil(length/.45);
  const relevant=obstacles.filter(o=>o.minX<Math.max(ax,bx)+1&&o.maxX>Math.min(ax,bx)-1&&o.minZ<Math.max(az,bz)+1&&o.maxZ>Math.min(az,bz)-1);
  const trunks=localTrees.filter(t=>t.x>=Math.min(ax,bx)-1.6&&t.x<=Math.max(ax,bx)+1.6&&t.z>=Math.min(az,bz)-1.6&&t.z<=Math.max(az,bz)+1.6);
  let start=-1;
  function finish(end:number){
   if(start<0)return;
   const from=start+.35,to=end-.35;
   if(to-from>=5.5){
    const pieces=Math.ceil((to-from)/25);
    for(let k=0;k<pieces;k++){
     const a=from+(to-from)*k/pieces+.35,b=from+(to-from)*(k+1)/pieces-.35;
     paths.push({a:{x:ax+a*ux,z:az+a*uz},b:{x:ax+b*ux,z:az+b*uz},length:b-a,surveyed,site,seed:hash(ax+a*ux,az+a*uz)});
    }
   }
   start=-1;
  }
  for(let i=0;i<=steps;i++){
   const d=i*length/steps,x=ax+d*ux,z=az+d*uz;
   const safe=(site?x>-80&&x<135&&z> -215:Math.abs(x)<78&&z> -128)&&z<530&&!overlapsJongno(x,z,.55)&&!onSajikRoad(x,z,.55)
    &&!index.near(x,z).some(s=>projectToRoad(x,z,s).distance<s.road.width/2+.55)
    &&!blocked({x,z},.55,relevant)
    &&!trunks.some(t=>Math.hypot(t.x-x,t.z-z)<(t.pit?1.3:.75))
    &&!plantingBeds.some(b=>Math.abs(x-b.x)<1.2&&Math.abs(z-b.z)<b.length/2+.55);
   if(safe){if(start<0)start=d;}else finish(d-length/steps);
  }
  finish(length);
 }
 // Paths stop short of the gate portals, side railings, lawn exhibits and pond trace.
 for(const [u,from,to] of [[-8,3,52],[1.2,7,56],[9,13,50]]){
  const a=terracePoint(u,from),b=terracePoint(u,to);
  segment(a.x,a.z,b.x,b.z,true,'terrace');
 }
 for(const [ax,az,bx,bz] of [[47,-112,53,-85],[52,-84,72,-89],[85,-154,94,-126],[97,-119,101,-98],[102,-94,88,-86]])
  segment(ax,az,bx,bz,true,'court');
 // Walking aisle between the guidance strip and the trees on the surveyed approaches.
 for(const j of [1,2]){const chain=jongnoCurbs[j];for(let i=1;i<chain.length;i++){
  const [x,z]=chain[i-1],[xx,zz]=chain[i],l=Math.hypot(xx-x,zz-z);
  if(Math.min(z,zz)<446||l<7)continue;
  const nx=-(zz-z)/l,nz=(xx-x)/l;
  segment(x+nx*1.47,z+nz*1.47,xx+nx*1.47,zz+nz*1.47,true);
 }}
 for(const road of roads){
  if(road.kind!=='footway'||road.bridge||(road.layer??0)!==0)continue;
  for(let i=1;i<road.points.length;i++){
   const [x,z]=road.points[i-1],[xx,zz]=road.points[i];
   if(Math.min(x,xx)>78||Math.max(x,xx)<-78||Math.min(z,zz)>530||Math.max(z,zz)<-128)continue;
   segment(x,z,xx,zz);
  }
 }
 // Keep one walkway when the curb trace and the footway describe the same aisle.
 const kept:Walk[]=[];
 const cross=(a:Point,b:Point,c:Point)=>(b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);
 function conflicts(a:Walk,b:Walk){
  if(cross(a.a,a.b,b.a)*cross(a.a,a.b,b.b)<0&&cross(b.a,b.b,a.a)*cross(b.a,b.b,a.b)<0)return true;
  return Math.min(distanceSegment(a.a,b.a,b.b),distanceSegment(a.b,b.a,b.b),
   distanceSegment(b.a,a.a,a.b),distanceSegment(b.b,a.a,a.b))<.65;
 }
 for(const p of paths.sort((a,b)=>Number(b.surveyed)-Number(a.surveyed)||a.seed-b.seed)){
  if(!kept.some(q=>conflicts(p,q)))kept.push(p);
 }
 return kept;
}

export function walkerPose(p:Walk,time:number){
 const speed=.91+(p.seed%43)/100,pause=1.8+(p.seed%16)/10,travel=p.length/speed,half=travel+pause;
 const clock=(time+(p.seed%6000)/49)%(2*half),back=clock>=half,leg=clock%half;
 const moving=leg<travel,progress=Math.min(leg/travel,1),u=back?1-progress:progress;
 const turn=Math.min(1,Math.max(0,(leg-travel)/pause));
 const arc=turn*turn*(3-2*turn),sign=((p.seed>>3)&1)?1:-1;
 const yaw=Math.atan2(-(p.b.x-p.a.x),-(p.b.z-p.a.z))+(back?Math.PI:0)+Math.PI*arc*sign;
 return {x:p.a.x+(p.b.x-p.a.x)*u,z:p.a.z+(p.b.z-p.a.z)*u,yaw,
  turnProgress:moving?undefined:turn,turnSign:sign,stepDistance:Math.min(leg,travel)*speed,stepBlend:moving?Math.min(1,leg*3,(travel-leg)*3):0,
  stride:moving?Math.cos(leg*speed*2*Math.PI/1.28)*Math.min(1,leg*3,(travel-leg)*3):0};
}

const skins=['#bc9176','#d2a58b','#dfb8a1','#b88c75'];
const torso=new T.LatheGeometry([[0,0],[.15,.015],[.148,.13],[.18,.32],[.194,.408],[.16,.458],[.079,.494],[.065,.50]].map(([x,y])=>new T.Vector2(x,y)),12);
const sphere=new T.SphereGeometry(1,12,8);
const hair=new T.SphereGeometry(1,12,8,0,2*Math.PI,0,Math.PI*.56);
const limb=new T.CylinderGeometry(.86,1,1,8);
const up=new T.Vector3(0,1,0);
const shoe=new RoundedBoxGeometry(2,2,2,2,.65);
const accessory=new RoundedBoxGeometry(2,2,2,2,.43);
const capacity=32,crowd=112;
function pedestrianContact(){
 const n=32,rgba=new Uint8Array(n*n*4);
 for(let i=0;i<n*n;i++){
  const u=(i%n+.5)/n*2-1,v=(Math.floor(i/n)+.5)/n*2-1,falloff=Math.max(0,1-u*u-v*v);
  rgba[i*4+3]=Math.round(95*falloff**2);
 }
 const map=new T.DataTexture(rgba,n,n);map.magFilter=map.minFilter=T.LinearFilter;map.needsUpdate=true;
 const mat=new T.MeshBasicMaterial({map,transparent:true,depthWrite:false,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-1});
 const mesh=new T.InstancedMesh(new T.PlaneGeometry(.72,.94).rotateX(-Math.PI/2),mat,capacity+crowd);
 mesh.count=0;mesh.frustumCulled=false;mesh.name='Pedestrian contact shadows';return mesh;
}
export class SidewalkPeople{
 readonly group=new T.Group();
 private commuters=new CommuterPool(this.group);
 private walks:Walk[]=[];readonly citizens=new Citizens(this.group,crowd);
 /** The player on foot, drawn with the same figures. */ player?:{x:number;y:number;z:number;yaw:number;phase:number;blend:number};
 private faces:T.InstancedMesh[]=[];
 private time=0;
 private umbrellas?:RainUmbrellas;
 private shapes:T.InstancedMesh[];private contact=pedestrianContact();
 private point=new T.Vector3();private scale=new T.Vector3();private rot=new T.Quaternion();
 private tilt=new T.Quaternion();private matrix=new T.Matrix4();private colors=new Map<string,T.Color>();private delta=new T.Vector3();
 constructor(scene:T.Scene){
  const mat=new T.MeshStandardMaterial({roughness:.88});
  this.shapes=[torso,sphere,hair,limb,shoe,accessory].map((g,i)=>{
   const mesh=new T.InstancedMesh(g,mat,capacity*[1,20,1,12,2,12][i]);mesh.count=0;mesh.frustumCulled=false;
   mesh.castShadow=i!==5;mesh.receiveShadow=true;this.group.add(mesh);return mesh;
  });
  this.group.add(this.contact);this.group.name='Sejong-daero sidewalk pedestrians';scene.add(this.group);
 }
 /** People standing still, such as visitors on the square. */ standing:{x:number;y:number;z:number;yaw:number}[]=[];
 /** Sparse areas get company: more walkers on each long route, kept to their own side so they pass rather than overlap. */
 set(walks:Walk[]){
  if(walks.length>=crowd){this.walks=walks;return;}
  this.walks=walks.flatMap(w=>{
   if(w.length<9||!this.citizens.supported)return [w];
   const nx=-(w.b.z-w.a.z)/w.length,nz=(w.b.x-w.a.x)/w.length;
   return Array.from({length:w.length>18?3:2},(_,k)=>{const side=[.32,-.32,0][k],o=(p:Point)=>({x:p.x+nx*side,z:p.z+nz*side});
    return {...w,a:o(w.a),b:o(w.b),seed:k?Math.imul(w.seed+k*7919,0x45d9f3b)>>>1:w.seed};});});
 }
 private paces=new Map<number,{x:number;z:number;walked:number;blend:number;at:number}>();
 /** Bus passengers step with the distance they actually cover, tap their card and close the umbrella at the door. */
 private rider(p:BoardingRider,raining:boolean,distance2:number){
  let pace=this.paces.get(p.seed);if(!pace){if(this.paces.size>200)this.paces.clear();this.paces.set(p.seed,pace={x:p.x,z:p.z,walked:0,blend:0,at:this.time});}
  const d=Math.hypot(p.x-pace.x,p.z-pace.z),dt=Math.max(this.time-pace.at,0);if(d<1)pace.walked+=d;
  if(dt>0)pace.blend+=(Math.min(1,d/dt/.45)-pace.blend)*(1-Math.exp(-dt*9));pace.x=p.x;pace.z=p.z;pace.at=this.time;
  if((p.cabin??0)<.5)this.contact.setMatrixAt(this.contact.count++,this.matrix.compose(this.point.set(p.x,p.base+.008,p.z),this.rot.setFromAxisAngle(up,p.yaw),this.scale.setScalar(1)));
  const covered=raining&&p.umbrella>.05,hand=this.citizens.add(p.x,p.base,p.z,p.yaw,.97,p.seed,pace.walked,pace.blend,covered,distance2,false,Math.max(p.tap*1.05,p.grip*1.5));
  if(hand)this.umbrellas!.add(this.point.copy(hand),p.yaw,1,p.seed,p.umbrella);
 }
 private citizen(p:WalkingPose,seed:number,base:number,raining:boolean,distance2:number){
  const size=.95+(seed%11)/100;
  this.contact.setMatrixAt(this.contact.count++,this.matrix.compose(this.point.set(p.x,base+.008,p.z),this.rot.setFromAxisAngle(up,p.yaw),this.scale.setScalar(size)));
  // Shuffle through the turn instead of pivoting on the spot.
  const turning=p.turnProgress!==undefined&&p.turnProgress<1,walked=(p.stepDistance??0)/size;
  const hand=this.citizens.add(p.x,base,p.z,p.yaw,size,seed,turning?walked+p.turnProgress!*1.7:walked,turning?.32*Math.sin(Math.PI*p.turnProgress!):p.stepBlend??1,raining&&seed%7!==0,distance2);
  if(hand)this.umbrellas!.add(this.point.copy(hand),p.yaw,size,seed,1);
 }
 update(dt:number,eye:Point,ground:(x:number,z:number)=>number,visible:boolean,pavingHeight:(x:number,z:number)=>number|undefined=()=>undefined,boarders:BoardingRider[]=[],raining=false){
  this.time+=dt;this.group.visible=visible&&(boarders.length>0||this.walks.length>0||!!this.player);
  if(!this.group.visible)return;
  if(raining&&!this.umbrellas){this.umbrellas=new RainUmbrellas(capacity+crowd);this.group.add(this.umbrellas.group);}
  this.umbrellas?.reset(raining);this.commuters.reset();this.citizens.begin();
  const me=this.player;if(me)this.citizens.add(me.x,me.y,me.z,me.yaw,1,0,me.phase,me.blend,false,0,true);
  if(!this.faces.length){
   for(let i=0;i<4;i++){
    const geometry=busHead(i);if(!geometry)break;
    const mesh=new T.InstancedMesh(geometry,busFaceMaterial,capacity);
    mesh.frustumCulled=false;mesh.castShadow=mesh.receiveShadow=true;mesh.name='Walking passenger heads';
    this.faces.push(mesh);this.group.add(mesh);
   }
  }
  for(const m of [...this.shapes,...this.faces])m.count=0;this.contact.count=0;
  // Closest routes first so an outer plaza never uses the whole instance budget.
  const distance=(w:Walk)=>(eye.x-(w.a.x+w.b.x)/2)**2+(eye.z-(w.a.z+w.b.z)/2)**2;
  const people:{p:WalkingPose;seed:number;base:number;boarder?:BoardingRider}[]=boarders.slice(0,capacity).map(p=>({p,seed:p.seed,base:p.base,boarder:p}));
  const nearby=this.walks.map(w=>({w,d:distance(w)})).filter(v=>v.d<155**2).sort((a,b)=>a.d-b.d).slice(0,this.citizens.ready?crowd-1-this.standing.length:capacity-people.length);
  for(const {w} of nearby){
   const p=walkerPose(w,this.time),lift=w.site==='terrace'?.27+terraceRise(p.x,p.z):w.site==='court'?courtHeight:undefined;
   const base=lift===undefined?(pavingHeight(p.x,p.z)??(ground(p.x,p.z)+(w.street?.037:w.surveyed?.337:inside(p,plazaRing)?.26:.1))):ground(p.x,p.z)+lift;
   people.push({p,seed:w.seed,base});
  }
  const distanceToEye=(p:Point)=>(p.x-eye.x)**2+(p.z-eye.z)**2;
  people.sort((a,b)=>a.boarder||b.boarder?Number(!!b.boarder)-Number(!!a.boarder):distanceToEye(a.p)-distanceToEye(b.p));
  for(const q of this.standing){const d=distanceToEye(q);if(d<140**2)this.citizens.add(q.x,q.y,q.z,q.yaw,.96,hash(q.x,q.z),0,0,raining,d);}
  for(const {p,seed,base,boarder} of people){
   if(this.citizens.ready){if(boarder)this.rider(boarder,raining,distanceToEye(p));else this.citizen(p,seed,base,raining,distanceToEye(p));continue;}
   const look=commuterLook(seed),size=boarder?1:.91+(seed%17)/100,shirt=look.top,skin=skins[(seed>>>5)%skins.length],trouser=look.trouser;
   const cs=Math.cos(p.yaw),sn=Math.sin(p.yaw);
   this.contact.setMatrixAt(this.contact.count++,this.matrix.compose(this.point.set(p.x,base+.008,p.z),
    this.rot.setFromAxisAngle(up,p.yaw),this.scale.setScalar(size)));
   const part=(i:number,x:number,y:number,z:number,sx:number,sy:number,sz:number,color:string,angle=0)=>{
    const m=this.shapes[i];
    this.point.set(p.x+size*(cs*x+sn*z),base+size*y,p.z+size*(cs*z-sn*x));
    this.scale.set(sx*size,sy*size,sz*size);
    this.rot.setFromAxisAngle(up,p.yaw);
    if(angle)this.rot.multiply(this.tilt.setFromAxisAngle(this.delta.set(1,0,0),angle));
    this.matrix.compose(this.point,this.rot,this.scale);m.setMatrixAt(m.count,this.matrix);let tint=this.colors.get(color);if(!tint){tint=new T.Color(color);this.colors.set(color,tint);}m.setColorAt(m.count++,tint);
   };
   const bob=.019*p.stride**2;
   const held=raining&&(!!boarder||seed%7!==0);
   const close=Math.hypot(p.x-eye.x,p.z-eye.z)<38;
   const model=close?this.commuters.draw(p,base,size,seed,held,boarder):undefined;
   if(!model){
    part(0,0,.84+bob,0,1.23,1,.74,shirt);
    part(1,0,.84+bob,0,.167,.135,.114,trouser);
    part(1,0,1.40+bob,0,.068,.10,.067,skin);
   }
   const face=this.faces[commuterFace(seed)];
   if(face&&(boarder||close)){
    this.point.set(p.x,base+size*(1.364+(model?.rise??bob)),p.z);
    this.rot.setFromAxisAngle(up,p.yaw);
    this.matrix.compose(this.point,this.rot,this.scale.setScalar(size));
    face.setMatrixAt(face.count++,this.matrix);
   }else{
    part(1,0,1.54+bob,-.015,.114,.158,.111,skin);
    part(2,0,1.56+bob,-.004,.118,.157,.116,'#2a2524');
    part(1,0,1.528+bob,-.122,.029,.031,.035,skin);
    const hairColor=seed%4?'#312b28':'#554739';
    for(const side of [-1,1]){
     part(1,side*.109,1.536+bob,-.007,.023,.039,.023,skin);
     part(1,side*.044,1.568+bob,-.120,.018,.006,.004,'#51443c');
     part(1,side*.044,1.546+bob,-.123,.010,.005,.004,'#332d29');
    }
    part(1,0,1.49+bob,-.123,.024,.004,.004,'#aa7d6c');
    if(seed%4===1){
     part(1,0,1.51+bob,.076,.113,.131,.062,hairColor);
     part(1,0,1.418+bob,.116,.045,.091,.045,hairColor);
    }else{
     part(1,0,1.556+bob,.077,.101,.082,.049,hairColor);
    }
   }
   if(!model&&seed%3===0){
    part(5,0,1.105+bob,.15,.135,.169,.065,'#42474b');
    part(5,0,1.05+bob,.208,.108,.071,.021,'#535959');
    for(const side of [-1,1])part(5,side*.110,1.20+bob,-.101,.018,.118,.014,'#414649',-.18);
   }else if(!model&&seed%3===1){
    part(5,.18,.876+bob,.011,.053,.139,.122,'#856a51');
   }
   if(model){
    if(held){
     const h=model.hand;this.point.set(p.x+size*(cs*h.x+sn*h.z),base+size*h.y,p.z+size*(cs*h.z-sn*h.x));
     this.umbrellas!.add(this.point,p.yaw,size,seed,boarder?.umbrella??1);
    }
    if(boarder?.tap){const h=model.card;part(5,h.x,h.y+.012,h.z-.039,.042,.026,.0025,'#b5ced0',.15);}
    continue;
   }
   part(5,0,.885+bob,-.009,.155,.014,.108,'#47413b');
   const bone=(x:number,y:number,z:number,yy:number,zz:number,r:number,col:string)=>{
    part(3,x,(y+yy)/2,(z+zz)/2,r,Math.hypot(y-yy,z-zz),r,col,Math.atan2(z-zz,y-yy));
   };
   for(const side of [-1,1]){
    const swing=p.stride*side,x=side*.098,ankleZ=-swing*.28,ankleY=.090+.062*Math.max(0,-swing);
    const kneeY=.45+bob,kneeZ=ankleZ*.48-.067;
    bone(x,.85+bob,0,kneeY,kneeZ,.084,trouser);bone(x,kneeY,kneeZ,ankleY,ankleZ,.063,trouser);
    part(1,x,kneeY,kneeZ,.068,.075,.067,trouser);
    part(4,x,ankleY-.036,ankleZ-.041,.071,.048,.127,look.shoe);
    part(5,x,ankleY-.079,ankleZ-.042,.072,.010,.128,seed%3?'#69645c':'#c3bfb2');
    const elbow=.047+swing*.115,hand=elbow-.048+swing*.068;
    if(side<0&&raining&&(boarder||seed%7!==0)){
     const open=boarder?.umbrella??1,grip=boarder?.grip??0;
     const ey=1.04+.06*open+.19*grip,ez=.02-.10*open-.12*grip;
     const hx=-.211+.041*grip,hy=.825+.32*open+.587*grip,hz=-.035-.12*open-.345*grip;
     bone(hx,1.29+bob,0,ey+bob,ez,.067,shirt);
     bone(hx,ey+bob,ez,hy+bob,hz,.044,shirt);
     part(1,hx,hy+bob,hz,.042,.048,.045,skin);
     this.point.set(p.x+size*(cs*hx+sn*hz),base+size*(hy+bob),p.z+size*(cs*hz-sn*hx));
     this.umbrellas!.add(this.point,p.yaw,size,seed,open);continue;
    }
    const reach=side>0?boarder?.tap??0:boarder?.grip??0;
    if(reach){
     const ey=1.038+reach*(side>0?.07:.19),ez=elbow-reach*.12;
     const hy=.812+reach*(side>0?.24:.60),hz=hand*(1-reach)-reach*(side>0?.28:.38);
     const armX=side*(side>0?.24:.17);
     bone(armX,1.29+bob,0,ey+bob,ez,.067,shirt);
     bone(armX,ey+bob,ez,hy+bob,hz,.044,shirt);
     part(1,armX,hy+bob,hz,.041,.043,.05,skin);
     if(side>0)part(5,armX,hy+bob+.012,hz-.039,.042,.026,.0025,'#b5ced0',.15);
     continue;
    }
    bone(side*.204,1.29+bob,0,1.038+bob,elbow,.069,shirt);
    bone(side*.211,1.038+bob,elbow,.849+bob,hand,.045,seed%4?shirt:skin);
    part(1,side*.211,.812+bob,hand,.043,.063,.045,skin);
   }
  }
  this.commuters.finish();this.citizens.finish();this.umbrellas?.finish();
  this.contact.instanceMatrix.needsUpdate=true;
  for(const face of this.faces)face.instanceMatrix.needsUpdate=true;
  for(const m of this.shapes){m.instanceMatrix.needsUpdate=true;if(m.instanceColor)m.instanceColor.needsUpdate=true;}
 }
}

// Supports are limited to the photographed row. Use accepted tree instances so
// unloading a tile or rejecting a road-overlapping tree also removes its brace.
export class JongnoPlanting{
 readonly group=new T.Group();
 private wood=new T.MeshStandardMaterial({color:'#625443',roughness:.95});
 private soil=new T.MeshStandardMaterial({color:'#564c3e',roughness:1});
 private leaves=settleSnow(new T.MeshStandardMaterial({color:'#ffffff',roughness:.94}),'branch');
 constructor(scene:T.Scene){this.group.name='Jongno planting and tree supports';scene.add(this.group);}
 rebuild(trees:readonly TreeInstance[],height:(x:number,z:number)=>number){
  for(const mesh of this.group.children.slice() as T.InstancedMesh[]){
   this.group.remove(mesh);mesh.dispose();mesh.geometry.dispose();
  }
  const supported=trees.filter(braced),m=new T.Matrix4(),q=new T.Quaternion(),p=new T.Vector3(),v=new T.Vector3();
  const sticks=new T.InstancedMesh(new T.CylinderGeometry(1,1,1,7),this.wood,supported.length*6);
  sticks.name='West sidewalk zelkova braces';sticks.count=0;
  const bar=(a:T.Vector3,b:T.Vector3,r:number)=>{
   v.subVectors(b,a);const length=v.length();q.setFromUnitVectors(up,v.normalize());p.addVectors(a,b).multiplyScalar(.5);
   sticks.setMatrixAt(sticks.count++,m.compose(p,q,v.set(r,length,r)));
  };
  for(const t of supported){
   const tops:T.Vector3[]=[];
   const base=height(t.x,t.z)+.337;
   // The triangular collar's inradius is half its circumradius.
   const collar=2*(t.height*.022+.038);
   for(let i=0;i<3;i++){
    const angle=i*2*Math.PI/3+.42,dx=Math.cos(angle),dz=Math.sin(angle);
    const x=t.x+dx*.65,z=t.z+dz*.65;
    const top=new T.Vector3(t.x+dx*collar,base+1.33,t.z+dz*collar);tops.push(top);
    bar(new T.Vector3(x,height(x,z)+.337,z),top,.033);
   }
   for(let i=0;i<3;i++)bar(tops[i],tops[(i+1)%3],.037);
  }
  sticks.castShadow=sticks.receiveShadow=true;this.group.add(sticks);
  const earth=new T.InstancedMesh(new T.BoxGeometry(1,1,1),this.soil,plantingBeds.length);
  const shrubs=new T.InstancedMesh(new T.IcosahedronGeometry(1,1),this.leaves,160);
  shrubs.count=0;shrubs.name='Clipped shrub beds';const color=new T.Color();
  for(const [i,b] of plantingBeds.entries()){
   const ground=height(b.x,b.z)+.335;q.identity();
   earth.setMatrixAt(i,m.compose(p.set(b.x,ground+.014,b.z),q,v.set(1.18,.045,b.length)));
   for(let z=-b.length/2+.26;z<b.length/2;z+=.34)for(const side of [-1,1]){
    const seed=hash(b.x+side,b.z+z),h=.26+(seed%9)*.009;
    q.setFromAxisAngle(up,(seed%100)*.0628);
    shrubs.setMatrixAt(shrubs.count,m.compose(p.set(b.x+side*.24,ground+h*.68,b.z+z),q,v.set(.33,h,.37)));
    shrubs.setColorAt(shrubs.count++,color.set(['#465d38','#50653f','#455c3b','#566744'][seed%4]));
   }
  }
  shrubs.castShadow=shrubs.receiveShadow=true;earth.receiveShadow=true;this.group.add(earth,shrubs);
 }
}
