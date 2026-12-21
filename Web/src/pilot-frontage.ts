import {kyoboEntrance,KYOBO_ID} from './kyobo-entrance';
import {isGojongPart} from './gojong-layout';
import type {Building,Road} from './city';
import {facadeProfile} from './facade-profile';
import {RoadIndex,projectToRoad} from './road-index';
import {obstacle,type Obstacle} from './simulation';
export const PILOT_PIER={out:.88,width:.4,depth:1.35,height:3.8};
export function pilotFrontage(x:number,z:number,length:number,height:number,label:string|undefined,facingRoad:boolean){
 return !!label&&Math.abs(x)<180&&z>-170&&z<560&&length>10&&height>=5.4&&facingRoad;
}
export function frontageFacesRoad(index:RoadIndex,x:number,z:number,label?:string){
 return index.near(x,z).some(s=>s.road.width>=5&&projectToRoad(x,z,s).distance<s.road.width/2+(label?55:18));
}
/** Persistent collision for the named pilot buildings' entrance jambs, matching the visual boxes. */
export function pilotEntranceColliders(buildings:Building[],roads:Road[]):Obstacle[]{
 const index=new RoadIndex(roads,0,200,600),result:Obstacle[]=[];
 for(const b of buildings){if(isGojongPart(b.id))continue;
  if(b.id===KYOBO_ID)result.push(...(kyoboEntrance(b)?.colliders??[]));
  const profile=facadeProfile(b);if(!profile.label||profile.shops)continue;
  const area=b.ring.reduce((v,p,i)=>v+p[0]*b.ring[(i+1)%b.ring.length][1]-b.ring[(i+1)%b.ring.length][0]*p[1],0),side=area>0?1:-1;
  for(let i=0;i<b.ring.length;i++){
   const a=b.ring[i],c=b.ring[(i+1)%b.ring.length],dx=c[0]-a[0],dz=c[1]-a[1],len=Math.hypot(dx,dz);if(len<=10)continue;
   const ux=dx/len,uz=dz/len,nx=uz*side,nz=-ux*side,mx=(a[0]+c[0])/2,mz=(a[1]+c[1])/2;
   if(b.id===KYOBO_ID&&nx<-.98)continue;
   const facing=frontageFacesRoad(index,mx,mz,profile.label);
   if(!pilotFrontage(mx,mz,len,b.height,profile.label,facing))continue;
   for(const sign of [-1,1]){const u=len/2+sign*(Math.min(7,len*.25)/2+.2),x=a[0]+ux*u+nx*PILOT_PIER.out,z=a[1]+uz*u+nz*PILOT_PIER.out;
    const ring=[[-1,-1],[1,-1],[1,1],[-1,1]].map(([w,d])=>({x:x+ux*w*PILOT_PIER.width/2+nx*d*PILOT_PIER.depth/2,z:z+uz*w*PILOT_PIER.width/2+nz*d*PILOT_PIER.depth/2}));
    result.push({...obstacle(ring),height:PILOT_PIER.height});
   }
  }
 }
 return result;
}
