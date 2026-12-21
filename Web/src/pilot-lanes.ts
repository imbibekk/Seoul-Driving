import {connectExitSix} from './slip-bus';
import {connectSajikLanes} from './sajik-traffic';
import {jongnoStops} from './jongno-junction';
import type {Road} from './city';
import {makeRoute,type Route,type CorridorData} from './traffic';

export type TrafficLane={laneIndex?:number;route:Route;busRoute?:Route;count:number;busSlots:number[]};
type MappedWay={width:number;oneway:boolean;lanes?:number};

function measureJunction(route:Route){
 for(let i=1;i<route.points.length;i++){
  const [x,z]=route.points[i-1],[xx,zz]=route.points[i],dx=xx-x,dz=zz-z;
  for(const line of jongnoStops){
   if(dx*line.dx+dz*line.dz<=0)continue;
   const lx=line.b[0]-line.a[0],lz=line.b[1]-line.a[1],det=dx*lz-dz*lx;
   if(Math.abs(det)<1e-8)continue;
   const ox=line.a[0]-x,oz=line.a[1]-z,t=(ox*lz-oz*lx)/det,u=(ox*dz-oz*dx)/det;
   if(t<0||t>1||u<-.055||u>1.055)continue;
   const entry=route.distances[i-1]+t*Math.hypot(dx,dz);
   for(let j=i;j<route.points.length;j++){
    const axis=line.dx!==0?0:1,a=route.points[j-1][axis],b=route.points[j][axis];
    if(a===b)continue;
    const v=(line.exit-a)/(b-a);
    if(v<0||v>1)continue;
    const exit=route.distances[j-1]+v*(route.distances[j]-route.distances[j-1]);
    if(exit>entry)return {entry,exit};
   }
  }
 }
}
/** Follow the through lane until a stop, then ease the bus alongside the curb.
 * Keep ordinary cars on the lane centre while the bus pulls in and out. */
function dockingRoute(base:Route,lane:Route,ways:(MappedWay|undefined)[],offsets:number[]){
 const stop=base.busStop!;
 let approach=60,departure=40;
 if(lane.junction){
  // Convert the through lane's stop line and exit to source chainage.
  const station=(d:number)=>{
   const i=Math.max(1,lane.distances.findIndex(s=>s>=d)),start=lane.distances[i-1];
   const t=(d-start)/(lane.distances[i]-start);
   return base.distances[i-1]+(base.distances[i]-base.distances[i-1])*t;
  };
  const entry=station(lane.junction.entry),exit=station(lane.junction.exit);
  if(stop.distance>exit)approach=Math.min(approach,stop.distance-exit);
  else if(stop.distance<entry)departure=Math.min(departure,entry-stop.distance);
  else return lane;
 }
 const points:number[][]=[lane.points[0]];
 let dockIndex=0;
 for(let i=1;i<base.points.length;i++){
  const start=base.distances[i-1],end=base.distances[i],length=end-start;
  const a=lane.points[i-1],b=lane.points[i],dx=b[0]-a[0],dz=b[1]-a[1],span=Math.hypot(dx,dz);
  if(!length||!span){points.push(b);continue;}
  const stations=new Set([end]);
  const from=Math.max(start,stop.distance-approach),to=Math.min(end,stop.distance+departure);
  if(from<=to){
   for(let d=from;d<=to;d+=3)if(d>start)stations.add(d);
   if(to>start)stations.add(to);
   if(stop.distance>start&&stop.distance<=end)stations.add(stop.distance);
  }
  for(const d of [...stations].sort((a,b)=>a-b)){
   const t=(d-start)/length,delta=d-stop.distance;
   const near=Math.max(0,1-Math.abs(delta)/(delta<0?approach:departure));
   const extra=Math.max(0,ways[i-1]!.width/2-1.47-offsets[i-1])*near*near*(3-2*near);
   points.push([a[0]+dx*t-dz/span*extra,a[1]+dz*t+dx/span*extra]);
   if(d===stop.distance)dockIndex=points.length-1;
  }
 }
 const bus=makeRoute({...lane,id:lane.id+'-bus',points});
 bus.busStop={...stop,distance:bus.distances[dockIndex]};
 bus.junction=measureJunction(bus);
 return bus;
}
/** Derive lane centres perpendicular to the actual directed way. Nodes shared by
 * two ways use a common offset so lane-width changes and turns stay continuous. */
