import type {Road} from './city';
import {onSajikRoad} from './sajik-junction';
import {overlapsJongno} from './jongno-junction';
import {TreeClearance} from './tree-clearance';
import type {Obstacle} from './simulation';

// The support sits south of the Sambong-ro mouth, behind its mapped outer edge.
export const SEJONG_SIGN_Z=151;

/** Return the outer verge on either side of Sejong-daero. Divided ways,
 * cross streets, cycleways and pedestrian paths all affect the usable setback. */
export function boulevardVerge(roads:Road[],obstacles:Obstacle[]){
 const main=roads.filter(r=>r.name==='세종대로'&&['primary','trunk'].includes(r.kind));
 const clearance=new TreeClearance(roads,obstacles);
 return (z:number,side:number)=>{
  const edges:number[]=[];
  for(const road of main)for(let i=1;i<road.points.length;i++){
   const [ax,az]=road.points[i-1],[bx,bz]=road.points[i],dx=bx-ax,dz=bz-az,length=Math.hypot(dx,dz);
   if(!length||Math.abs(dz)<.7*length||z<Math.min(az,bz)||z>Math.max(az,bz))continue;
   const centre=ax+(z-az)*dx/dz;
   if(Math.abs(centre)>60)continue;
   edges.push(centre+side*road.width/2*length/Math.abs(dz));
  }
  if(!edges.length)return;
  const edge=side>0?Math.max(...edges):Math.min(...edges);
  for(let step=0;step<=10;step++){
   const x=edge+side*(1+step*.4);
   if(!onSajikRoad(x,z,.5)&&!overlapsJongno(x,z,.5)&&clearance.allows(x,z,0))return x;
  }
 };
}
