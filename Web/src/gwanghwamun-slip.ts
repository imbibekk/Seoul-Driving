// Cross-sections of the southwest turning lane at Gwanghwamun Station,
// digitised in local east/south metres from the V-World aerial. The south
// curb is the boarding side. The northern edge follows the painted gore,
// the pedestrian island and finally the open merge onto Sejong-daero.
import {blocked,obstacle} from './simulation';
export type SlipPoint=[number,number];
export const slipSections:[SlipPoint,SlipPoint][]=[
 [[-131.38,431.6],[-131.38,437.4]],
 [[-112,433.1],[-112,440.9]],
 [[-99,435.2],[-99,442.5]],
 [[-82,437.8],[-82,444.0]],
 [[-61,439.6],[-61,445.4]],
 [[-42,440.8],[-42,446.9]],
 [[-30,441.7],[-30.6,448.4]],
 [[-21.8,442.4],[-24.6,449.2]],
 [[-14,444.0],[-18.4,451.5]],
 [[-8.2,446.6],[-13.7,454.0]],
 [[-3.2,449],[-11.9,458.3]],
 [[-2.3,456],[-11.9,463]],
 [[0,467],[-12.3,476]],
 [[2.46,486.03],[-12.6,493]]
];
export const slipOuterCurb=slipSections.slice(0,12).map(row=>row[1]);
export const slipIsland:SlipPoint[]=[[-41.6,435],[-36,434],[-19,435],[-10,435.5],[-5.5,436.7],[-3.4,439],[-3.2,449],[-8.2,446.6],[-14,444],[-21.8,442.4],[-30,441.7],[-40.5,440.8],[-43.0,438.6]];
export const slipCrossing={a:[-12.6,444.7] as SlipPoint,b:[-17.1,452.1] as SlipPoint,depth:7};
export const slipStopPole={x:-52.1,z:447.75};
const roadway=obstacle([...slipSections.map(s=>s[0]),...slipSections.map(s=>s[1]).reverse()].map(([x,z])=>({x,z})));
const gore:SlipPoint[]=[[-103,433.1],[-42,434],[-43,438.6],[-40.5,440.8],[-61,439.6],[-82,437.8],[-99,435.2]];
const hatched=obstacle(gore.map(([x,z])=>({x,z})));
export function onSlip(x:number,z:number,margin=0){
 if(x<roadway.minX-margin||x>roadway.maxX+margin||z<431-margin||z>494+margin)return false;
 return blocked({x,z},margin,[roadway,hatched]);
}
export function drawSlip(
 fill:(a:SlipPoint,b:SlipPoint,c:SlipPoint)=>void,
 stripe:(a:SlipPoint,b:SlipPoint,width:number)=>void
){
 for(let i=1;i<slipSections.length;i++){
  const [a,b]=slipSections[i-1],[c,d]=slipSections[i];
  fill(a,b,c);fill(c,b,d);
 }
 // The gore narrows continuously upstream of the raised island.
 for(let i=1;i<gore.length-1;i++)fill(gore[0],gore[i+1],gore[i]);
 for(let x=-97;x<-43;x+=1.7){
  // Interpolate at the actual cross-section on both margins.
  const i=slipSections.findIndex(s=>s[0][0]>x),[a]=slipSections[i-1],[b]=slipSections[i];
  const bottom=a[1]+(b[1]-a[1])*(x-a[0])/(b[0]-a[0]);
  const top=433.1+(x+103)*.9/61,mid=(top+bottom)/2,inset=Math.min(2.3,(bottom-top)*.43);
  stripe([x,top+.20],[x-inset,mid],.15);stripe([x-inset,mid],[x,bottom-.20],.15);
 }
 stripe([-98,433.2],[-42,434.1],.13);
 const {a,b,depth}=slipCrossing,dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz);
 for(let r=.5;r<len-.2;r+=.94){
  const x=a[0]+dx*r/len,z=a[1]+dz*r/len;
  stripe([x-dz/len*depth/2,z+dx/len*depth/2],[x+dz/len*depth/2,z-dx/len*depth/2],.46);
 }
 stripe([-21.8,442.4],[-25.3,448.8],.47);
}

export function inSlipCrossing(x:number,z:number,r:number){
 const {a,b,depth}=slipCrossing,dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz);
 const along=((x-a[0])*dx+(z-a[1])*dz)/len;
 return along>=-r&&along<=len+r&&Math.abs((x-a[0])*dz-(z-a[1])*dx)/len<depth/2+r;
}
