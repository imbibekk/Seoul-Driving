import {TREE_GRATE_WIDTH} from './tree-clearance';
import {STRAIGHT_ARROW} from './road-markings';
import {drawSlip,onSlip} from './gwanghwamun-slip';
import {ShapeUtils, Vector2} from 'three';
import {createDraper} from './drape';
import {onSajikRoad,sajikSurface} from './sajik-junction';
import {blocked, obstacle} from './simulation';

type P = [number, number];
// Four curb returns digitised in local metres from the V-World aerial, clockwise.
// Breaks between chains are open street mouths, never sidewalk edges.
export const jongnoCurbs: P[][] = [
 [[-2,383],[-3,390],[-4,394],[-5.5,396.6],[-9,399.5],[-13.8,401.5],[-19,402],[-37,402]],
 [[-37,435],[-19,435],[-10,435.5],[-5.5,436.7],[-3.4,439],[-3.2,449],[-5,454],[-8.5,457.5],[-11.9,463],[-12.3,476],[-12.6,493],[-11.9,504],[-9.9,520]],
 [[31.8,520],[29.8,504],[28.2,497],[27.5,466],[26.1,451],[25.6,444],[26.4,440],[29,437],[35,435],[56,435]],
 [[56,406],[37,406],[32,405.5],[29,404],[27.4,401],[26.8,396],[27.5,383]]
];
export const surveyedWalkWidth=3.3;
// This photographed row stands in the paved west sidewalk. The coarser
// green-area polygon also covers these pits. Keep the survey station along
// the curb and move the grate sideways only enough to fit the paving.
export function westSidewalkPit(x:number,z:number){
 if(x < -18 || x > -12 || z < 464 || z > 503)return;
 const chain=jongnoCurbs[1];
 for(let i=1;i<chain.length;i++){
  const [ax,az]=chain[i-1],[bx,bz]=chain[i];
  if(az<463||bz>504||z<az||z>bz)continue;
  const length=Math.hypot(bx-ax,bz-az),dx=(bx-ax)/length,dz=(bz-az)/length;
  const setback=(x-ax)*-dz+(z-az)*dx;
  if(setback<1.1||setback>surveyedWalkWidth)return;
  // Keep the 1.24 m grate past the tactile strip and inside the 3.3 m walk.
  const correction=Math.min(surveyedWalkWidth-TREE_GRATE_WIDTH/2-.08,Math.max(2.20,setback))-setback;
  const yaw=(Math.atan2(dz,dx)+Math.PI)%(Math.PI/2);
  return {x:x-dz*correction,z:z+dx*correction,pit:1+yaw};
 }
}
function approachX(lane:number,z:number){return 10+lane*(3.2+(z-446)/74*.35);}
// The opposing mapped carriageways leave a narrow gap north of the stop line.
// In the V-World aerial this stretch has continuous asphalt. Each row gives
// local z and the two inner road edges, sampled from the mapped ways.
const sejongJoin=[
 [113,16.3,16.9],[263,19.6,21.6],[273,19.8,23.1],[283,20,22.6],
 [293,19.8,22.2],[383,13.7,18.0]
];
function joinEdges(z:number){
 if(z<sejongJoin[0][0]||z>383)return;
 const i=sejongJoin.findIndex((p,i)=>i>0&&p[0]>=z),a=sejongJoin[i-1],b=sejongJoin[i],t=(z-a[0])/(b[0]-a[0]);
 return [a[1]+(b[1]-a[1])*t-.60,a[2]+(b[2]-a[2])*t+.60];
}
export function inSejongJoin(x:number,z:number,margin=0){
 const edges=joinEdges(z);
 return !!edges&&x>=edges[0]-margin&&x<=edges[1]+margin;
}
const outline=jongnoCurbs.flat();
export const jongnoPavement=obstacle(outline.map(([x,z])=>({x,z})));
export function inJongnoRoad(x:number,z:number){
 return onSlip(x,z)||z>=383&&z<=520&&x>=-37&&x<=56&&blocked({x,z},0,[jongnoPavement]);
}
export function roadSurfaceLift(x:number,z:number){
 if(onSajikRoad(x,z))return sajikSurface;
 if(inJongnoRoad(x,z))return .227;
 return inSejongJoin(x,z) ? .223 : .19;
}
export function overlapsJongno(x:number,z:number,margin=0){
 return onSlip(x,z,margin)||inSejongJoin(x,z,margin)||blocked({x,z},margin,[jongnoPavement]);
}
// Widths include the pedestrian route across the complete street, including split carriageways.
export const jongnoCrossings: {a:P;b:P;depth:number}[]=[
 {a:[-2.4,439.2],b:[25.3,440.2],depth:5.4}, {a:[-2.6,397],b:[26.6,398],depth:5.3},
 {a:[-10.4,402.2],b:[-10.4,434.7],depth:5.1}, {a:[31.1,405.3],b:[31.0,434.9],depth:5.3}
];
// Painted stop bars, paired with travel direction and downstream crossing edge.
export const jongnoStops=[
 {a:[10.5,445.8],b:[25.5,446.3],dx:0,dz:-1,exit:394},
 {a:[-.7,391.5],b:[12,391.9],dx:0,dz:1,exit:443},
 {a:[-16,421],b:[-16,434.3],dx:1,dz:0,exit:34},
 {a:[37,406.6],b:[37,419],dx:-1,dz:0,exit:-13}
] as const;
export const jongnoSurveyCrossings=new Set([-36345,-36330,-36332,-36344,-36367,-36368,-36369,-36370,-36371,-36372]);
export function appendJongnoRoad(out:{asphalt:number[];white:number[];yellow:number[];rose?:number[]}, height:(x:number,z:number)=>number){
 const drape=createDraper(height);
 for(const [a,b,c] of ShapeUtils.triangulateShape(outline.map(([x,z])=>new Vector2(x,z)),[]))
  drape.append(out.asphalt,outline[a],outline[c],outline[b],.227);
 function paint(a:P,b:P,width:number,target=out.white){
  const dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz),nx=-dz/len*width/2,nz=dx/len*width/2;
  const quad=[[a[0]+nx,a[1]+nz],[b[0]+nx,b[1]+nz],[b[0]-nx,b[1]-nz],[a[0]-nx,a[1]-nz]];
  drape.append(target,quad[0],quad[1],quad[2],.242);drape.append(target,quad[0],quad[2],quad[3],.242);
 }
 drawSlip((a,b,c)=>{const cross=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);drape.append(out.asphalt,a,cross>0?c:b,cross>0?b:c,.227);},paint);
 for(let z=113;z<383;z+=2){
  const next=Math.min(383,z+2),lo=joinEdges(z)!,hi=joinEdges(next)!;
  drape.append(out.asphalt,[lo[0],z],[hi[0],next],[hi[1],next],.223);
  drape.append(out.asphalt,[lo[0],z],[hi[1],next],[lo[1],z],.223);
  for(const offset of [-.16,.16])paint([(lo[0]+lo[1])/2+offset,z],[(hi[0]+hi[1])/2+offset,next],.13,out.yellow);
 }
 for(const {a,b,depth} of jongnoCrossings){
  const dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz),ux=dx/len,uz=dz/len;
  for(let d=.65;d<len-.3;d+=1.05){
   const x=a[0]+d*ux,z=a[1]+d*uz;
   paint([x-uz*depth/2,z+ux*depth/2],[x+uz*depth/2,z-ux*depth/2],.5);
  }
 }
 for(const stop of jongnoStops)paint([...stop.a],[...stop.b],.45);
 // Keep markings out of the middle of the junction. The two carriageways join at the stop lines.
 for(const offset of [-.16,.16]){
  paint([10+offset,520],[10+offset,446],.13,out.yellow);
  paint([12.6+offset,391.7],[15.85+offset,383],.13,out.yellow);
 }
 // Northbound dashcam at 24:01 (CHUgR5LHpyA): straight arrows before
 // the stop bar, then rose guidance through the wide, offset intersection.
 // The camera establishes the sequence; stations and stripe widths are estimates.
 for(const [lane,exitX] of [[1.5,19.6],[2.5,22.8],[3.5,26.0]]){
  const tipZ=448.8,tailZ=tipZ+5;
  for(const poly of STRAIGHT_ARROW){
   const points:P[]=poly.map(([forward,left])=>[approachX(lane,tailZ-forward)-left,tailZ-forward]);
   for(let i=1;i<points.length-1;i++)drape.append(out.white,points[0],points[i],points[i+1],.242);
  }
  if(out.rose){
   paint([approachX(lane,490),490],[approachX(lane,tailZ),tailZ],.42,out.rose);
   const crossingX=(z:number)=>exitX+(approachX(lane,446)-exitX)*(z-383)/(446-383);
   for(const [a,b] of [[445.4,443.3],[436.3,401.1],[393.9,383]])
    paint([crossingX(a),a],[crossingX(b),b],.42,out.rose);
  }
 }
 // The west curbside bay in the August 2024 ground photo has a continuous inside line
 // and short transverse dividers. These points are matched to the near-view photograph.
 paint([-10.18,470.8],[-10.75,495],.14);
 paint([-12.38,482.0],[-10.49,482.45],.13);
 // Hollow white diamonds on the northbound approach, visible in the aerial
 // immediately beside the side-street mouth about 75 m before the crossing.
 for(const x of [12.1,15.6,19.1,22.7]){
  const z=514.2;
  const corners:P[]=[[x,z-1.95],[x+.57,z],[x,z+1.95],[x-.57,z]];
  for(let i=0;i<4;i++)paint(corners[i],corners[(i+1)%4],.145);
 }
 for(const lane of [-4,-3,-2,-1,1,2,3,4]){
  const zEnd=lane===-4?465:lane<0?443:446.6;
  const xAt=(z:number)=>approachX(lane,z);
  for(let z=zEnd;z<520;z+=8){
   const end=Math.min(z+(z<467?8:3),520);
   paint([xAt(z),z],[xAt(end),end],.13);
  }
 }
}
