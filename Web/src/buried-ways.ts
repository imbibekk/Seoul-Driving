import buried from './buried-ways.json';
import type {Road} from './city';
const ways=buried as Record<string,number[][]>;
/** The roads as seen from above: without the stretches that run in a roofed approach to a tunnel (pipeline/buried_ways.ts). */
export function aboveGround<R extends Pick<Road,'id'|'points'|'bridge'>>(roads:R[]):R[]{
 return roads.flatMap(r=>{const deep=r.bridge?undefined:ways[r.id];if(!deep)return [r];
  const under=(x:number,z:number)=>deep.some(p=>Math.abs(p[0]-x)<9&&Math.abs(p[1]-z)<9),out:R[]=[];let run:number[][]=[];
  const close=()=>{if(run.length>1)out.push({...r,points:run});run=[];};
  for(let i=1;i<r.points.length;i++){const a=r.points[i-1],b=r.points[i],n=Math.max(1,Math.ceil(Math.hypot(b[0]-a[0],b[1]-a[1])/6));
   for(let k=0;k<n;k++){const p=[a[0]+(b[0]-a[0])*k/n,a[1]+(b[1]-a[1])*k/n],q=k===n-1?b:[a[0]+(b[0]-a[0])*(k+1)/n,a[1]+(b[1]-a[1])*(k+1)/n];
    if(under((p[0]+q[0])/2,(p[1]+q[1])/2))close();else{if(!run.length)run.push(p);if(k===n-1||under((q[0]+q[0]-p[0]),(q[1]+q[1]-p[1])))run.push(q);}}}
  close();return out;});
}
