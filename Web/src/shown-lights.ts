import {jongnoStops} from './jongno-junction';
import {sajikStops} from './sajik-junction';
import type {Trip} from './pilot';
const JUNCTIONS=[{id:'jongno',x:20,z:420,r:75},{id:'sajik',x:1,z:-129,r:75}];
const BARS=[...jongnoStops.map(s=>({a:s.a,b:s.b,dx:s.dx,dz:s.dz,phase:s.dx===0?0:1,id:'jongno'})),...sajikStops.map(s=>({a:s.a,b:s.b,dx:s.dx,dz:s.dz,phase:s.phase as number,id:'sajik'}))];
/** The two junctions in the surveyed centre have their own signals and stop bars. A trip through them obeys those, not the generic timing in the route file. */
export function followShownLights(trip:Trip,light:(phase:number,signal:string)=>string):Trip{
 const P=trip.points,at=(m:number)=>P.find(p=>p[2]>=m)??P[P.length-1];
 const lights=trip.lights.filter(l=>{const p=at(l[0]);return !JUNCTIONS.some(j=>Math.hypot(p[0]-j.x,p[1]-j.z)<j.r);}),shown=new Map<number[],()=>boolean>();
 for(const s of BARS){const bx=s.b[0]-s.a[0],bz=s.b[1]-s.a[1],l=Math.hypot(bx,bz);
  for(let i=1;i<P.length;i++){const p=P[i-1],q=P[i],dx=q[0]-p[0],dz=q[1]-p[1];if(Math.abs(p[0]-s.a[0])>60||Math.abs(p[1]-s.a[1])>60||dx*s.dx+dz*s.dz<=0)continue;
   const det=dx*bz-dz*bx;if(Math.abs(det)<1e-9)continue;const t=((s.a[0]-p[0])*bz-(s.a[1]-p[1])*bx)/det,u=((s.a[0]-p[0])*dz-(s.a[1]-p[1])*dx)/det;
   if(t<0||t>=1||u<-2/l||u>1+2/l)continue;const entry=[p[2]+(q[2]-p[2])*t,0,s.phase];lights.push(entry);shown.set(entry,()=>light(s.phase,s.id)==='green');break;}}
 return {...trip,lights:lights.sort((a,b)=>a[0]-b[0]),shown};
}
