import type {Municipal} from './municipal';
import {bodyCircles,circlesOverlap,vehicleCircles} from './traffic';
import {FarFleet,FleetLayer,fleetKind} from './fleet';
import {mappedAspect,type MappedStop} from './mapped-signals';
import {worldStyle} from './world-style';
import {BusSuspension} from './bus-suspension';
import {roadSurfaceLift} from './jongno-junction';
import * as T from 'three';
import {trafficContact} from './car-contact';
import {TrafficWheels} from './vehicle-wheels';
import {detailedCar} from './sedan';
import {seoulBus} from './seoul-bus';
import {busBodyOffset,distantBus,sedanRoadMatrix,busRoadMatrix,BUS_DETAIL_DISTANCE} from './bus-road';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {trafficReflections} from './car-reflections';
import {TrafficPlates} from './traffic-plates';
import {taxiLamps,TAXI_ORANGE,taxiPaint,taxiDisplays,addTaxiDisplay,taxiStatus,taxiPassenger,addTaxiLamp} from './taxi-lamp';
import {type Road} from './city';
// Background traffic on the mapped arterial network around the player, anywhere in Seoul. Cars keep to the right
// of two-way roads, follow one-way direction, queue behind each other and the player, and turn onto connected
// roads at shared OSM nodes. It is decorative density, separate from the signal-aware Sejong-daero pilot traffic.
const ARTERIAL=new Set(['motorway','trunk','primary','secondary','tertiary','motorway_link','trunk_link','primary_link','secondary_link','tertiary_link','unclassified']);
// Seoul's registered car colours are dominated by white, black and grey/silver.
const COLORS=['#eef0ef','#eef0ef','#e6e8e8','#1d2124','#24292c','#b9bfc2','#9aa1a5','#6e767b','#3b4a5e','#7b2f2c','#e6e1d6',TAXI_ORANGE];
type Lane={flow?:number[];call?:ReturnType<Municipal['boarding']>;pts:number[][];cum:number[];length:number;road:Road;offset:number;key:string;group:string;index:number;stops?:{s:number;id:number;axis:number;setback:number}[]};
export type Signal={id:number;x:number;z:number};
/** Illustrative fixed-time plan (not real timings): a 70 s cycle alternating north–south and east–west green, offset per mapped signal. */
export function signalGreen(time:number,id:number,axis:number,margin=0){const u=((time+id%70)%70+70)%70;return axis===0?u<31-margin:u>=35&&u<66-margin;}
export type AmbientCar={servedAt?:number;dwellUntil?:number;id:number;clearing?:{group:string;station:number;id:number};braking?:boolean;lane:Lane;s:number;speed:number;cruise:number;x:number;z:number;yaw:number;color:number;lat:number;changedAt:number;bus:number;suspension?:BusSuspension};
// Seoul city buses by route type: blue 간선 (trunk), green 지선 (branch), red 광역 (express to the suburbs).
export const BUS_COLORS=['#2b6fc9','#3faa48','#d23b2e'];
/** Marked lanes per direction from the mapped carriageway width (≈3.3 m each). Negative offsets are right of the way's centreline. */
export function laneCount(road:Road){if(road.lanes)return road.oneway?Math.max(1,Math.min(6,road.lanes)):Math.max(1,Math.min(5,Math.round(road.lanes/2)));return road.oneway?Math.max(1,Math.min(4,Math.round(road.width/3.3))):Math.max(1,Math.min(3,Math.floor(road.width/2/3.1)));}
function laneFrom(road:Road,reverse:boolean,index:number):Lane|undefined{const pts=reverse?[...road.points].reverse():road.points;const cum=[0];for(let i=1;i<pts.length;i++)cum.push(cum[i-1]+Math.hypot(pts[i][0]-pts[i-1][0],pts[i][1]-pts[i-1][1]));const length=cum[cum.length-1];if(length<15)return undefined;
 const n=laneCount(road),offset=road.oneway?-(road.width/2-(road.width/n)*(index+.5)):-(road.width/2/n)*(index+.5);
 const group=`${road.id}:${reverse?1:0}`;return {pts,cum,length,road,offset,key:`${group}:${index}`,group,index};}
// Bridges are draped on the shared terrain surface like every other road, so traffic may use them; tunnels (layer < 0) are not modelled.
export function arterialLanes(roads:Road[]){const lanes:Lane[]=[],seen=new Set<string>();for(const r of roads){if(!ARTERIAL.has(r.kind)||((r as Road&{layer?:number}).layer||0)<0)continue;
 for(const rev of r.oneway?[false]:[false,true])for(let i=0;i<laneCount(r);i++){const l=laneFrom(r,rev,i);if(l&&!seen.has(l.key)){seen.add(l.key);lanes.push(l);}}}return lanes;}
function pose(l:Lane,s:number,lat=l.offset){let i=1;while(i<l.cum.length-1&&l.cum[i]<s)i++;const a=l.pts[i-1],b=l.pts[i],seg=l.cum[i]-l.cum[i-1]||1,t=Math.max(0,Math.min(1,(s-l.cum[i-1])/seg)),dx=(b[0]-a[0])/seg,dz=(b[1]-a[1])/seg;
 // Right-hand traffic: the driver's right is (−dz, dx) in scene axes (+x east, +z south); negative offset moves left of travel.
 return {x:a[0]+(b[0]-a[0])*t-dz*-lat,z:a[1]+(b[1]-a[1])*t+dx*-lat,yaw:Math.atan2(dx,-dz)};}
/** Like pose, but runs straight on past the end of the lane: that is the middle of a junction. */
function beyond(l:Lane,s:number,lat:number){const over=s-l.length;if(over<=0)return pose(l,s,lat);const q=pose(l,l.length,lat);return {x:q.x+Math.sin(q.yaw)*over,z:q.z-Math.cos(q.yaw)*over,yaw:q.yaw};}
/** Refuse a cut-in across the swept lane inside the following driver's braking distance.
 * The lane samples are up to a few metres apart, so use segments, including around a bend. */
