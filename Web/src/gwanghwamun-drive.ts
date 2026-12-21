import {palaceStopCentre,sajikStopZ} from './sajik-junction';
import type {Point} from './simulation';
import {makeRoute,sample,type CorridorData,type Route} from './traffic';
/** Clip the mapped northbound carriageway, retaining its bends and junction connectors. */
export function gwanghwamunRoute(data:CorridorData):Route|undefined {
 const source=data.routes.find(r=>r.name==='세종대로'&&r.points[0][1]>900&&r.points.at(-1)![1]<0);
 if(!source)return;
 const points:number[][]=[];
 for(let i=1;i<source.points.length;i++){
  const a=source.points[i-1],b=source.points[i];
  if(a[1]<palaceStopCentre)break;
  if(b[1]>520)continue;
  const at=(z:number)=>[a[0]+(b[0]-a[0])*(z-a[1])/(b[1]-a[1]),z];
  if(!points.length)points.push(a[1]>520?at(520):a);
  points.push(b[1]<palaceStopCentre?at(palaceStopCentre):b);
  if(b[1]<=palaceStopCentre)break;
 }
 if(points.length<2)return;
 // The road centre is a lane divider on even-lane carriageways. Stay 1.6 m east,
 // in the adjacent northbound lane (the pilot alignment is nearly north–south).
 return makeRoute({...source,id:'gwanghwamun-drive',points:points.map(([x,z])=>[x+1.6,z]),busStop:undefined});
}
export function driveProgress(route:Route,p:Point){
 let distance=Infinity,along=0;
 for(let i=1;i<route.points.length;i++){
  const a=route.points[i-1],b=route.points[i],dx=b[0]-a[0],dz=b[1]-a[1],l2=dx*dx+dz*dz;
  const t=l2?Math.max(0,Math.min(1,((p.x-a[0])*dx+(p.z-a[1])*dz)/l2)):0;
  const d=Math.hypot(p.x-a[0]-dx*t,p.z-a[1]-dz*t);
  if(d<distance){distance=d;along=route.distances[i-1]+t*Math.sqrt(l2);}
 }
 return {distance,along,remaining:route.length-along};
}
export const routeStart=(route:Route)=>sample(route,0);
/** Rejoining the route must recover after a detour; atlas travel cancels the drive separately. */
export function updateDriveProgress(route:Route,p:Point,previous:number,speed:number,driving:boolean){
 const progress=driveProgress(route,p),checkpoint=driving&&progress.distance<8?Math.max(previous,progress.along):previous;
 // Navigation projects past-the-end positions onto the final point. The
 // front bumper must still be south of the visible paint to finish.
 const clearOfBar=p.z>=sajikStopZ(p.x)+2.65;
 return {...progress,checkpoint,clearOfBar,arrived:driving&&clearOfBar&&checkpoint>route.length-6&&progress.remaining<5&&progress.distance<2.2&&Math.abs(speed)<.5};
}
/** Give northbound AI its own actual lane, instead of straddling the centre divider. */
export function gwanghwamunTrafficData(data:CorridorData):CorridorData {
 const source=data.routes.find(r=>r.name==='세종대로'&&r.points[0][1]>900&&r.points.at(-1)![1]<0);
 return {...data,routes:data.routes.map(r=>r!==source?r:{...r,points:r.points.map(([x,z])=>[x-1.6*Math.max(0,Math.min(1,(z+150)/50)),z])})};
}
