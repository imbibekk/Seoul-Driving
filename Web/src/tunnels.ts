import type {Road} from './city';
/**
 * Road tunnels and the cuttings that lead to them, from the native project's levels (pipeline/tunnels.py): centreline, floor height, width and headroom.
 * This file holds the shape and the rules of driving; tunnel-view.ts draws it.
 */
export type Strip={adjustedProfile?:boolean;way:number;kind:number;lanes:number;limit:number;oneway:boolean;half:number;room:number;open:number[];points:number[][]};
type Seg={strip:Strip;i:number};
export type Spot={strip:Strip;floor:number;covered:boolean;lateral:number;depth:number;ceiling:number};
const CELL=40;
/** From this depth a tunnel has its roof; above it the road runs in an open cutting. The terrain records are 50 m apart and miss the notch in front of a hillside portal, so a very deep approach is roofed as well. */
const ROOF=3.9,DEEP=8;
export const roofed=(s:Strip,depth:number)=>depth>(s.kind>1?ROOF:DEEP);
/** Isu's lower carriageway shares the projection of the descending
 * Dongjak-daero ramp for about 70 m. The interpolated native profile
 * leaves less than a metre near the ramp end. Model a cutting using the
 * strip's own headroom and a slab allowance. Keep both original joins. */
function isuApproach(strip:Strip):Strip{
 if(strip.way!==248405548||strip.kind!==0||strip.adjustedProfile)return strip;
 let distance=0;
 const points=strip.points.map(([x,z,y],i)=>{
  if(i){const prev=strip.points[i-1];distance+=Math.hypot(x-prev[0],z-prev[1]);}
  const depth=Math.min(strip.room+.65,.08*distance,.06*Math.max(0,165-distance));
  return [x,z,y-depth];
 });
 return {...strip,points,adjustedProfile:true};
}
export class Tunnels{
 /** Recorded height of the player's own road, where known: it tells a road that crosses over a cutting from one that joins it. */
 own?:()=>number|undefined;
 private grid=new Map<string,Seg[]>();private depths=new Map<Strip,Float32Array>();
 readonly roads:Road[];
 constructor(readonly strips:Strip[],private ground:(x:number,z:number)=>number){
  // Viaducts (1) have their own decks.
  this.strips=strips=strips.filter(s=>s.kind!==1&&s.points.length>1).map(isuApproach);
  for(const strip of strips)for(let i=1;i<strip.points.length;i++){const a=strip.points[i-1],b=strip.points[i],r=strip.half+1.5;
   for(let x=Math.floor((Math.min(a[0],b[0])-r)/CELL);x<=Math.floor((Math.max(a[0],b[0])+r)/CELL);x++)for(let z=Math.floor((Math.min(a[1],b[1])-r)/CELL);z<=Math.floor((Math.max(a[1],b[1])+r)/CELL);z++){const k=x+'_'+z;let l=this.grid.get(k);if(!l)this.grid.set(k,l=[]);l.push({strip,i});}}
  // Traffic uses the bores as ordinary lanes.
  this.roads=strips.filter(s=>s.kind===2||s.kind===3).map(s=>({id:s.way,name:'',kind:'primary',width:s.half*2,lanes:s.lanes||Math.max(1,Math.round(s.half/1.6)),oneway:s.oneway,maxspeed:s.limit||undefined,points:s.points.map(p=>[p[0],p[1]]),layer:0,tunnel:true} as unknown as Road));
 }
 /** Depth of the floor below the terrain at every point of a strip. */
 depth(s:Strip){let d=this.depths.get(s);if(!d)this.depths.set(s,d=Float32Array.from(s.points,p=>this.ground(p[0],p[1])-p[2]));return d;}
 /** Every strip at a place, `margin` metres past its edge included. */
 at(x:number,z:number,margin=0):Spot[]{
  const found=new Map<Strip,Spot>();
  for(const {strip,i} of this.grid.get(Math.floor(x/CELL)+'_'+Math.floor(z/CELL))??[]){const a=strip.points[i-1],b=strip.points[i],dx=b[0]-a[0],dz=b[1]-a[1],l=dx*dx+dz*dz||1,t=Math.max(0,Math.min(1,((x-a[0])*dx+(z-a[1])*dz)/l)),d=Math.hypot(a[0]+dx*t-x,a[1]+dz*t-z);
   if(d>strip.half+margin||(found.get(strip)?.lateral??Infinity)<=d)continue;const floor=a[2]+(b[2]-a[2])*t,D=this.depth(strip),depth=D[i-1]+(D[i]-D[i-1])*t;
   found.set(strip,{strip,floor,lateral:d,depth,covered:roofed(strip,depth),ceiling:floor+Math.min(strip.room,depth-.25)});}
  return [...found.values()];
 }
 private crossed(s:Spot){const y=this.own?.();return y!==undefined&&!s.covered&&s.depth>1.2&&y>s.floor+s.depth-.6;}
 /** Road height for someone who was at height y a moment ago, or undefined on the terrain. */
 floor(x:number,z:number,y?:number):number|undefined{
  let best:number|undefined,score=Infinity;
  for(const s of this.at(x,z,.3)){// A previous frame on this cutting takes precedence over the route's
   // coarser elevation estimate while the road passes under a ramp.
   if(s.depth<.05||y!==undefined&&this.crossed(s)&&(!s.strip.adjustedProfile||Math.abs(s.floor-y)>1.8))continue;
   // An open cutting has no ground over it: whoever comes in from the side is on its floor, unless they pass over it on a flyover or under it in a bore.
   if(y===undefined?s.covered:s.covered?Math.abs(s.floor-y)>1.8:y>s.floor+s.depth+1.5||y<s.floor-2.5)continue;const d=y===undefined?0:Math.abs(s.floor-y);if(d<score){score=d;best=s.floor;}}
  return best;
 }
 /** Height of a particular mapped way here: traffic in a cutting or bore, whatever the player does. */
 wayFloor(x:number,z:number,way:number):number|undefined{for(const s of this.at(x,z,2.5))if(s.strip.way===way&&s.depth>.05)return s.floor;return undefined;}
 /** Whether a car at height y may not be here: inside a wall of the cutting or bore, or through the parapet from above. */
 blocks(p:{x:number;z:number},y:number){
  const above=y-this.ground(p.x,p.z),below=above<-1,spots=this.at(p.x,p.z,.3);
  if(above>1||spots.some(s=>this.crossed(s))&&!below)return false; // On a flyover.
  // A deck can lie a little under the terrain model; walls exist only beside a tunnel or cutting.
  if(below)return this.at(p.x,p.z,5).length>0&&!spots.some(s=>Math.abs(s.floor-y)<2&&s.lateral<=Math.max(.75,s.strip.half-.95));
  return spots.some(s=>!s.covered&&s.depth>1.5&&Math.abs(s.floor-y)>1.5)&&!spots.some(s=>Math.abs(s.floor-y)<1.5);
 }
 /** A surface road may override a footprint but cannot open a hole in a bore. */
 wall(p:{x:number;z:number},y:number,open:{has:(p:{x:number;z:number})=>boolean}){
  if(!this.blocks(p,y))return false;
  if(y<this.ground(p.x,p.z)-1&&this.at(p.x,p.z,2).some(s=>(s.covered||s.strip.kind>=2)&&Math.abs(s.floor-y)<2))return true;
  return !open.has(p);
 }
 /** The bore around the player, if any. */
 inside(p:{x:number;z:number},y:number){return this.at(p.x,p.z,.3).find(s=>s.covered&&Math.abs(s.floor-y)<2);}
 /** Strips with a point within `r` metres. */
 near(p:{x:number;z:number},r:number){return this.strips.filter(s=>s.points.some((q,i)=>i%8===0&&Math.abs(q[0]-p.x)<r&&Math.abs(q[1]-p.z)<r));}
}
