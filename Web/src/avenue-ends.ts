import {makeRoute,type Route} from './traffic';
import type {TrafficLane} from './pilot-lanes';
import ends from './avenue-ends.json';
type Way={id:number;kind:string;oneway?:boolean;width:number;points:number[][]};
/**
 * The surveyed corridor stops in the middle of the avenue. Its cars follow the mapped road on from there until they are among
 * the street traffic, which takes them over, instead of queueing at the last surveyed point for ever.
 */
export function carryOn(route:Route,roads:readonly Way[]=ends as Way[],own=(p:number[])=>Math.abs(p[0])<700&&Math.abs(p[1])<900):Route{
 const points=route.points.map(p=>[...p]),used=new Set<Way>();let added=0,done=false;
 while(!done&&added<1600){
  const e=points[points.length-1],b=points[points.length-2],hx=e[0]-b[0],hz=e[1]-b[1],hl=Math.hypot(hx,hz)||1;let best:number[][]|undefined,way:Way|undefined,score=9;
  for(const r of roads){if(used.has(r))continue;
   for(const pts of r.oneway?[r.points]:[r.points,[...r.points].reverse()])for(let i=0;i<pts.length-1;i++){const dx=pts[i+1][0]-pts[i][0],dz=pts[i+1][1]-pts[i][1],l=Math.hypot(dx,dz);if(l<.5||(dx*hx+dz*hz)/(hl*l)<.85)continue;
    const t=Math.max(0,Math.min(1,((e[0]-pts[i][0])*dx+(e[1]-pts[i][1])*dz)/(l*l))),x=pts[i][0]+dx*t,z=pts[i][1]+dz*t,d=Math.hypot(x-e[0],z-e[1]);
    if(d>=score||t>.999&&i===pts.length-2)continue;score=d;best=[[x,z],...pts.slice(i+1)];way=r;}}
  if(!best||!way)break;used.add(way);
  // Street traffic uses every road that stays clear of the surveyed centre: forty metres along the first of those is far enough.
  const free=!way.points.some(own);let along=0;
  // Keep the same distance to the centreline as at the join.
  const l0=Math.hypot(best[1][0]-best[0][0],best[1][1]-best[0][1])||1,off=((e[1]-best[0][1])*(best[1][0]-best[0][0])-(e[0]-best[0][0])*(best[1][1]-best[0][1]))/l0;
  for(let i=1;i<best.length;i++){const a=best[i-1],c=best[Math.min(best.length-1,i+1)],l=Math.hypot(c[0]-a[0],c[1]-a[1])||1,p=[best[i][0]-(c[1]-a[1])/l*off,best[i][1]+(c[0]-a[0])/l*off],q=points[points.length-1],step=Math.hypot(p[0]-q[0],p[1]-q[1]);if(step<1)continue;const cut=free&&along+step>40?(40-along)/step:1;points.push([q[0]+(p[0]-q[0])*cut,q[1]+(p[1]-q[1])*cut]);added+=step*cut;along+=step*cut;if(free&&along>=40){done=true;break;}}
 }
 if(added<5)return route;const extended=makeRoute({...route,points});return {...route,points,length:extended.length,distances:extended.distances};
}
export const carryOnAll=(lanes:TrafficLane[])=>lanes.map(l=>({...l,route:carryOn(l.route),busRoute:l.busRoute&&carryOn(l.busRoute)}));
