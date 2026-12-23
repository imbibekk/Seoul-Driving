import type {Point} from './simulation';
/**
 * Which tiles to have, and in what order. Streets around the player come first; then the tiles the car will reach, following the navigation
 * route where there is one and otherwise the direction of travel. Smaller scores are needed sooner.
 */
export type Motion={vx:number;vz:number;/** Points still ahead on the navigation route. */route?:readonly (readonly number[])[]};
export type PlanLimits={size:number;/** Metres of city kept around the player. */around:number;/** Furthest look-ahead along a route and without one. */route:number;straight:number};
export const DESKTOP_PLAN:PlanLimits={size:1000,around:1000,route:2400,straight:1500},PHONE_PLAN:PlanLimits={size:1000,around:450,route:1400,straight:900};
const gap=(k:number,size:number,v:number)=>Math.max(k*size-v,0,v-(k+1)*size);
/** Metres from a point to the nearest edge of a tile; 0 inside it. */
export function tileDistance(key:string,p:Point,size=1000){const [i,j]=key.split('_').map(Number);return Math.hypot(gap(i,size,p.x),gap(j,size,p.z));}
export function planTiles(p:Point,motion:Motion,has:(key:string)=>boolean,limits:PlanLimits=DESKTOP_PLAN){
 const {size}=limits,score=new Map<string,number>();
 const near=(q:Point,radius:number,value:(distance:number)=>number)=>{for(let i=Math.floor((q.x-radius)/size);i<=Math.floor((q.x+radius)/size);i++)for(let j=Math.floor((q.z-radius)/size);j<=Math.floor((q.z+radius)/size);j++){const d=Math.hypot(gap(i,size,q.x),gap(j,size,q.z));if(d>radius)continue;const key=`${i}_${j}`;if(!has(key))continue;const v=value(d);if(v<(score.get(key)??Infinity))score.set(key,v);}};
 near(p,limits.around,d=>d);
 const speed=Math.hypot(motion.vx,motion.vz),STEP=100,WIDE=260;
 // Three quarters of a minute ahead, so a slow connection has time to deliver.
 const ahead=(q:Point,travelled:number)=>near(q,WIDE,d=>travelled*.4+d*.6);
 if(motion.route&&motion.route.length>1){const reach=Math.min(limits.route,Math.max(700,speed*50));let travelled=Math.hypot(motion.route[0][0]-p.x,motion.route[0][1]-p.z),next=0;
  for(let i=1;i<motion.route.length&&travelled<reach;i++){const [ax,az]=motion.route[i-1],[bx,bz]=motion.route[i],length=Math.hypot(bx-ax,bz-az);while(next<=travelled+length&&next<reach){const t=length?Math.max(0,(next-travelled)/length):0;ahead({x:ax+(bx-ax)*t,z:az+(bz-az)*t},next);next+=STEP;}travelled+=length;}}
 else if(speed>3){const reach=Math.min(limits.straight,speed*50);for(let d=STEP;d<=reach;d+=STEP)ahead({x:p.x+motion.vx/speed*d,z:p.z+motion.vz/speed*d},d);}
 return [...score].map(([key,need])=>({key,need})).sort((a,b)=>a.need-b.need||(a.key<b.key?-1:1));
}
/** Tiles to let go: first those outside the plan, the furthest first, until the count and memory fit. Tiles just behind the player stay while there is room. */
export function chooseEvictions(loaded:Iterable<readonly [string,number]>,plan:readonly {key:string}[],p:Point,limit:{tiles:number;bytes:number;keep:number},size=1000){
 const wanted=new Set(plan.map(t=>t.key)),rank=new Map(plan.map((t,i)=>[t.key,i])),all=[...loaded];let count=all.length,bytes=all.reduce((n,[,b])=>n+b,0);const out:string[]=[];
 const spare=all.filter(([k])=>!wanted.has(k)).map(([k,b])=>({k,b,d:tileDistance(k,p,size)})).sort((a,b)=>b.d-a.d);
 for(const {k,b,d} of spare){if(d<=limit.keep&&count<=limit.tiles&&bytes<=limit.bytes)break;out.push(k);count--;bytes-=b;}
 // Over the limit even without spares: drop what is needed last, but never the streets in use.
 for(const [k,b] of all.filter(([k])=>wanted.has(k)).sort((a,b)=>rank.get(b[0])!-rank.get(a[0])!)){if(count<=limit.tiles&&bytes<=limit.bytes)break;if(tileDistance(k,p,size)<=150)break;out.push(k);count--;bytes-=b;}
 return out;
}