export function entersLane(q:{x:number;z:number;yaw:number},bus:boolean,path:readonly {x:number;z:number}[]){
 const sin=Math.sin(q.yaw),cos=Math.cos(q.yaw),safe=bus?2.8:2.55;
 for(let i=1;i<path.length;i++){
  const a=path[i-1],b=path[i],dx=b.x-a.x,dz=b.z-a.z,len=dx*dx+dz*dz||1;
  if(Math.abs(a.x-q.x)>12||Math.abs(a.z-q.z)>12)continue;
  for(const d of bus?[-4.2,-2.1,0,2.1,4.2]:[-1.6,0,1.6]){
   const x=q.x+sin*d-a.x,z=q.z-cos*d-a.z,t=Math.max(0,Math.min(1,(x*dx+z*dz)/len));
   if((x-t*dx)**2+(z-t*dz)**2<safe*safe)return true;
  }
 }
 return false;
}
/** A slow crossing car can already be just inside the reserved lane when
 * the player's stopping distance grows. Keep its nose out of the actual
 * braking path, even if it crossed the wider courtesy boundary earlier. */
export function crossesBrakingPath(before:{x:number;z:number;yaw:number},next:typeof before,bus:boolean,
 driver:{x:number;z:number;yaw:number;speed:number}){
 const fx=Math.sin(driver.yaw),fz=-Math.cos(driver.yaw),nose=bus?4.2:1.6;
 if(Math.abs(Math.sin(next.yaw-driver.yaw))<.6)return false;
 const x=next.x-driver.x+nose*Math.sin(next.yaw),z=next.z-driver.z-nose*Math.cos(next.yaw);
 const along=x*fx+z*fz,side=z*fx-x*fz;
 // 11 m/s² is the dry-road emergency brake. Include the front overhang,
 // hull radii and a short reaction interval.
 const clearance=bus?2.55:2.25;
 if(along<0||along>1.6+clearance+driver.speed*.2+driver.speed**2/22||Math.abs(side)>=clearance)return false;
 const old=(before.z-driver.z-nose*Math.cos(before.yaw))*fx-(before.x-driver.x+nose*Math.sin(before.yaw))*fz;
 return Math.abs(old)>=clearance;
}
/** When the player enters a stopped vehicle's buffer, its driver may pull
 * away, but must not keep inching closer while the player clears the turn. */
