import {inside,obstacle} from './simulation';
import type {Building,MapData} from './city';

export const KYOBO_ID=141957172;
/** Position within the continuous west elevation. The widths and heights are
 * inferred from Kyobo's front photograph (April 2025), anchored to the map. */
export function kyoboEntrance(b:Building){
 const westEdge=Math.min(...b.ring.map(([x])=>x));
 const west=b.ring.filter(([x])=>x-westEdge<1.5).sort((a,c)=>a[1]-c[1]);
 if(west.length<2)return;
 const [x,z]=west[0],end=west[west.length-1],dx=end[0]-x,dz=end[1]-z,len=Math.hypot(dx,dz);
 if(len<45)return;
 const ux=dx/len,uz=dz/len;
 const at=(u:number,out:number)=>({x:x+ux*u-uz*out,z:z+uz*u+ux*out});
 const along=(p:number[])=>(p[0]-x)*ux+(p[1]-z)*uz;
 const onWest=(p:number[])=>Math.abs((p[0]-x)*uz-(p[1]-z)*ux)<.18;
 const start=len*.105,width=len*.493,top=b.height*.215;
 const columnWidth=.76,columnDepth=.94,columnOffset=1.07;
 const columns=Array.from({length:6},(_,i)=>start+i*width/5);
 const colliders=columns.map(u=>({...obstacle([[-1,-1],[1,-1],[1,1],[-1,1]].map(([w,d])=>at(u+w*columnWidth/2,columnOffset+d*columnDepth/2))),height:top}));
 const inset=1.24;
 const footprint:{x:number;z:number}[]=[];
 for(let i=0;i<b.ring.length;i++){
  const a=b.ring[i],c=b.ring[(i+1)%b.ring.length],u=along(a),v=along(c);
  footprint.push(onWest(a)&&u>start&&u<start+width?at(u,-inset):{x:a[0],z:a[1]});
  if(!onWest(a)||!onWest(c))continue;
  for(const t of (u<v?[start,start+width]:[start+width,start])){
   if(t<=Math.min(u,v)||t>=Math.max(u,v))continue;
   const enters=(t===start)===(u<v);
   footprint.push(at(t,enters?0:-inset),at(t,enters?-inset:0));
  }
 }
 return {at,along,onWest,footprint,inset,start,width,top,columns,columnWidth,columnDepth,columnOffset,colliders,yaw:-Math.atan2(uz,ux)};
}

export const kyoboRoadsideLawns=new Set([1126008676,1126008678]);
// The paved gap between Kyobo's two mapped lawns, visible from the route.
// The east corners follow the forecourt path; the west edge stays behind the cycleway.
export const kyoboApron=[[31.97,344.41],[38.43,344.95],[44.35,341.01],[44.57,357.64],[44.46,368.54],[35.54,368.45],[30.7,368.45]];
export function kyoboForecourtHeight(areas:MapData['areas'],height:number){
 const path=areas.find(a=>a.id===1126008679&&a.kind==='pedestrian');
 if(!path)return ()=>undefined;
 const bounds=(ring:number[][])=>obstacle(ring.map(([x,z])=>({x,z})));
 const paving=[bounds(kyoboApron),bounds(path.ring)];
 const lawns=areas.filter(a=>a.kind==='grass'&&a.ring.some(([x,z])=>x>25&&x<100&&z>260&&z<402)).map(a=>bounds(a.ring));
 return (x:number,z:number)=>{
  const contains=(a:ReturnType<typeof bounds>)=>x>=a.minX&&x<=a.maxX&&z>=a.minZ&&z<=a.maxZ&&inside({x,z},a.ring);
  if(paving.some(contains)&&!lawns.some(contains))return height;
 };
}
