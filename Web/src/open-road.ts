import type {Road} from './city';
import {isVehicleRoad} from './bridge-kind';
/**
 * The mapped carriageway stays open to the car. Footprints and road widths come from different records, and in narrow lanes
 * a wall can overlap the asphalt by a few decimetres; the car then follows the road instead of stopping at an invisible corner.
 */
export class OpenRoads{
 private cells=new Map<string,[number,number,number,number,number][]>();private key:unknown;private route=new Map<string,(readonly number[])[]>();
 setRoute(points?:readonly (readonly number[])[]){this.route.clear();for(const p of points??[]){const k=Math.floor(p[0]/8)+'_'+Math.floor(p[1]/8);let l=this.route.get(k);if(!l)this.route.set(k,l=[]);l.push(p);}}
 /** Indexes the roads around a place. `key` tells whether anything changed since the last call. */
 update(roads:()=>Iterable<Road>,p:{x:number;z:number},key:unknown){
  if(key===this.key)return;this.key=key;this.cells.clear();const reach=260;
  for(const r of roads()){if(!isVehicleRoad(r))continue;const half=r.width/2;
   for(let i=1;i<r.points.length;i++){const a=r.points[i-1],b=r.points[i];if(Math.max(a[0],b[0])<p.x-reach||Math.min(a[0],b[0])>p.x+reach||Math.max(a[1],b[1])<p.z-reach||Math.min(a[1],b[1])>p.z+reach)continue;
    const x0=Math.floor((Math.min(a[0],b[0])-half)/20),x1=Math.floor((Math.max(a[0],b[0])+half)/20),z0=Math.floor((Math.min(a[1],b[1])-half)/20),z1=Math.floor((Math.max(a[1],b[1])+half)/20);
    for(let x=x0;x<=x1;x++)for(let z=z0;z<=z1;z++){const k=x+'_'+z;let l=this.cells.get(k);if(!l)this.cells.set(k,l=[]);l.push([a[0],a[1],b[0],b[1],half]);}}}
 }
 /** True where the car's centre leaves its body, 0.95 m to each side, on the asphalt or on the lane of the current trip. */
 has(p:{x:number;z:number}){
  for(const [ax,az,bx,bz,half] of this.cells.get(Math.floor(p.x/20)+'_'+Math.floor(p.z/20))??[]){const dx=bx-ax,dz=bz-az,l=dx*dx+dz*dz||1,t=Math.max(0,Math.min(1,((p.x-ax)*dx+(p.z-az)*dz)/l));if(Math.hypot(ax+dx*t-p.x,az+dz*t-p.z)<=Math.max(.4,half-.95))return true;}
  const i=Math.floor(p.x/8),j=Math.floor(p.z/8);for(let a=-1;a<2;a++)for(let b=-1;b<2;b++)for(const q of this.route.get((i+a)+'_'+(j+b))??[])if(Math.hypot(q[0]-p.x,q[1]-p.z)<1.2)return true;
  return false;
 }
}
