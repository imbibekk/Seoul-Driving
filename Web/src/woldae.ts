import {obstacle,project} from './simulation';
import type {Batch} from './city';
import {MeshStandardMaterial,type Material} from 'three';

// Published reconstruction dimensions. Local s increases from the gate to the avenue.
const gate=project(37.575944,126.976815);
const yaw=-.039,cs=Math.cos(yaw),sn=Math.sin(yaw);
export const woldaeLength=48.7,woldaeWidth=29.7;
const stairDepth=.45,forecourt=.27;
export function terracePoint(u:number,s:number){
 return {x:gate.x+cs*u+sn*s,z:gate.z+6-sn*u+cs*s};
}
export function terraceRise(x:number,z:number){
 const dx=x-gate.x,dz=z-gate.z-6,u=cs*dx-sn*dz,s=sn*dx+cs*dz;
 if(s<0||s>=woldaeLength||Math.abs(u)>woldaeWidth/2)return 0;
 const level=Math.min(4,Math.ceil((woldaeLength-s)/stairDepth));
 return .175*level+(Math.abs(u)<3.5&&s<woldaeLength-3*stairDepth?.07:0);
}
function rectangle(u:number,s:number,w:number,d:number){
 return obstacle([[-1,-1],[1,-1],[1,1],[-1,1]].map(([i,j])=>terracePoint(u+i*w/2,s+j*d/2)));
}
export const terraceVehicleBarrier=rectangle(0,woldaeLength/2,woldaeWidth,woldaeLength);
const railEnd=woldaeLength-3*stairDepth;
export const terraceRails=[-1,1].map(k=>({...rectangle(k*(woldaeWidth/2-.35),(railEnd+.4)/2,.42,railEnd-.4),height:1.95}));
export function buildWoldae(batch:Batch,earth:Material){
 const stone=new MeshStandardMaterial({color:'#dad5c7',roughness:.88});
 const path=new MeshStandardMaterial({color:'#cec6b3',roughness:.94});
 const box=(u:number,s:number,w:number,d:number,low:number,high:number,mat:Material=stone)=>{
  const p=terracePoint(u,s);batch.box(p.x,(low+high)/2,p.z,w,high-low,d,mat,yaw);
 };
 const deckEnd=woldaeLength-stairDepth*3,deckY=forecourt+.7;
 box(0,deckEnd/2,woldaeWidth,deckEnd,forecourt,deckY);
 box(0,deckEnd/2,woldaeWidth-1.1,deckEnd-.4,deckY,deckY+.014,earth);
 box(0,deckEnd/2,7,deckEnd,deckY+.016,deckY+.07,path);
 for(let i=0;i<3;i++)box(0,deckEnd+(i+.5)*stairDepth,woldaeWidth,stairDepth,forecourt,deckY-.175*(i+1));
 for(const side of [-1,1]){
  const u=side*(woldaeWidth/2-.35);
  box(u,(railEnd+.4)/2,.34,railEnd-.4,deckY+.71,deckY+.91);
  for(let i=0;i<=24;i++){
   const s=.4+(railEnd-.4)*i/24,p=terracePoint(u,s),pier=i%3===0;
   batch.cylinder(p.x,deckY+.39,p.z,pier?.24:.13,.78,stone);
   box(u,s,pier?.53:.34,pier?.53:.34,deckY,deckY+.16);
   if(pier)box(u,s,.51,.51,deckY+.91,deckY+1.05);
  }
 }
}
