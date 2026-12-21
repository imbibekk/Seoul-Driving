import type {Point} from './simulation';
import {makeRoute,sample,type CorridorData} from './traffic';
/** Select a forward-only path on one validated carriageway. Final off-road leg is walking. */
export function corridorGuide(data:CorridorData,from:Point&{yaw?:number},to:Point):number[][]|undefined{
 let best:{score:number;points:number[][]}|undefined;
 for(const raw of data.routes){const route=makeRoute(raw);let start={d:0,gap:Infinity},end={d:0,gap:Infinity};
  for(let d=0;d<=route.length;d+=4){const p=sample(route,d),a=Math.hypot(p.x-from.x,p.z-from.z),b=Math.hypot(p.x-to.x,p.z-to.z);if(a<start.gap)start={d,gap:a};if(b<end.gap)end={d,gap:b};}
  if(end.d<=start.d||start.gap>55||end.gap>130)continue;
  if(from.yaw!==undefined&&Math.cos(sample(route,start.d).yaw-from.yaw)<.3)continue;
  const points:number[][]=[];for(let d=start.d;d<end.d;d+=5){const p=sample(route,d);points.push([p.x,p.z]);}const last=sample(route,end.d);points.push([last.x,last.z]);const score=start.gap*4+end.gap*2+(end.d-start.d)*.03;if(!best||score<best.score)best={score,points};
 }
 return best?.points;
}
