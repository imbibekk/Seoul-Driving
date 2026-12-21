import type {Building} from './city';
import {obstacle,type Obstacle} from './simulation';

export const BODY=1203377868, ROOF=1126008672, REMNANT=1126008677;
export const isGojongPart=(id:number)=>id===BODY||id===ROOF||id===REMNANT;
export const terrace=5.5, fence=7.7, gateZ=8.35;
export function openRing(ring:number[][]){
 const a=ring[0],b=ring.at(-1);
 return a&&b&&a[0]===b[0]&&a[1]===b[1]?ring.slice(0,-1):ring;
}
export function centre(b:Building){
 const ring=openRing(b.ring);
 return ring.reduce(([x,z],[px,pz])=>[x+px/ring.length,z+pz/ring.length],[0,0]);
}
export function gojongColliders(buildings:Building[]){
 const result:Obstacle[]=[];
 const body=buildings.find(b=>b.id===BODY);
 if(body){
  const [cx,cz]=centre(body);
  const rect=(x:number,z:number,w:number,d:number,height:number)=>result.push({...obstacle(
   [[-1,-1],[1,-1],[1,1],[-1,1]].map(([sx,sz])=>({x:cx+x+sx*w/2,z:cz+z+sz*d/2}))),height});
  rect(0,0,11.35,11.35,1.35);rect(0,0,7.8,7.8,6);
  for(const side of [-1,1])rect(side*fence,(gateZ-fence)/2,.13,gateZ+fence,1.48);
  rect(0,-fence,2*fence,.13,1.48);rect(0,gateZ,2*fence,.20,1.48);
  for(const side of [-1,1])rect(side*1.6,gateZ,.48,.58,2.9);
 }
 const remnant=buildings.find(b=>b.id===REMNANT);
 if(remnant)result.push({...obstacle(remnant.ring.map(([x,z])=>({x,z}))),height:.5});
 return result;
}
