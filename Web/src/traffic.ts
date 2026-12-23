import type {Municipal} from './municipal';
import {inSlipCrossing} from './gwanghwamun-slip';
import {BusSuspension} from './bus-suspension';
import type {TrafficLane} from './pilot-lanes';
import type {Point,Vehicle} from './simulation';
export type Circle=Point&{radius:number};
export type BusService={number:string;destination:string;via:string};
export type CorridorRoute={id:string;name:string;points:number[][];speed:number;level:number;busStop?:{distance:number;markerDistance?:number;name:string;osmId?:number;featureId?:number;arsId?:string;service?:BusService;dwell:number}};
export type CorridorData={version:number;routes:CorridorRoute[];edges:{id:string;start:string;end:string;way:number;name:string;level:number;lanes?:number;oneway?:boolean}[];nodes:Record<string,number[]>};
export type Route=CorridorRoute&{length:number;distances:number[];sajik?:{entry:number;exit:number;phase:number;turn:boolean};junction?:{entry:number;exit:number};slip?:{bar:number;merge:number;through:string}};
export type Agent={id:number;route:Route;distance:number;speed:number;active:boolean;wait:number;pullingAway?:boolean;squeeze?:number;pose:Vehicle;bus:boolean;dwell:number;served:boolean;suspension?:BusSuspension;braking?:boolean;committed?:string;yieldTime?:number;/** Metres still to back up, metres backed up, and seconds to wait afterwards. */back?:number;backed?:number;hold?:number};
export const SIGNALS=[{id:'jongno',x:20,z:420,radius:30},{id:'sajik',x:1,z:-129,radius:36}];
export function signalState(time:number,phase:number,signal='jongno'):'green'|'amber'|'red'{const cycle=signal==='sajik'?78:52,t=((time%cycle)+cycle)%cycle;const start=phase*26;return t>=start&&t<start+20?'green':t>=start+20&&t<start+23?'amber':'red';}
export function makeRoute(r:CorridorRoute):Route{let length=0;const distances=[0];for(let i=1;i<r.points.length;i++){length+=Math.hypot(r.points[i][0]-r.points[i-1][0],r.points[i][1]-r.points[i-1][1]);distances.push(length);}return {...r,length,distances};}
function atDistance(route:Route,d:number){
 let lo=1,hi=route.distances.length-1;
 while(lo<hi){const mid=(lo+hi)>>1;if(route.distances[mid]<d)lo=mid+1;else hi=mid;}
 const i=lo,a=route.points[i-1],b=route.points[i],span=route.distances[i]-route.distances[i-1],t=span?(d-route.distances[i-1])/span:0;
 return {x:a[0]+(b[0]-a[0])*t,z:a[1]+(b[1]-a[1])*t,i};
}
export function sample(route:Route,distance:number):Vehicle{
 const d=Math.max(0,Math.min(distance,route.length)),p=atDistance(route,d),i=p.i;
 let [ax,az]=route.points[i-1],[bx,bz]=route.points[i];
 // Estimate the vehicle's tangent across a wheelbase. Snapping yaw to one
 // GIS edge swings a long bus sideways into the next lane at every bend.
 if(d-route.distances[i-1]<2.5||route.distances[i]-d<2.5){
  const rear=atDistance(route,Math.max(0,d-2.5)),front=atDistance(route,Math.min(route.length,d+2.5));
  ax=rear.x;az=rear.z;bx=front.x;bz=front.z;
 }
 return {x:p.x,z:p.z,yaw:Math.atan2(bx-ax,az-bz),speed:0};
}
export function vehicleCircles(p:Point&{yaw:number},bus=false):Circle[]{return (bus?[-3.6,-1.8,0,1.8,3.6]:[-1.4,0,1.4]).map(d=>({x:p.x+Math.sin(p.yaw)*d,z:p.z-Math.cos(p.yaw)*d,radius:bus?1.55:1.2}));}
/** The body itself, 2 m wide, for contact with the player. The rounder hull above also holds the distance drivers like to keep. */
export function bodyCircles(p:Point&{yaw:number},bus=false):Circle[]{return (bus?[-4.2,-2.1,0,2.1,4.2]:[-1.6,-.55,.55,1.6]).map(d=>({x:p.x+Math.sin(p.yaw)*d,z:p.z-Math.cos(p.yaw)*d,radius:bus?1.3:1}));}
/** What a car moving at this speed can run into: nothing that has come up behind it. */
export function inTheWay(p:Point&{yaw:number;speed:number},bodies:Circle[]){const s=Math.sign(p.speed)||0;return s?bodies.filter(o=>((o.x-p.x)*Math.sin(p.yaw)-(o.z-p.z)*Math.cos(p.yaw))*s>-1.6):bodies;}
export function circlesOverlap(a:Circle[],b:Circle[],margin=0){return a.some(x=>b.some(y=>Math.hypot(x.x-y.x,x.z-y.z)<x.radius+y.radius+margin));}
export function signalPhase(route:Route){return route.name==='세종대로'?0:1;}
// These distances cover the same hull as vehicleCircles without allocating
// three to five temporary circles on every look-ahead probe.
function hits(p:Vehicle,bus:boolean,obstacles:Circle[],margin:number){
 const fx=Math.sin(p.yaw),fz=-Math.cos(p.yaw),radius=bus?1.55:1.2;
 for(const o of obstacles){
  const dx=o.x-p.x,dz=o.z-p.z,r=o.radius+radius+margin;
  const along=dx*fx+dz*fz,across=dx*fz-dz*fx;
  if(Math.abs(across)>=r)continue;
  const step=bus?1.8:1.4,n=bus?2:1,nearest=Math.max(-n,Math.min(n,Math.round(along/step)))*step;
  if((along-nearest)**2+across**2<r*r)return true;
 }
 return false;
}
/** Small deterministic traffic simulation. All calls happen under the player's fixed-step gate. */
export class Traffic {
 municipal?:Municipal;
 private speedCells=new Map<number,{x:number;z:number;yaw:number;index:number}>();
 private pace(a:Agent){
  if(!this.municipal)return Infinity;
  const {x,z,yaw}=a.pose;
  let cached=this.speedCells.get(a.id);
  if(!cached||Math.abs(cached.yaw-yaw)>.15||(x-cached.x)**2+(z-cached.z)**2>12**2){
   cached={x,z,yaw,index:this.municipal.match(x,z,Math.sin(yaw),-Math.cos(yaw))};
   this.speedCells.set(a.id,cached);
  }
  return this.municipal.moving(cached.index);
 }
 agents:Agent[]=[];time=0;sajikTime=0;recycled=0;routes:Route[];
 light(phase:number,signal:string){return signalState(signal==='sajik'?this.sajikTime:this.time,phase,signal);}
 /** Takes over a car that reaches the end of its lane in view; false keeps it here. */
 handover:(a:Agent)=>boolean=()=>false;
 private advanceSajikClock(dt:number){
  const boundary=(Math.floor(this.sajikTime/26)+1)*26,next=this.sajikTime+dt;
  // Extend all-red through the tail of a long turn. Each following approach
  // still receives its whole green interval when the box becomes clear.
  if(next>=boundary&&this.agents.some(a=>{
   const j=a.route.sajik;
   return a.active&&j&&a.distance<j.exit+(a.bus?5.2:2.6)&&
    (a.distance>j.entry+.15||a.committed==='sajik'&&a.distance>j.entry-(a.bus?5.7:3.05));
  })){this.sajikTime=boundary-.00001;return;}
  this.sajikTime=next;
 }
 constructor(data:CorridorData,seed=17,lanes?:TrafficLane[]){
  this.routes=data.routes.filter(r=>r.level===0&&r.points.length>1).map(makeRoute).filter(r=>r.length>100);
  const fleet:TrafficLane[]=lanes??this.routes.map(route=>({route,count:route.name==='세종대로'?7:3,busSlots:route.busStop?[1]:[]}));
  let random=(Math.abs(Math.floor(seed))||17)>>>0;
  const rand=()=>{random=(Math.imul(random,1664525)+1013904223)>>>0;return random/4294967296;};
  for(const {route:through,busRoute,count,busSlots} of fleet){
   const shift=lanes?rand()*.45:0;
   for(let i=0;i<count;i++){
    const phase=lanes?.length ? .12+shift+rand()*.31 : .15+(seed%7)*.01;
    const bus=busSlots.includes(i);
    const route=bus&&busRoute?busRoute:through;
    let distance=Math.min(route.length-10,40+(route.length-80)*(i+phase)/count);
    if(bus&&i===0&&route.busStop)distance=Math.min(distance,Math.max(8,route.busStop.distance-32));
    const box=route.sajik,insideBox=(d:number)=>box&&d>=box.entry-6&&d<=box.exit+6;
    if(box&&insideBox(distance))distance=box.entry-9;
    const pose=sample(route,distance);
    const a:Agent={id:this.agents.length,route,distance,speed:0,active:true,wait:0,pose,bus,suspension:bus?new BusSuspension():undefined,dwell:0,served:false};
    const existing=this.circles();
    a.active=!hits(pose,bus,existing,lanes?.length ? .20 : 4);
    if(lanes&&!a.active){
     for(const shift of [-8,8,-16,16,-26,26]){
      const d=distance+shift;if(d<8||d>route.length-8||insideBox(d))continue;
      const trial=sample(route,d);if(hits(trial,bus,existing,.2))continue;
      a.pose=trial;a.distance=d;a.active=true;break;
     }
    }
    this.agents.push(a);
   }
  }
 }
 circles(except=-1,near?:Point){return this.agents.filter(a=>a.active&&a.id!==except&&(!near||(a.pose.x-near.x)**2+(a.pose.z-near.z)**2<65**2)).flatMap(a=>vehicleCircles(a.pose,a.bus));}
 clear(p:Point,radius:number){return !circlesOverlap([{...p,radius}],this.circles(),1);}
 tick(dt:number,external:Circle[],visible:(p:Point)=>boolean,ready:(p:Point)=>boolean,externalBodies=external){
  this.time+=dt;this.advanceSajikClock(dt);
  // Keep hulls in world-space cells. A driver sees updates made by earlier
  // vehicles in the same fixed step, including spawns and portal removals.
  const bins=new Map<string,Set<Agent>>(),hulls=new Map<Agent,Circle[]>();
  const cell=(p:Point)=>Math.floor(p.x/40)+'_'+Math.floor(p.z/40);
  const record=(a:Agent)=>{const key=cell(a.pose);let bin=bins.get(key);if(!bin)bins.set(key,bin=new Set());
   bin.add(a);hulls.set(a,vehicleCircles(a.pose,a.bus));};
  for(const a of this.agents)if(a.active)record(a);
  const nearby=(p:Point,r:number,skip:Agent)=>{
   const out:Circle[]=external.filter(o=>Math.abs(o.x-p.x)<r+o.radius&&Math.abs(o.z-p.z)<r+o.radius);
   for(let x=Math.floor((p.x-r)/40);x<=Math.floor((p.x+r)/40);x++)for(let z=Math.floor((p.z-r)/40);z<=Math.floor((p.z+r)/40);z++){
    const bin=bins.get(x+'_'+z);if(bin)for(const b of bin)if(b!==skip)out.push(...hulls.get(b)!);
   }
   return out;
  };
  for(const a of this.agents){
   if(!a.active){const p=sample(a.route,8);if(!visible(p)&&ready(p)&&!hits(p,a.bus,nearby(p,18,a),.45)){a.active=true;a.distance=8;a.pose=p;a.speed=0;a.wait=0;a.back=a.hold=0;a.pullingAway=false;a.served=false;a.dwell=0;if(a.bus)a.suspension=new BusSuspension();a.committed=undefined;a.yieldTime=0;record(a);}continue;}
   const fromCell=cell(a.pose);let gap=Infinity,stopLimit=Infinity;
   // Two cars can meet nose to flank where lanes converge, each in the other's way. One backs up a little and lets the other go first.
   if(!a.back&&a.wait>50&&a.distance>14){
    const locked=this.agents.some(b=>b!==a&&b.active&&b.wait>20&&(b.id<a.id||a.wait>110)&&!b.back&&!b.hold&&
     Math.abs(b.pose.x-a.pose.x)<9&&Math.abs(b.pose.z-a.pose.z)<9&&hits(a.pose,a.bus,hulls.get(b)??[],.35));
    if(locked){a.back=3.4;a.backed=0;}
   }
   if(a.back){
    const step=Math.min(a.back,.9*dt),next=sample(a.route,a.distance-step),behind=nearby(next,14,a).filter(o=>(o.x-a.pose.x)*Math.sin(a.pose.yaw)-(o.z-a.pose.z)*Math.cos(a.pose.yaw)<-1);
    // Whoever stands beside it is no closer than before: only what is behind can stop it.
    if(hits(next,a.bus,behind,.15)||!ready(next))a.back=0;
    else{a.distance-=step;a.pose=next;a.back-=step;a.backed=(a.backed??0)+step;if(a.back<1e-6)a.back=0;}
    a.speed=0;a.braking=true;
    if(!a.back){if((a.backed??0)>.8)a.hold=6;a.wait=0;}
    if(cell(a.pose)!==fromCell)bins.get(fromCell)?.delete(a);
    record(a);continue;
   }
   if(a.hold){a.hold=Math.max(0,a.hold-dt);stopLimit=0;gap=0;}
   // Follow the actual path around bends, rather than checking only the current heading.
   const look=Math.max(15,a.speed*a.speed/6+12);
   const nearSignal=SIGNALS.some(s=>Math.hypot(s.x-a.pose.x,s.z-a.pose.z)<look+s.radius+16);
   const obstacles=nearby(a.pose,look+(nearSignal?90:12),a);
   // Only what lies within reach of the look-ahead can matter to it: the distance, half a bus and both radii.
   const reachable=obstacles.filter(o=>{const reach=look+8+o.radius;return (o.x-a.pose.x)**2+(o.z-a.pose.z)**2<reach*reach;});
   // A following car can enter the courtesy buffer around a bus's tail on a
   // bend. Probe ahead so the leading bus can move away. Every 25 cm of
   // actual movement still checks the physical envelope.
   // Two vehicles that met side by side would wait for each other for ever. After a long stand they pass with a hand's width; the player always keeps the full margin.
   if(a.wait>85)a.squeeze=8;else if(a.squeeze)a.squeeze=Math.max(0,a.squeeze-dt);
   // Two parallel queues can overlap courtesy buffers while their bodies are clear.
   // Once stopped side by side, let the leader pull away only along a clear swept path.
   const release:boolean=(a.wait>3||!!a.pullingAway)&&hits(a.pose,a.bus,external,.23)&&!circlesOverlap(bodyCircles(a.pose,a.bus),externalBodies,.03);
   // Keep checking body clearance until the buffers separate. Moving resets wait.
   a.pullingAway=release;
   const others=a.squeeze||release?reachable.filter(o=>!external.includes(o)):reachable,guests=a.squeeze?reachable.filter(o=>external.includes(o)):[];
   const touching=(p:Vehicle,margin:number)=>release?
    hits(p,a.bus,others,a.squeeze?-.55:margin)||circlesOverlap(bodyCircles(p,a.bus),externalBodies,.03):a.squeeze?hits(p,a.bus,others,-.55)||hits(p,a.bus,guests,margin):hits(p,a.bus,reachable,margin);
   if(reachable.length)for(let d=2;d<=look;d+=2){if(touching(sample(a.route,a.distance+d),.22)){gap=Math.max(0,d-2);break;}}
   for(const signal of SIGNALS){
    let entry=-1,exit=-1;
    const measured=signal.id==='sajik'?a.route.sajik:a.route.junction;
    if(signal.id==='sajik'&&!measured||signal.id==='jongno'&&a.route.slip)continue;
    if(measured){
     entry=measured.entry-a.distance;exit=measured.exit-a.distance;
     if(entry<0||entry>look+16){if(a.committed===signal.id)a.committed=undefined;continue;}
    }else{
     const distance=Math.hypot(a.pose.x-signal.x,a.pose.z-signal.z);
     if(distance<=signal.radius)continue;
     if(distance>look+signal.radius+15){if(a.committed===signal.id)a.committed=undefined;continue;}
     for(let d=0;d<=look+signal.radius*2+15;d+=2){
      const p=sample(a.route,a.distance+d),inside=Math.hypot(p.x-signal.x,p.z-signal.z)<signal.radius;
      if(inside&&entry<0)entry=d;
      if(!inside&&entry>=0){exit=d;break;}
     }
    }
    if(entry<0){if(a.committed===signal.id)a.committed=undefined;continue;}
    const phase=signal.id==='sajik'?a.route.sajik!.phase:signalPhase(a.route);
    const occupied=this.agents.some(b=>{
     if(!b.active||b.id===a.id)return false;
     if(signal.id==='sajik'){
      const box=b.route.sajik;
      return !!box&&box.phase!==phase&&b.distance>box.entry+.15&&b.distance<box.exit+(b.bus?5.2:2.6);
     }
     return signalPhase(b.route)!==phase&&(b.route.junction?b.distance>b.route.junction.entry+.15&&b.distance<b.route.junction.exit:Math.hypot(b.pose.x-signal.x,b.pose.z-signal.z)<signal.radius-1);
    });
    const blockedExit=exit>=0&&[3,7,11].some(d=>hits(sample(a.route,a.distance+exit+d),a.bus,obstacles,.22));
    const state=this.light(phase,signal.id);if(a.committed===signal.id&&(a.speed<.1||occupied||blockedExit))a.committed=undefined;if(state==='amber'&&a.speed*a.speed/12>Math.max(0,entry-(a.bus?7:4))&&!occupied&&!blockedExit)a.committed=signal.id;
    if((state!=='green'&&a.committed!==signal.id)||occupied||blockedExit){
     if(signal.id==='sajik'){
      stopLimit=Math.min(stopLimit,Math.max(0,entry-(a.bus?5.7:3.05)));
      gap=Math.min(gap,stopLimit+2);
     }else gap=Math.min(gap,Math.max(0,entry-(measured?(a.bus?3.8:1):(a.bus?7:4))));
    }
   }
   const slip=a.route.slip;
   if(slip){
    const toBar=slip.bar-5.7-a.distance;
    if(toBar>=-.15&&(a.yieldTime??0)<1){
     stopLimit=Math.min(stopLimit,Math.max(0,toBar));
     gap=Math.min(gap,Math.max(0,toBar)+2);
     if(toBar<.32&&a.speed<.2)a.yieldTime=(a.yieldTime??0)+dt;
    }
    if(toBar>=-.35&&external.some(p=>inSlipCrossing(p.x,p.z,p.radius))){
     stopLimit=Math.min(stopLimit,Math.max(0,toBar));
     gap=Math.min(gap,Math.max(0,toBar)+2);
    }
    // Wait upstream of the convergence while a southbound driver is about
    // to occupy the same lane. Once the bus has joined, normal following applies.
    const hold=slip.merge-22-a.distance;
    if(hold>=-.2&&hold<look){
     const join=sample(a.route,slip.merge),fx=Math.sin(join.yaw),fz=-Math.cos(join.yaw);
     const conflict=this.agents.some(b=>{
      if(!b.active||b.route.id!==slip.through)return false;
      const dx=join.x-b.pose.x,dz=join.z-b.pose.z,ahead=dx*fx+dz*fz;
      return Math.abs(dx*fz-dz*fx)<4&&ahead> -7&&ahead<7+b.speed*3.2;
     });
     if(conflict){gap=Math.min(gap,Math.max(0,hold)+2);stopLimit=Math.min(stopLimit,Math.max(0,hold));}
    }
   }
   const stop=a.route.busStop;
   if(a.bus&&stop&&!a.served){
    if(a.distance>stop.distance+3)a.served=true;
    else if(a.dwell>0||Math.abs(a.distance-stop.distance)<.4&&a.speed<.2){
     a.dwell+=dt;
     if(a.dwell>=stop.dwell)a.served=true;
     else stopLimit=0;
    }
    if(!a.served)gap=Math.min(gap,Math.max(0,stop.distance-a.distance+2));
   }
   const remaining=a.route.length-a.distance;
   if(remaining<8&&(!visible(a.pose)||this.handover(a))){a.active=false;a.speed=0;bins.get(fromCell)?.delete(a);this.recycled++;continue;}
   gap=Math.min(gap,Math.max(0,remaining-3));
   let target=Math.min(a.route.speed,this.pace(a),Math.sqrt(Math.max(0,2*3*(gap-2))));
   if(!ready(sample(a.route,a.distance+Math.max(12,a.speed*2))))target=0;
   const curve=a.route.sajik;
   if(slip&&a.distance>slip.bar-20&&a.distance<slip.merge+5)target=Math.min(target,4.6);
   if(curve?.turn&&a.distance>curve.entry-18&&a.distance<curve.exit)target=Math.min(target,5.5);
   const previousSpeed=a.speed,previousYaw=a.pose.yaw;
   a.speed=Math.max(0,a.speed+Math.max(-6*dt,Math.min((a.bus?1.4:2.2)*dt,target-a.speed)));
   const move=Math.min(a.speed*dt,stopLimit,Math.max(0,gap-.2)),steps=Math.max(1,Math.ceil(move/.25));
   for(let i=0;i<steps;i++){const next=sample(a.route,a.distance+move/steps);if(!ready(next)||touching(next,.05)){a.speed=0;break;}a.distance+=move/steps;a.pose=next;}
   a.suspension?.step(dt,previousSpeed,a.speed,previousYaw,a.pose.yaw);
   a.braking=a.speed<.35||a.speed<previousSpeed-.45*dt;
   a.pose.speed=a.speed;a.wait=a.speed<.1?a.wait+dt:0;
   const inQueue=curve&&a.distance>=curve.entry-350&&a.distance<=curve.exit+6;
   if(a.wait>(inQueue?200:104)&&!visible(a.pose)){a.active=false;a.speed=0;this.recycled++;}
   if(!a.active||cell(a.pose)!==fromCell)bins.get(fromCell)?.delete(a);
   if(a.active)record(a);
  }
 }
}
