import {CatmullRomCurve3,Vector3} from 'three';
import {slipSections,slipStopPole} from './gwanghwamun-slip';
import {makeRoute,type Route} from './traffic';
import type {TrafficLane} from './pilot-lanes';
import type {Road} from './city';

function station(route:Route,x:number,z:number){
 let nearest=Infinity,distance=0;
 for(let i=1;i<route.points.length;i++){
  const [ax,az]=route.points[i-1],[bx,bz]=route.points[i],dx=bx-ax,dz=bz-az;
  const t=Math.max(0,Math.min(1,((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz||1)));
  const gap=Math.hypot(x-ax-t*dx,z-az-t*dz);
  if(gap<nearest){nearest=gap;distance=route.distances[i-1]+t*(route.distances[i]-route.distances[i-1]);}
 }
 return distance;
}

/** Follow the separately mapped one-way turning road, clear the zebra on
 * its island, then join the right-hand southbound lane of Sejong-daero. */
export function connectExitSix(lanes:TrafficLane[],roads:Road[]){
 const lane=lanes.find(l=>l.busRoute?.busStop?.arsId==='01120');
 const exit=lanes.find(l=>l.laneIndex===1&&l.route.name==='세종대로'&&l.route.points.at(-1)![1]>900);
 const link=roads.find(r=>r.id===184083127&&r.oneway);
 if(!lane?.busRoute||!exit||!link)return;
 const stop=lane.busRoute.busStop!;
 const merge=link.points.at(-1)!,south=exit.route.points;
 const first=south.findIndex(([x,z])=>z>=merge[1]-.2&&Math.abs(x-merge[0])<8);
 if(first<0||first>=south.length-1)return;
 const controls=slipSections.slice(0,-1).map(([inner,outer],i)=>{
  const dx=inner[0]-outer[0],dz=inner[1]-outer[1],len=Math.hypot(dx,dz);
  // Keep the body in the lane through both bends. At the berth its
  // right-hand sill sits about a quarter metre from the straight curb.
  const inset=i===4||i===5?1.53:i<4?2.5:i<8?2.0:i<11?3.4:5.5;
  return new Vector3(outer[0]+inset*dx/len,0,outer[1]+inset*dz/len);
 });
 controls[0].set(link.points[0][0],0,link.points[0][1]);
 // A gradual merge finishes tangent to the through lane. Including the
 // following centreline point gives the spline the actual outgoing heading.
 const [mx,mz]=south[first],[tx,tz]=south[first+1],len=Math.hypot(tx-mx,tz-mz);
 controls.push(new Vector3(mx-2*(tx-mx)/len,0,mz-2*(tz-mz)/len),new Vector3(mx,0,mz),new Vector3(mx+3*(tx-mx)/len,0,mz+3*(tz-mz)/len));
 const path=new CatmullRomCurve3(controls).getPoints((controls.length-1)*10).map(p=>[p.x,p.z]);
 const route=makeRoute({...lane.busRoute,points:path.concat(south.slice(first+1))});
 const marker=station(route,slipStopPole.x,slipStopPole.z);
 route.busStop={...stop,markerDistance:marker,distance:marker-4.13};
 route.junction=undefined;route.sajik=undefined;
 route.slip={bar:station(route,-23.55,445.6),merge:station(route,mx,mz),through:exit.route.id};
 lane.busRoute=route;
}