export function pilotLanes(data:CorridorData,roads:Road[]):TrafficLane[]{
 const ways=new Map<number,MappedWay>(roads.map(r=>[r.id,r]));
 const edges=new Map(data.edges.map(e=>[e.id,e]));
 const result:TrafficLane[]=[];
 for(const raw of data.routes){
  if(raw.level!==0||raw.points.length<2)continue;
  const base=makeRoute(raw);if(base.length<=100)continue;
  const ids=(raw as typeof raw&{edges?:string[]}).edges;
  // Expand only a complete verified chain of one-way centrelines. A two-way
  // chain already has a directional offset in build_corridor.py.
  const mapped=ids?.length===raw.points.length-1?ids.map((id,i)=>{
   const e=edges.get(id);if(!e)return;
   const start=data.nodes[e.start],end=data.nodes[e.end];
   if(!start||!end||Math.hypot(start[0]-raw.points[i][0],start[1]-raw.points[i][1])>.1||
    Math.hypot(end[0]-raw.points[i+1][0],end[1]-raw.points[i+1][1])>.1)return;
   return ways.get(e.way)??(e.oneway&&e.lanes?{oneway:true,lanes:e.lanes,width:e.lanes*3.2}:undefined);
  }):undefined;
  const usable=(w:MappedWay|undefined)=>!!w?.oneway&&w.width>=6.2;
  const anyWide=mapped?.every(usable)??false;
  for(let lane=0;lane<(anyWide?2:1);lane++){
   const offsets=Array.from({length:base.points.length-1},(_,i)=>{
    const w=mapped?.[i];if(!anyWide||!usable(w)||!w)return 0;
    const n=Math.max(2,Math.round(w.lanes??w.width/3.2));
    const width=w.width/n;
    // Centre through lane plus its kerbside neighbour on odd-lane roads.
    // On an even-lane road the centreline separates these two lanes.
    return (lane===0?(n%2?0:-.5):(n%2?1:.5))*width;
   });
   const points=base.points.map(([x,z],i)=>{
    const prev=base.points[Math.max(0,i-1)],next=base.points[Math.min(i+1,base.points.length-1)];
    const dx=next[0]-prev[0],dz=next[1]-prev[1],len=Math.hypot(dx,dz)||1;
    const offset=(offsets[Math.max(0,i-1)]+offsets[Math.min(i,offsets.length-1)])/2;
    return [x-dz/len*offset,z+dx/len*offset];
   });
   const route=makeRoute({...raw,id:raw.id+'-lane-'+lane,points,busStop:undefined});
   route.junction=measureJunction(route);
   // Only the kerbside through lane serves this mapped stop. Preserve its
   // longitudinal position within the original OSM edge after the offset.
   if(raw.busStop&&raw.busStop.distance>=0&&raw.busStop.distance<=base.length&&lane===(anyWide?1:0)){
    const stop=raw.busStop,i=Math.max(1,base.distances.findIndex(d=>d>=stop.distance));
    const t=(stop.distance-base.distances[i-1])/(base.distances[i]-base.distances[i-1]);
    route.busStop={...stop,distance:route.distances[i-1]+t*(route.distances[i]-route.distances[i-1])};
   }
   // This is an authored daytime headway. It represents no live vehicle count.
   const spacing=raw.name==='세종대로'?77:95,count=Math.max(3,Math.round(route.length/spacing));
   const busSlots:number[]=[];
   if(route.busStop){
    const first=Math.max(0,Math.min(count-1,Math.floor((route.busStop.distance-210)/route.length*count)));
    busSlots.push(first);if(count>16)busSlots.push((first+Math.round(count/2))%count);
   }
   const busRoute=route.busStop&&anyWide&&mapped?dockingRoute(base,route,mapped,offsets):undefined;
   result.push({laneIndex:lane,route,busRoute,count,busSlots});
  }
 }
 connectSajikLanes(result);
 for(const lane of result){lane.route.junction=measureJunction(lane.route);if(lane.busRoute)lane.busRoute.junction=measureJunction(lane.busRoute);}
 connectExitSix(result,roads);
 return result;
}
