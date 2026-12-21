import {sajikStops} from './sajik-junction';
import {makeRoute,type Route} from './traffic';
import type {TrafficLane} from './pilot-lanes';

type XY=number[];
// Signed along-route intersection with a stop bar. On the way out, its
// extension across the opposing lanes marks when the rear clears the zebra.
function passage(route:Route,turn:boolean){
 let entry:number|undefined,phase:number|undefined;
 for(let i=1;i<route.points.length;i++){
  const [x,z]=route.points[i-1],[xx,zz]=route.points[i];
  if(Math.max(x,xx)<-60||Math.min(x,xx)>60||Math.max(z,zz)<-180||Math.min(z,zz)>-85)continue;
  const dx=xx-x,dz=zz-z;
  for(const stop of sajikStops){
   const lx=stop.b[0]-stop.a[0],lz=stop.b[1]-stop.a[1],det=dx*lz-dz*lx;
   if(Math.abs(det)<1e-8)continue;
   const ox=stop.a[0]-x,oz=stop.a[1]-z,t=(ox*lz-oz*lx)/det,u=(ox*dz-oz*dx)/det;
   if(t<0||t>1)continue;
   const toward=dx*stop.dx+dz*stop.dz,d=route.distances[i-1]+t*(route.distances[i]-route.distances[i-1]);
   if(entry===undefined){
    if(toward>0&&u>=-.04&&u<=1.04){entry=d;phase=stop.phase;}
   }else if(toward<0&&stop.phase!==phase&&u>=-1.8&&u<=2.8&&d>entry+22){
    return {entry,exit:d,phase:phase!,turn};
   }
  }
 }
}

// Join two surveyed lane tangents with a cubic. Keep both end vertices from
// their source lanes, so the tangent and the height/chainage stay continuous.
function bend(inbound:XY[],outbound:XY[]){
 const a=inbound.at(-1)!,b=outbound[0],prev=inbound.at(-2)!,next=outbound[1];
 const arm=Math.hypot(a[0]-b[0],a[1]-b[1])*.43;
 const control=(p:XY,q:XY)=>{const dx=p[0]-q[0],dz=p[1]-q[1],s=arm/Math.hypot(dx,dz);return [p[0]+dx*s,p[1]+dz*s];};
 const c=control(a,prev),d=control(b,next),points=[...inbound];
 for(let i=1;i<16;i++){
  const t=i/16,v=1-t;
  points.push([0,1].map(k=>v*v*v*a[k]+3*v*v*t*c[k]+3*v*t*t*d[k]+t*t*t*b[k]));
 }
 return points.concat(outbound);
}

export function connectSajikLanes(lanes:TrafficLane[]){
 const westbound=lanes.filter(l=>l.route.name==='사직로'&&l.route.points[0][0]>100&&l.route.points.at(-1)![0]<-100);
 const connect=(route:Route,approach:Route|undefined)=>{
  const points=route.points,first=points[0];
  let joined:XY[]|undefined;
  if(approach&&route.name==='세종대로'){
   if(Math.hypot(first[0]-5,first[1]+140)<7){
    // The source southbound chain starts inside the box. Feed it from the
    // actual east approach, then turn onto its original outbound lane.
    const enter=approach.points.findIndex(p=>p[0]<24),leave=points.findIndex(p=>p[1]>-120);
    if(enter>=1&&leave>=0&&leave<points.length-1)joined=bend(approach.points.slice(0,enter+1),points.slice(leave));
   }else if(first[1]>900&&points.at(-1)![0]<-100){
    const enter=points.findIndex(p=>p[1]<-114),leave=points.findIndex(p=>p[0]<-12&&p[1]<-125);
    if(enter>=1&&leave>enter&&leave<points.length-1)joined=bend(points.slice(0,enter+1),points.slice(leave));
   }
  }
  const result=joined?makeRoute({...route,points:joined}):route;
  result.sajik=passage(result,!!joined);
  return result;
 };
 for(const lane of lanes){
  const approach=westbound.find(w=>w.laneIndex===lane.laneIndex)?.route;
  lane.route=connect(lane.route,approach);
  if(lane.busRoute)lane.busRoute=connect(lane.busRoute,approach);
 }
}