export function closingGap(before:{x:number;z:number;yaw:number},next:typeof before,bus:boolean,player:ReturnType<typeof bodyCircles>,margin=.08){
 const hull=bodyCircles(next,bus);
 if(!circlesOverlap(hull,player,margin))return false;
 const old=bodyCircles(before,bus);
 if(!circlesOverlap(old,player,margin))return true;
 for(let i=0;i<hull.length;i++)for(const p of player){
  const now=(hull[i].x-p.x)**2+(hull[i].z-p.z)**2;
  if(now<(hull[i].radius+p.radius+margin)**2&&now<(old[i].x-p.x)**2+(old[i].z-p.z)**2-1e-10)return true;
 }
 return false;
}
export class AmbientTraffic{
 cars:AmbientCar[]=[];time=0;private nextId=5000;private signals:Signal[]=[];private localStops=new Map<number,MappedStop[]>();private lanes:Lane[]=[];private byKey=new Map<string,Lane>();private starts=new Map<string,Lane[]>();private seed=1;
 municipal?:Municipal;
 matched=new Set<number>();busLines=new Set<number>();calls=0;peakCars=0;
 private prepareFlow(l:Lane){
  const m=this.municipal;if(!m)return;
  l.flow=[];
  for(let i=1;i<l.pts.length;i++){
   const a=l.pts[i-1],b=l.pts[i],d=l.cum[i]-l.cum[i-1]||1;
   const ix=m.match((a[0]+b[0])/2,(a[1]+b[1])/2,(b[0]-a[0])/d,(b[1]-a[1])/d,l.road.id);
   if(ix>=0)this.matched.add(ix);
   l.flow.push(ix);
  }
  if(!l.road.bridge&&l.index+1===laneCount(l.road))l.call=m.boarding(l.pts,l.cum,l.offset);
  if(l.call)this.busLines.add(l.call.id);
 }
 refreshFlow(){for(const l of this.lanes)this.prepareFlow(l);}
 private ceiling(c:AmbientCar){
  const l=c.lane;if(!l.flow||!this.municipal)return c.cruise;
  let i=0;while(i+1<l.flow.length&&l.cum[i+1]<c.s)i++;
  return Math.min(c.cruise,this.municipal.moving(l.flow[i]));
 }
 constructor(public max=140,private exclude:(x:number,z:number)=>boolean=()=>false){}
 /** Mapped OSM traffic_signals nodes; cars stop at them on red. */
 setSignals(list:Signal[]){this.signals=list;for(const l of this.lanes)this.attachStops(l);}
 setLocalStops(stops:MappedStop[]){
  this.localStops.clear();
  for(const s of stops){const list=this.localStops.get(s.road)??[];list.push(s);this.localStops.set(s.road,list);}
  for(const lane of this.lanes)this.attachStops(lane);
 }
 private attachStops(l:Lane){l.stops=[];if(l.road.bridge||(l.road.layer??0)!==0)return;const xs=l.pts.map(p=>p[0]),zs=l.pts.map(p=>p[1]),minx=Math.min(...xs)-5,maxx=Math.max(...xs)+5,minz=Math.min(...zs)-5,maxz=Math.max(...zs)+5;
  for(const sg of this.signals){if(sg.x<minx||sg.x>maxx||sg.z<minz||sg.z>maxz)continue;for(let i=1;i<l.pts.length;i++){const a=l.pts[i-1],b=l.pts[i],dx=b[0]-a[0],dz=b[1]-a[1],L2=dx*dx+dz*dz||1,t=Math.max(0,Math.min(1,((sg.x-a[0])*dx+(sg.z-a[1])*dz)/L2));if(Math.hypot(a[0]+dx*t-sg.x,a[1]+dz*t-sg.z)<4){l.stops.push({s:l.cum[i-1]+t*Math.sqrt(L2),id:sg.id,axis:Math.abs(dx)>Math.abs(dz)?1:0,setback:1.4});break;}}}
  for(const stop of this.localStops.get(l.road.id)??[]){
   let best=Infinity,station=0;
   for(let i=1;i<l.pts.length;i++){
    const a=l.pts[i-1],b=l.pts[i],len=l.cum[i]-l.cum[i-1];if(len<.01)continue;
    const dx=(b[0]-a[0])/len,dz=(b[1]-a[1])/len;if(dx*stop.dx+dz*stop.dz<.72)continue;
    const along=Math.max(0,Math.min(len,(stop.x-a[0])*dx+(stop.z-a[1])*dz));
    const distance=Math.hypot(a[0]+dx*along-stop.x,a[1]+dz*along-stop.z);
    if(distance<best){best=distance;station=l.cum[i-1]+along;}
   }
   if(best>4||station<.4)continue;
   // The local crossing includes the painted bar and supersedes the raw OSM node.
   l.stops=l.stops.filter(s=>Math.abs(s.s-station)>3);
   l.stops.push({s:station,id:stop.id,axis:stop.axis,setback:stop.setback});
  }
  l.stops.sort((a,b)=>a.s-b.s);}
 /** Collision circles in the same shape as pilot vehicles. */
 circles(near?:{x:number;z:number},preview=false){return this.cars.filter(c=>(!near||(c.x-near.x)**2+(c.z-near.z)**2<65**2)&&!this.apart(c,preview)).flatMap(c=>(c.bus?[-3.6,-1.8,0,1.8,3.6]:[-1.4,0,1.4]).map(d=>({x:c.x+Math.sin(c.yaw)*d,z:c.z-Math.cos(c.yaw)*d,radius:c.bus?1.55:1.2})));}
 /** Where the moving cars near a place will be in `t` seconds, for a driver who anticipates. */
 ahead(p:{x:number;z:number},t:number,preview=false){return this.cars.filter(c=>c.speed>1&&Math.hypot(c.x-p.x,c.z-p.z)<40&&!this.apart(c,preview)).flatMap(c=>{const q=beyond(c.lane,c.s+c.speed*t,c.lat);return (c.bus?[-3.6,-1.8,0,1.8,3.6]:[-1.4,0,1.4]).map(d=>({x:q.x+Math.sin(q.yaw)*d,z:q.z-Math.cos(q.yaw)*d,radius:c.bus?1.55:1.2}));});}
 /** Preview approaching ramps while moving. At a standstill only the actual level can keep us waiting. */
 hazards(p:{x:number;z:number;speed:number;yaw?:number}){
  // A ramp can converge with crossing traffic even at a crawl.
  const preview=Math.abs(p.speed)>.3;
  const nearby=[...this.circles(p,preview),...this.ahead(p,.6,preview),...this.ahead(p,1.2,preview)];
  // A car creeping up to the mouth of a side street is still a crossing hazard.
  // At walking speed the normal constant-speed preview cuts out. Cover the
  // last 1.5 m to its stop instead of assuming the car will stay where it is.
  if(preview&&p.yaw!==undefined)for(const c of this.cars){
   const left=c.lane.length-c.s;
   if(c.speed>1||left<=0||Math.abs(c.x-p.x)>40||Math.abs(c.z-p.z)>40||
      Math.abs(Math.sin(c.yaw-p.yaw))<(c.bus ? .2 : .45)||this.apart(c,true))continue;
   // A stalled merging car may roll forward before its speed is high
   // enough for the ordinary preview. Reserve its first metre of travel
   // while we are still approaching at driving speed.
   if(left>1.5){
    // At right angles a bus nose reaches the lane while its centre is
    // still over 6 m away. Keep its physical ends in view as we brake.
    if(c.bus){
     const hull=bodyCircles(c,true);
     nearby.push(hull[0],hull[hull.length-1]);
    }
    if(p.speed<4)continue;
    const side=(c.x-p.x)*Math.cos(p.yaw)+(c.z-p.z)*Math.sin(p.yaw);
    if(side*Math.sin(c.yaw-p.yaw)>=0||Math.abs(side)>(c.bus ? 7.6 : 5))continue;
   }
   nearby.push(...vehicleCircles(pose(c.lane,left<=1.5?c.lane.length:c.s+(c.bus?1.5:1),c.lat),!!c.bus));
  }
  return nearby;
 }
 private rand(){this.seed=(this.seed*16807)%2147483647;return this.seed/2147483647;}
 /** Takes over a car that is already on the road, exactly where it is. */
 adopt(p:{x:number;z:number;yaw:number},speed:number,colour:number,bus:boolean){
  let best:AmbientCar|undefined,score=4;
  for(const l of this.lanes)for(let i=1;i<l.pts.length;i++){const a=l.pts[i-1],b=l.pts[i],dx=b[0]-a[0],dz=b[1]-a[1],len=l.cum[i]-l.cum[i-1];if(len<.5||(dx*Math.sin(p.yaw)-dz*Math.cos(p.yaw))/len<.9)continue;
   const t=((p.x-a[0])*dx+(p.z-a[1])*dz)/(len*len);if(t<0||t>1)continue;const lat=((p.x-a[0])*dz-(p.z-a[1])*dx)/len,d=Math.abs(lat-l.offset);if(d>=score)continue;score=d;
   best={id:this.nextId,lane:l,s:l.cum[i-1]+t*len,speed,cruise:Math.max(8,speed),x:p.x,z:p.z,yaw:p.yaw,color:colour%COLORS.length,lat,changedAt:-10,bus:bus?1:0,suspension:bus?new BusSuspension():undefined};}
  if(!best)return false;this.nextId++;this.cars.push(best);return true;
 }
 /** Leaves room for a vehicle that has just arrived. */
 clearAround(p:{x:number;z:number},metres:number){this.cars=this.cars.filter(c=>{const q=pose(c.lane,c.s);return Math.hypot(q.x-p.x,q.z-p.z)>metres;});}
 /** Rebuild the lane graph from nearby mapped roads and keep or reseed cars. */
 setRoads(roads:Road[],center:{x:number;z:number},radius=650,keepClear:{x:number;z:number}[]=[]){
  this.lanes=arterialLanes(roads.filter(r=>r.points.some(p=>Math.hypot(p[0]-center.x,p[1]-center.z)<radius)&&!r.points.some(p=>this.exclude(p[0],p[1]))));this.starts.clear();
  for(const l of this.lanes){this.prepareFlow(l);this.attachStops(l);const k=l.pts[0].join(',');let list=this.starts.get(k);if(!list)this.starts.set(k,list=[]);list.push(l);}
  const lanesByKey=this.byKey=new Map(this.lanes.map(l=>[l.key,l]));
  this.cars=this.cars.filter(c=>{const lane=lanesByKey.get(c.lane.key);if(!lane)return false;
   // A newly loaded tile can cut the same road differently: find the car's place on it again, so that it stays where it is.
   if(lane!==c.lane){let best=Infinity,at=0;for(let i=1;i<lane.pts.length;i++){const a=lane.pts[i-1],b=lane.pts[i],dx=b[0]-a[0],dz=b[1]-a[1],len=lane.cum[i]-lane.cum[i-1];if(len<.01)continue;const t=Math.max(0,Math.min(1,((c.x-a[0])*dx+(c.z-a[1])*dz)/(len*len))),q=pose(lane,lane.cum[i-1]+t*len,c.lat),d=Math.hypot(q.x-c.x,q.z-c.z);if(d<best){best=d;at=lane.cum[i-1]+t*len;}}
    if(best>2.5)return false;c.lane=lane;c.s=at;}
   return true;});
  const capacity=Math.round(this.max*(this.municipal?.density(center)??1));
  const total=this.lanes.reduce((n,l)=>n+l.length,0);
  for(const l of this.lanes){if(this.cars.length>=capacity)break;const want=Math.floor(l.length/total*capacity);for(let k=0;k<want&&this.cars.length<capacity;k++){const s=(k+.3+this.rand()*.4)*l.length/Math.max(1,want);const p=pose(l,s);if(keepClear.some(o=>Math.hypot(o.x-p.x,o.z-p.z)<45))continue;const bus=this.municipal?(l.call&&this.rand()<Math.min(.72,5/(l.call.gap||15))?l.call.type:0):this.rand()<.085?1+Math.floor(this.rand()*3):0;this.cars.push({id:this.nextId++,lane:l,s,speed:0,cruise:(()=>{const lim=l.road.maxspeed;const base=lim?lim/3.6*(.72+this.rand()*.22):9+this.rand()*6;return bus?Math.min(base,8+this.rand()*3):base;})(),...p,color:Math.floor(this.rand()*COLORS.length),lat:l.offset,changedAt:-10,bus,suspension:bus?new BusSuspension():undefined});}}
 }
 /** Advance with simple car-following on each lane; the player and pilot vehicles are obstacles. */
 /** Whether a car standing at this pose would touch someone else's vehicle, or a person. */
 private touches(q:{x:number;z:number;yaw:number},bus:boolean,others:{x:number;z:number;yaw?:number}[],margin:number){
  const own=bus?[-4.4,-2.2,0,2.2,4.4]:[-1.4,0,1.4],radius=bus?1.4:1.2,sx=Math.sin(q.yaw),sz=-Math.cos(q.yaw);
  return others.some(o=>Math.hypot(o.x-q.x,o.z-q.z)<12&&(o.yaw===undefined?[0]:[-1.4,0,1.4]).some(e=>{const x=o.x+Math.sin(o.yaw??0)*e,z=o.z-Math.cos(o.yaw??0)*e;return own.some(d=>Math.hypot(q.x+sx*d-x,q.z+sz*d-z)<radius+1.2+margin);}));}
 private held=new Map<number,number>();
 untangle=false;
 /** True for a car on another level than the player, on a flyover above or a road below: the two never meet. */
 apart:(c:AmbientCar,preview?:boolean)=>boolean=()=>false;
 /** `claim` is the stretch the player is about to drive over: cars that would cross it wait, cars already on it move on. */
 tick(dt:number,everyone:{x:number;z:number;yaw?:number}[],wanted:readonly {x:number;z:number}[]=[]){this.time+=dt;
  this.peakCars=Math.max(this.peakCars,this.cars.length);
  const driver=everyone[0] as {x:number;z:number;yaw?:number;speed?:number}|undefined,speed=Math.abs(driver?.speed??0);
  const playerHull=driver?.yaw===undefined?undefined:bodyCircles({x:driver.x,z:driver.z,yaw:driver.yaw});
  const reserved=speed>1&&wanted.length>1?wanted.filter(q=>(q.x-wanted[0].x)**2+(q.z-wanted[0].z)**2<(6+speed*.45+speed*speed/12)**2):[];
  const byLane=new Map<string,AmbientCar[]>();for(const c of this.cars){let l=byLane.get(c.lane.key);if(!l)byLane.set(c.lane.key,l=[]);l.push(c);}
  for(const list of byLane.values())list.sort((a,b)=>a.s-b.s);
  for(const list of byLane.values())for(let i=0;i<list.length;i++){const c=list[i],ahead=list[i+1],apart=this.apart(c),claim=apart&&!this.apart(c,true)&&c.speed>1.5?wanted:apart?[]:wanted;
   // Most city traffic is hundreds of metres from the scripted avenue. Only neighbours
   // inside the longest following probe can affect this step.
   const obstacles=apart?[]:everyone.filter(o=>Math.abs(o.x-c.x)<38&&Math.abs(o.z-c.z)<38);let gap=ahead?ahead.s-c.s-(ahead.bus||c.bus?8.5:5):Infinity;
   const fx=Math.sin(c.yaw),fz=-Math.cos(c.yaw);for(const o of obstacles){const dx=o.x-c.x,dz=o.z-c.z,along=dx*fx+dz*fz,side=Math.abs(dx*fz-dz*fx);if(along>0&&along<30&&side<2.4)gap=Math.min(gap,along-6);}
   // Give way to the player: look along this car's own lane, round its bend, for the stretch the player needs.
   // The player has waited long enough for a knot at a junction to clear: whoever stands in the way drives on elsewhere.
   if(this.untangle&&!apart&&c.speed<.3&&([-2.4,0,2.4].some(d=>claim.some(o=>Math.hypot(o.x-c.x-fx*d,o.z-c.z-fz*d)<3))||this.touches(c,!!c.bus,everyone.slice(0,1),.1))){const l=this.lanes[Math.floor(this.rand()*this.lanes.length)],at=this.rand()*l.length,q=pose(l,at);if(!everyone.some(o=>Math.hypot(o.x-q.x,o.z-q.z)<90)){this.held.delete(c.id);c.lane=l;c.s=at;c.lat=l.offset;Object.assign(c,q);continue;}}
   // Two who wait for each other: after a while this one goes first.
   const bold=(this.held.get(c.id)??0)>8;
   if(!bold&&claim.length&&Math.hypot(claim[0].x-c.x,claim[0].z-c.z)<75){const reach=c.bus?5.8:2.6,crosses=(d:number,r=2.7)=>{const q=beyond(c.lane,c.s+d,c.lat);return claim.some(o=>Math.abs(o.x-q.x)<r&&Math.abs(o.z-q.z)<r&&Math.hypot(o.x-q.x,o.z-q.z)<r);};
    // Someone beside the player going the same way merges or passes; only those who come across wait short of the lane.
    const sight=Math.max(34,c.speed*c.speed/9+10),end=claim[claim.length-1],along=((end.x-claim[0].x)*fx+(end.z-claim[0].z)*fz)/(Math.hypot(end.x-claim[0].x,end.z-claim[0].z)||1)>.87;
    if(![-reach+.6,0,reach].some(d=>crosses(d,along?3:2.2)))for(let d=reach+(along?1:.1);d<sight;d+=1.5)if(crosses(d)){const room=d-reach-(along?1.2:0);if(room>=c.speed*c.speed/14-(along?1:.3))gap=Math.min(gap,Math.max(0,room-(along?0:2.4)));break;}}
   let signalGap=Infinity;
   if(c.clearing&&(c.clearing.group!==c.lane.group||c.s>c.clearing.station||c.speed<.2))c.clearing=undefined;
   for(const stop of c.lane.stops??[]){
    const toCrossing=stop.s-c.s;if(toCrossing<0)continue;if(toCrossing>65)break;
    const toBar=toCrossing-stop.setback-(c.bus?5.2:2.4)-.25;
    if(toBar<-.2)continue; // The front bumper already entered the crossing.
    const aspect=mappedAspect(this.time,stop.id,stop.axis);
    if(aspect==='amber'&&c.speed>.2&&toBar<c.speed*c.speed/10)c.clearing={group:c.lane.group,station:stop.s,id:stop.id};
    const clearing=c.clearing?.id===stop.id&&Math.abs(c.clearing.station-stop.s)<1;
    if(aspect!=='green'&&!clearing){
     signalGap=Math.max(0,toBar);break;
    }
   }
   // A scheduled bus already in the kerb lane serves only a stop ahead.
   const call=c.bus?c.lane.call:undefined;
   if(call&&call.stop[0]!==c.servedAt){
    const metres=call.s-c.s-3.6;
    if(metres>=0&&metres<50){
     signalGap=Math.min(signalGap,metres);
     if(metres<.35&&c.speed<.45){
      c.servedAt=call.stop[0];c.dwellUntil=this.time+6;this.calls++;
     }
    }
   }
   if((c.dwellUntil??0)>this.time)signalGap=0;
   // Overtake: a held-up car moves to an adjacent lane of the same carriageway when there is room beside and ahead.
   if(!call&&gap<18&&c.speed<c.cruise*.7&&this.time-c.changedAt>4){for(const side of [1,-1]){const sib=this.byKey.get(c.lane.group+':'+(c.lane.index+side));if(!sib)continue;const others=byLane.get(sib.key)||[];if(others.some(o=>o.s>c.s-9&&o.s<c.s+gap+12))continue;if(obstacles.some(o=>{const q=pose(sib,c.s),dx=o.x-q.x,dz=o.z-q.z,along=dx*Math.sin(q.yaw)-dz*Math.cos(q.yaw);return along>-14&&along<20&&Math.abs(dx*Math.cos(q.yaw)+dz*Math.sin(q.yaw))<2.6;}))continue;c.lane=sib;c.changedAt=this.time;gap=Infinity;break;}}
   gap=Math.min(gap,signalGap);
   const previousSpeed=c.speed,previousYaw=c.yaw,before={lane:c.lane,s:c.s,lat:c.lat,x:c.x,z:c.z,yaw:c.yaw};
   const target=gap<=0?0:Math.min(this.ceiling(c),Math.sqrt(Math.max(0,2*3.5*gap)));c.speed+=Math.max(-7*dt,Math.min(2.2*dt,target-c.speed));if(c.speed<0)c.speed=0;c.braking=c.speed<.35||c.speed<previousSpeed-.45*dt;const step=c.speed*dt;c.s+=Math.min(step,signalGap);if(step>signalGap)c.speed=0;
   if(c.s>=c.lane.length){const end=c.lane.pts[c.lane.pts.length-1],next=(this.starts.get(end.join(','))||[]).filter(l=>l.road.id!==c.lane.road.id);
    if(next.length){
     // Turning in front of the player, or onto them, has to wait.
     const free=next.filter(l=>{return [0,3,6].every(d=>{const q=pose(l,Math.min(d,l.length),d?l.offset:c.lat);return !this.touches(q,!!c.bus,obstacles,bold?-.2:.5)&&(bold||!claim.some(o=>Math.hypot(o.x-q.x,o.z-q.z)<3));});});
     if(!free.length){Object.assign(c,before,{s:Math.min(before.s,c.lane.length),speed:0});this.held.set(c.id,(this.held.get(c.id)??0)+dt);if(this.held.get(c.id)!<25)continue;this.held.delete(c.id);const l=this.lanes[Math.floor(this.rand()*this.lanes.length)],at=this.rand()*l.length,q=pose(l,at);if(!everyone.some(o=>Math.hypot(o.x-q.x,o.z-q.z)<60)){c.lane=l;c.s=at;c.lat=l.offset;Object.assign(c,q);}continue;}
     // Sample a connected way, then carry the current lane through straight
     // map splits. A free lane on the far side may be separated by occupied lanes.
     let chosen=free[Math.floor(this.rand()*free.length)];
     const continuation=call&&free.find(l=>l.call?.id===call.id&&l.call.seq===call.seq+1);
     if(continuation)chosen=continuation;
     else if(Math.cos(pose(chosen,0).yaw-c.yaw)>.94){
      for(const lane of free)if(lane.group===chosen.group&&Math.abs(lane.offset-c.lat)<Math.abs(chosen.offset-c.lat))chosen=lane;
     }
     c.lane=chosen;c.s=0;}else{const l=this.lanes[Math.floor(this.rand()*this.lanes.length)];if(l){c.lane=l;c.s=this.rand()*l.length*.5;const q=pose(l,c.s);if(everyone.some(o=>Math.hypot(o.x-q.x,o.z-q.z)<30)){Object.assign(c,before,{speed:0});continue;}if(c.bus)c.suspension=new BusSuspension();c.lat=c.lane.offset;Object.assign(c,pose(c.lane,c.s));continue;}}}
   // Keep lane changes gradual, including when the available lane count changes.
   // A stationary car must not slide sideways through a queue.
   const lateralStep=Math.min(1.65*dt,Math.max(0,c.speed)*dt*.45);
   c.lat+=Math.max(-lateralStep,Math.min(lateralStep,(c.lane.offset-c.lat)*Math.min(1,dt*1.6)));
   Object.assign(c,pose(c.lane,Math.min(c.s,c.lane.length),c.lat));
   // Recheck after steering: a vertex, merge or lane change may move a car sideways
   // even if the centreline was clear in the longitudinal following probe.
   if(reserved.length&&claim.length&&Math.abs(c.x-reserved[0].x)<44&&Math.abs(c.z-reserved[0].z)<44&&
      entersLane(c,!!c.bus,reserved)&&!entersLane(before,!!c.bus,reserved)){
    // If only the lane change is unsafe, keep travelling in the original
    // lane. Stopping dead alongside the player can turn a merge into a crash.
    if(c.lane===before.lane&&c.lat!==before.lat){
     c.lat=before.lat;
     Object.assign(c,pose(c.lane,c.s,c.lat));
    }
    if(entersLane(c,!!c.bus,reserved))Object.assign(c,before,{speed:0,braking:true});
   }
   // Never drive into the player or the pilot traffic: wait instead. Two that wait for each other would stand for ever, so this one goes elsewhere in the end.
   if(obstacles.length&&this.touches(c,!!c.bus,obstacles,.35)&&!this.touches(before,!!c.bus,obstacles,-.05)){
    // Changing lanes beside someone: stay in the old lane line for now. Only something in front is a reason to stop.
    if(c.lane===before.lane){c.lat=before.lat;Object.assign(c,pose(c.lane,Math.min(c.s,c.lane.length),c.lat));}
    if(this.touches(c,!!c.bus,obstacles.filter(o=>(o.x-c.x)*fx+(o.z-c.z)*fz>-1),.35))Object.assign(c,before,{speed:0});}
   // A lane change or a sharp change of direction can sweep the rear across a
   // following driver. Keep the physical guard even when that driver is behind.
   if(obstacles.length&&this.touches(c,!!c.bus,obstacles,0)&&!this.touches(before,!!c.bus,obstacles,0))
    Object.assign(c,before,{speed:0});
   if(!apart&&driver?.yaw!==undefined&&(driver.speed??0)>3&&previousSpeed<2&&
      Math.abs(c.x-driver.x)<30&&Math.abs(c.z-driver.z)<30&&
      crossesBrakingPath(before,c,!!c.bus,{x:driver.x,z:driver.z,yaw:driver.yaw,speed:driver.speed!}))
    Object.assign(c,before,{speed:0,braking:true});
   // A car already inside the comfort buffer may move away, but must never
   // swing through the actual player hull at a sharp lane vertex.
   if(!apart&&playerHull&&driver&&(c.x-driver.x)**2+(c.z-driver.z)**2<100&&
      closingGap(before,c,!!c.bus,playerHull,
       // The tail swings outward as the player turns away from a crossing
       // bus. Leave space until the rear bumper has cleared its nose.
       c.bus&&speed>1&&Math.abs(Math.sin(c.yaw-driver.yaw!))>.2 ? .45 : .08))
    Object.assign(c,before,{speed:0,braking:true});
   if(c.speed<.2&&obstacles.some(o=>Math.hypot(o.x-c.x,o.z-c.z)<22)){const t=(this.held.get(c.id)??0)+dt;this.held.set(c.id,t);
    if(t>30){this.held.delete(c.id);const l=this.lanes[Math.floor(this.rand()*this.lanes.length)],s=this.rand()*(l?.length??0),q=l&&pose(l,s);if(q&&!everyone.some(o=>Math.hypot(o.x-q.x,o.z-q.z)<60)){c.lane=l;c.s=s;c.lat=l.offset;Object.assign(c,q);continue;}}}
   else if(c.speed>1)this.held.delete(c.id);
   c.suspension?.step(dt,previousSpeed,c.speed,previousYaw,c.yaw);}
 }
 static colors=COLORS;
}
// Five cross-sections retain the hood, windscreen, rear glass and boot as a car
// changes detail in traffic. The roof stays body-coloured through the transition.
export function distantSedan(){
 const pos:number[]=[],colors:number[]=[];
 type Vertex=[number,number,number];
 function quad(a:Vertex,b:Vertex,c:Vertex,d:Vertex,shade:number){
  for(const point of [a,b,c,a,c,d]){pos.push(...point);colors.push(shade,shade,shade);}
 }
 const rings:Vertex[][]=[];
 for(const [z,half,belt,roof,top] of [
  [-2.30,.75,.79,.70,.83],[-1.22,.89,1.00,.85,1.04],[-.42,.91,1.04,.69,1.56],
  [.34,.92,1.07,.67,1.59],[1.48,.89,1.02,.80,1.08],[2.28,.82,.87,.77,.94]
 ]){
  rings.push([[-half*.96,.31,z],[-half,belt,z],[-roof,top,z],[roof,top,z],[half,belt,z],[half*.96,.31,z]]);
 }
 for(let r=1;r<rings.length;r++)for(let k=0;k<5;k++){
  const glass=(k===1||k===3)&&r>=2&&r<=4||k===2&&(r===2||r===4);
  quad(rings[r][k],rings[r][k+1],rings[r-1][k+1],rings[r-1][k],glass ? .16 : 1);
 }
 for(const index of [0,rings.length-1]){
  const ring=rings[index];const face=(a:number,b:number,c:number,d:number)=>index!==0?quad(ring[d],ring[c],ring[b],ring[a],1):quad(ring[a],ring[b],ring[c],ring[d],1);
  face(0,1,4,5);face(1,2,3,4);
 }
 for(const side of [-1,1])for(const z of [-1.36,1.38]){
  const wheel=new T.CylinderGeometry(.33,.33,.16,8).rotateZ(Math.PI/2).translate(side*.85,.33,z).toNonIndexed();
  const points=wheel.getAttribute('position');for(let i=0;i<points.count;i++){pos.push(points.getX(i),points.getY(i),points.getZ(i));colors.push(.035,.035,.035);}wheel.dispose();
 }
 const mesh=new T.BufferGeometry();mesh.setAttribute('position',new T.Float32BufferAttribute(pos,3));mesh.setAttribute('color',new T.Float32BufferAttribute(colors,3));mesh.computeVertexNormals();return mesh;
}
export class AmbientTrafficView{
 private fleet:FleetLayer;private farFleet:FarFleet;
 static NEAR=30;
 private bodyOffset=new T.Matrix4();private wheels:TrafficWheels;private contact=trafficContact(AmbientTrafficView.NEAR);private busContact:T.InstancedMesh;
 private reflections:ReturnType<typeof trafficReflections>;
 private plates:TrafficPlates;private displays:T.InstancedMesh;private passengers:T.InstancedMesh[];private brakes!:T.InstancedMesh;
 private lamps:T.InstancedMesh;
 private meshes:T.InstancedMesh[]=[];private buses:T.InstancedMesh[][]=[];private farBuses:T.InstancedMesh[]=[];private proxy:T.InstancedMesh;
 /** Camera position for level of detail: only the nearest cars get the full model (each ~18k triangles, drawn again for shadows). */
 eye=new T.Vector3();
 constructor(private sim:AmbientTraffic,scene:T.Scene){this.fleet=new FleetLayer(scene,AmbientTrafficView.NEAR,'Traffic');this.farFleet=new FarFleet(scene,sim.max,'Traffic');this.busContact=trafficContact(sim.max,true);scene.add(this.contact,this.busContact);this.wheels=new TrafficWheels(scene,AmbientTrafficView.NEAR,sim.max);this.lamps=taxiLamps(sim.max);scene.add(this.lamps);const template=detailedCar('#ffffff',false,true);template.updateMatrixWorld(true);
 this.reflections=trafficReflections(template.userData.bodyMaterial,template.userData.glassMaterial,AmbientTrafficView.NEAR);
  this.plates=new TrafficPlates(scene,AmbientTrafficView.NEAR,template.userData.plateDepth);
  this.displays=taxiDisplays(sim.max);this.passengers=taxiPassenger(scene,AmbientTrafficView.NEAR);scene.add(this.displays);
  // One draw call per material instead of one per car part: the parts are merged in car space.
  const byMat=new Map<T.Material,T.BufferGeometry[]>();const bodyMat:T.Material=template.userData.bodyMaterial;template.traverse(o=>{if(!(o instanceof T.Mesh)||Array.isArray(o.material))return;let g=o.geometry.clone().applyMatrix4(o.matrixWorld);if(g.index)g=g.toNonIndexed();for(const k of Object.keys(g.attributes))if(!['position','normal','uv'].includes(k))g.deleteAttribute(k);if(!g.getAttribute('uv'))g.setAttribute('uv',new T.Float32BufferAttribute(new Float32Array(g.getAttribute('position').count*2),2));const l=byMat.get(o.material)||[];l.push(g);byMat.set(o.material,l);});
  const parts=[...byMat.entries()].sort((a,b)=>(a[0]===bodyMat?-1:0)-(b[0]===bodyMat?-1:0)).map(([mat,gs])=>({material:mat,geometry:mergeGeometries(gs)}));
  for(const [i,child] of parts.entries()){this.reflections.bind(child.geometry,child.material);const mesh=new T.InstancedMesh(child.geometry,child.material,sim.max);mesh.castShadow=!child.material.transparent;mesh.receiveShadow=true;mesh.frustumCulled=false;mesh.count=0;if(i===0)for(let j=0;j<sim.max;j++)mesh.setColorAt(j,new T.Color('#ffffff'));this.meshes.push(mesh);scene.add(mesh);
   if(child.material===template.userData.brakeMaterial){
    this.brakes=new T.InstancedMesh(child.geometry,new T.MeshBasicMaterial({color:'#ff3728',toneMapped:false,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-2}),AmbientTrafficView.NEAR);
    this.brakes.name='Ambient sedan brake lenses';this.brakes.frustumCulled=false;this.brakes.count=0;scene.add(this.brakes);
   }
  }
  for(const color of BUS_COLORS){const list:T.InstancedMesh[]=[];seoulBus(color,false,0,true).traverse(child=>{if(!(child instanceof T.Mesh))return;child.updateWorldMatrix(true,false);const g=child.geometry.clone().applyMatrix4(child.matrixWorld);const mesh=new T.InstancedMesh(g,child.material,Math.ceil(sim.max/4));mesh.castShadow=child.castShadow;mesh.receiveShadow=true;mesh.frustumCulled=false;mesh.count=0;list.push(mesh);scene.add(mesh);});this.buses.push(list);const far=distantBus(color,sim.max);scene.add(far);this.farBuses.push(far);}
  const merged=distantSedan();
  this.proxy=new T.InstancedMesh(merged,new T.MeshStandardMaterial({vertexColors:true,roughness:.45,metalness:.3}),sim.max);this.proxy.castShadow=true;this.proxy.receiveShadow=true;this.proxy.frustumCulled=false;this.proxy.count=0;for(let j=0;j<sim.max;j++)this.proxy.setColorAt(j,new T.Color('#ffffff'));scene.add(this.proxy);}
 update(height:(x:number,z:number,road:Road)=>number,hidden=false){const m=new T.Matrix4(),q=new T.Quaternion(),p=new T.Vector3(),one=new T.Vector3(1,1,1),up=new T.Vector3(0,1,0),color=new T.Color();
  this.wheels.reset();this.plates.reset();for(const seat of this.passengers)seat.count=0;this.displays.count=this.brakes.count=0;this.contact.count=this.busContact.count=0;
  const all=hidden?[]:this.sim.cars,cars=all.filter(c=>!c.bus);
  this.buses.forEach((list,k)=>{
   const far=this.farBuses[k];far.count=0;let near=0;
   for(const car of all){
    if(car.bus!==k+1)continue;
    busRoadMatrix(m,car.x,car.z,car.yaw,(x,z)=>height(x,z,car.lane.road));
    const distanceSq=(car.x-this.eye.x)**2+(car.z-this.eye.z)**2,isNear=distanceSq<=BUS_DETAIL_DISTANCE**2;
    if(isNear&&near<list[0].instanceMatrix.count){this.busContact.setMatrixAt(this.busContact.count++,m);this.wheels.add(car,car,m,true,distanceSq);m.multiply(busBodyOffset(this.bodyOffset,car.suspension));for(const mesh of list)mesh.setMatrixAt(near,m);near++;}
    else far.setMatrixAt(far.count++,m);
   }
   for(const mesh of list){mesh.count=near;mesh.visible=near>0;mesh.instanceMatrix.needsUpdate=true;}
   far.visible=far.count>0;far.instanceMatrix.needsUpdate=true;
  });
  const e=this.eye,byDist=cars.map(c=>({c,d:(c.x-e.x)**2+(c.z-e.z)**2})).sort((a,b)=>a.d-b.d),near=byDist.filter(o=>o.d<100**2).slice(0,AmbientTrafficView.NEAR).map(o=>o.c),far=byDist.slice(near.length).map(o=>o.c);
  this.lamps.count=0;
  const fleet=this.fleet.begin(),farFleet=this.farFleet.begin();let procedural=0;
  near.forEach(c=>{
   sedanRoadMatrix(m,c.x,c.z,c.yaw,(x,z)=>height(x,z,c.lane.road));
   this.contact.setMatrixAt(this.contact.count++,m);
   const taxi=COLORS[c.color]===TAXI_ORANGE;
   if(fleet&&this.fleet.add(m,taxi?'taxi':fleetKind(c.id),color.set(COLORS[c.color]),c.id,c.braking,{id:c,x:c.x,z:c.z,yaw:c.yaw}))return;
   const i=procedural++;this.wheels.add(c,c,m,false,(c.x-e.x)**2+(c.z-e.z)**2);
   this.reflections.set(i,c.x,c.z,1-worldStyle.night.value);
   this.plates.add(m,c.id,taxi);
   if(taxi){addTaxiLamp(this.lamps,m,c.id);addTaxiDisplay(this.displays,m,c.id);
    if(taxiStatus(c.id)==='occupied')for(const seat of this.passengers)seat.setMatrixAt(seat.count++,m);
   }
   if(c.braking)this.brakes.setMatrixAt(this.brakes.count++,m);
   for(const mesh of this.meshes)mesh.setMatrixAt(i,m);
   this.meshes[0].setColorAt(i,color.set(taxi?taxiPaint(c.id):COLORS[c.color]));
  });
  let distant=0;
  far.forEach(c=>{
   p.set(c.x,height(c.x,c.z,c.lane.road)+roadSurfaceLift(c.x,c.z),c.z);q.setFromAxisAngle(up,-c.yaw);m.compose(p,q,one);
   const taxi=COLORS[c.color]===TAXI_ORANGE;if(farFleet&&this.farFleet.add(m,taxi?'taxi':fleetKind(c.id),color.set(COLORS[c.color])))return;const i=distant++;if(taxi){addTaxiLamp(this.lamps,m,c.id);addTaxiDisplay(this.displays,m,c.id,true);}
   this.proxy.setMatrixAt(i,m);this.proxy.setColorAt(i,color.set(taxi?taxiPaint(c.id):COLORS[c.color]));
  });
  this.brakes.instanceMatrix.needsUpdate=true;this.plates.finish();for(const seat of this.passengers)seat.instanceMatrix.needsUpdate=true;
  this.wheels.finish();this.contact.instanceMatrix.needsUpdate=this.busContact.instanceMatrix.needsUpdate=true;
  this.lamps.instanceMatrix.needsUpdate=true;
  this.proxy.count=distant;this.proxy.visible=distant>0;this.proxy.instanceMatrix.needsUpdate=true;if(this.proxy.instanceColor)this.proxy.instanceColor.needsUpdate=true;
  this.fleet.finish();this.farFleet.finish();
  for(const mesh of this.meshes){mesh.count=procedural;mesh.visible=procedural>0;mesh.instanceMatrix.needsUpdate=true;if(mesh.instanceColor)mesh.instanceColor.needsUpdate=true;}}
}
