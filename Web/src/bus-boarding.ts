import {Matrix4,Vector3,MathUtils} from 'three';
import {busStopPose} from './bus-suspension';
import {busBodyOffset,busRoadMatrix,BUS_DETAIL_DISTANCE,BUS_SILL_X,BUS_FLOOR_Y} from './bus-road';
import {sample,type Agent} from './traffic';
import type {Point} from './simulation';

export type WalkingPose=Point&{yaw:number;stride:number;stepDistance?:number;stepBlend?:number;turnProgress?:number;turnSign?:number};
export type BoardingFoot={z:number;lift:number};
export type BoardingRider=WalkingPose&{feet?:BoardingFoot[];cabin?:number;base:number;seed:number;tap:number;grip:number;umbrella:number;busId:number;phase:'waiting'|'walking'|'tapping'|'aboard'};
type Height=(x:number,z:number)=>number;
const clamp=(v:number)=>MathUtils.clamp(v,0,1);
const ease=(v:number)=>{const t=clamp(v);return t*t*(3-2*t);};
const blend=MathUtils.lerp;

// Plan alternating footfalls along the curb-to-reader approach. Keep landings
// clear of the sill so a shoe can lift before its toe crosses the higher deck.
export function boardingFeet(start:number,progress:number,curb:number,deck:number,base:number){
 const beats=6,x=blend(start,.46,progress);
 function landing(t:number){
  const place=blend(start,.46,Math.min(1,t));
  return place>=BUS_SILL_X?Math.max(place,BUS_SILL_X+.18):Math.min(place,BUS_SILL_X-.19);
 }
 return [0,1].map(first=>{
  let at=start,y=curb;
  for(let beat=first;beat<beats;beat+=2){
   const u=clamp(progress*beats-beat),next=landing(beat>=4?1:(beat+1.5)/beats);
   const nextY=next>BUS_SILL_X?curb:deck;
   if(u>=1){at=next;y=nextY;continue;}
   if(u>0){
    const peak=Math.max(y,nextY)+.078;
    y=u<.5?blend(y,peak,ease(u/.30)):blend(peak,nextY,ease((u-.72)/.28));
    at=blend(at,next,ease((u-.20)/.66));
   }
   break;
  }
  return {z:at-x,lift:y-base};
 });
}

// Measured in the bus coordinate system, with +X toward the doors and −Z forward.
// The passenger crosses the threshold only after the front door is fully open.
export class BusBoarding {
 private stops=new Map<string,{
  agents:Agent[];places:Point[];queue:number[];generation:number;seed:number;yaw:number;advancing?:Agent
 }>();
 private aboard=new Map<Agent,{wait:Point;seed:number}>();
 private matrix=new Matrix4();
 private bodyOffset=new Matrix4();
 private foot=new Vector3();
 constructor(agents:Agent[],clear:(p:Point)=>boolean){
  for(const a of agents){
   const stop=a.route.busStop;
   if(!a.bus||!stop||stop.dwell<9)continue;
   const parked=sample(a.route,stop.distance);
   const key=String(stop.featureId??stop.osmId??(stop.name+'@'+Math.round(parked.x)+','+Math.round(parked.z)));
   const existing=this.stops.get(key);
   if(existing){existing.agents.push(a);continue;}
   const c=Math.cos(parked.yaw),s=Math.sin(parked.yaw);
   const place=(x:number,z:number)=>({x:parked.x+c*x-s*z,z:parked.z+s*x+c*z});
   const places:Point[]=[];
   for(const x of [2.72,3.04,3.36]){
    const front=place(x,-4.13);
    if(!clear(front))continue;
    places.push(front);
    // The second waiter advances along the pavement after the first has left.
    if([.25,.5,.75,1].every(offset=>clear(place(x,-4.13+offset))))places.push(place(x,-3.13));
    break;
   }
   if(!places.length)continue;
   const seed=a.id*37+17;
   this.stops.set(key,{agents:[a],places,seed,queue:places.map((_,i)=>seed+i*13),generation:0,yaw:parked.yaw});
  }
 }
 readerAccepted(agent:Agent){return this.aboard.has(agent)&&agent.dwell>=3.46&&agent.dwell<4.22;}
 riders(eye:Point,height:Height,paving:(x:number,z:number)=>number|undefined){
  const result:BoardingRider[]=[],waiting:BoardingRider[]=[];
  for(const a of this.aboard.keys())if(!a.active||a.dwell===0)this.aboard.delete(a);
  for(const stop of this.stops.values()){
   const front=stop.places[0],near=Math.hypot(eye.x-front.x,eye.z-front.z)<=BUS_DETAIL_DISTANCE;
   const docking=stop.agents.find(a=>a.active&&!a.served&&a.dwell>0);
   if(docking&&!this.aboard.has(docking)&&stop.queue.length){
    this.aboard.set(docking,{wait:front,seed:stop.queue.shift()!});stop.advancing=docking;
   }
   if(!near&&!docking&&!stop.queue.length){
    stop.generation++;stop.queue=stop.places.map((_,i)=>stop.seed+stop.generation*29+i*13);
   }
   if(stop.advancing&&(stop.advancing.dwell>=4.1||!stop.advancing.active||stop.advancing.dwell===0))stop.advancing=undefined;
   if(!near)continue;
   for(const [i,seed] of stop.queue.entries()){
    const next=stop.places[i],prev=stop.advancing?stop.places[i+1]??next:next;
    const t=stop.advancing?clamp((stop.advancing.dwell-2.3)/1.8):1;
    const x=blend(prev.x,next.x,t),z=blend(prev.z,next.z,t),walking=t>0&&t<1;
    const turn=ease(t/.20)*(1-ease((t-.80)/.20));
    waiting.push({x,z,base:paving(x,z)??height(x,z)+.32,yaw:(1-turn)*Math.PI/2-stop.yaw,
     stride:walking?Math.sin(t*Math.PI*4)*Math.min(t*8,1,(1-t)*8):0,seed,busId:-1,tap:0,grip:0,umbrella:1,phase:'waiting'});
   }
  }
  for(const [a,{wait,seed}] of this.aboard){
   const t=a.dwell,where=t<=.95?wait:a.pose;
   if(Math.hypot(eye.x-where.x,eye.z-where.z)>BUS_DETAIL_DISTANCE)continue;
   const waitBase=paving(wait.x,wait.z)??height(wait.x,wait.z)+.32,yaw=a.pose.yaw,sideways=Math.PI/2;
   if(t<=.95){
    result.push({...wait,base:waitBase,yaw:sideways-yaw,stride:0,tap:0,grip:0,umbrella:1-ease((t-.04)/.88),busId:a.id,seed,phase:'waiting'});continue;
   }
   // Convert the stationary waiting point to the actual docked pose, including
   // small differences in the final stopping distance between trips.
   const c=Math.cos(yaw),s=Math.sin(yaw),dx=wait.x-a.pose.x,dz=wait.z-a.pose.z;
   const inward=clamp((t-.95)/2.15),aisle=clamp((t-4.25)/3.45);
   let x=blend(dx*c+dz*s,.46,inward),z=blend(-dx*s+dz*c,-4.13,inward);
   let facing=sideways;
   const tap=ease((t-3.10)/.29)*(1-ease((t-3.91)/.34));
   if(t>4.25){
    // Clear the driver and right-hand front seat before turning down the aisle.
    x=blend(.46,.12,ease(aisle/.31));z=blend(-4.13,-1.06,aisle);
    facing=sideways+sideways*ease(aisle/.24)+sideways*ease((aisle-.80)/.20);
   }
   const walking=t<3.10?inward:t>4.25?aisle:0;
   const stride=Math.sin((t-(t<3.1?.95:4.25))*7.2)*Math.min(1,walking*12,(1-walking)*12);
   busRoadMatrix(this.matrix,a.pose.x,a.pose.z,yaw,height);
   const kneel=a.served?0:busStopPose(t,a.route.busStop?.dwell??0).kneel;
   this.matrix.multiply(busBodyOffset(this.bodyOffset,a.suspension,kneel));
   const p=this.foot.set(x,BUS_FLOOR_Y,z).applyMatrix4(this.matrix);
   const deck=ease((BUS_SILL_X+.095-x)/.235),base=deck===1?p.y:blend(waitBase,p.y,deck);
   result.push({x:p.x,z:p.z,base,yaw:facing-yaw,stride,tap,grip:ease((t-7.3)/.6),
    busId:a.id,seed,umbrella:0,cabin:deck,feet:t<3.10?boardingFeet(dx*c+dz*s,inward,waitBase,p.y,base):undefined,phase:t>=7.7?'aboard':t>=3.1&&t<=4.25?'tapping':'walking'});
  }
  return result.concat(waiting);
 }
}
