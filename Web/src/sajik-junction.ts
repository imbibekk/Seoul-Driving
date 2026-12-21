import {ShapeUtils,Vector2} from 'three';
import {blocked,obstacle} from './simulation';
import {createDraper} from './drape';

type P=[number,number];
// V-World aerial, in the game's local east/south metres. Consecutive chains
// end at open carriageway mouths; the three gaps must stay driveable.
const north:P[]=[[-62.5,-161.25],[-52.5,-154.5],[-42.5,-149.75],[-33.25,-147],[-24.25,-145.25],[-13.5,-144.75],[-5.5,-146],[2,-147.75],[10.25,-151.25],[20.75,-158.75],[30.25,-166.75],[41,-176.25],[50.5,-183.75],[59.75,-189],[67,-192.75]];
export const sajikPalaceCurb=north;
const east:P[]=[[67,-156],[60.25,-151.25],[51.25,-144],[43.75,-136.75],[37.75,-131.5],[33.25,-126.75],[28.75,-121.75],[26.25,-117.25],[25,-110.25],[25,-98.75],[25.5,-85.5],[26.75,-57.5]];
const west:P[]=[[-5,-57.5],[-5.5,-96],[-6,-101.5],[-8.5,-107.5],[-12.75,-112.5],[-17.75,-115],[-26.25,-116.75],[-35.75,-119],[-46,-122],[-54.5,-124.75],[-62.5,-129.5]];
const outline=[...north,...east,...west],footprint=obstacle(outline.map(([x,z])=>({x,z})));
const triangles=ShapeUtils.triangulateShape(outline.map(p=>new Vector2(...p)),[]);
export const sajikCurbs=[north,east,west].map(chain=>[...chain].reverse());
export function onSajikRoad(x:number,z:number,margin=0){
 if(x<footprint.minX-margin||x>footprint.maxX+margin||z<footprint.minZ-margin||z>footprint.maxZ+margin)return false;
 return blocked({x,z},margin,[footprint]);
}
// Endpoints on pedestrian verges. Each crossing has two parallel stripe banks,
// with slightly different end lengths at the curb returns.
const zebras:[P,P,P,P][]=[
 [[-9.6,-110.45],[24.65,-111.15],[-5.6,-98.35],[24.85,-98.65]],
 [[-25.8,-144.1],[-27.15,-117.3],[-12.55,-144.05],[-13.65,-116.1]],
 [[10.55,-151.25],[26.1,-125.65],[20.95,-158.1],[35.8,-134.45]]
];
const mix=(a:P,b:P,t:number):P=>[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];
export const sajikCrossingEnds=zebras.map(([a,b,c,d])=>({a:mix(a,c,.5),b:mix(b,d,.5)}));
export const sajikCrossingIds=new Set([-36341,-36343,-36362]);
export const sajikStopBar:[P,P]=[[11.5,-95.5],[24.8,-95.75]];
// Approach vectors point into the junction. Phase order and timing are authored.
export const sajikStops=[
 {a:sajikStopBar[0],b:sajikStopBar[1],dx:0,dz:-1,phase:0},
 {a:[-35.5,-119.3],b:[-34,-132.8],dx:.994,dz:.11,phase:1},
 {a:[24.6,-162],b:[32,-150.5],dx:-.841,dz:.541,phase:2}
] as const;
export const sajikSurface=.233;
export function sajikStopZ(x:number){
 const [a,b]=sajikStopBar;return a[1]+(x-a[0])*(b[1]-a[1])/(b[0]-a[0]);
}
// The route target indicates the centre of the car, behind the bar.
export const palaceStopCentre=sajikStopZ(18)+3.3;

export function appendSajikRoad(out:{asphalt:number[];white:number[];yellow:number[];blue:number[]},height:(x:number,z:number)=>number){
 const drape=createDraper(height);
 for(const [a,b,c] of triangles)drape.append(out.asphalt,outline[a],outline[c],outline[b],sajikSurface);
 const quad=(target:number[],a:P,b:P,c:P,d:P)=>{
  const up=(b[1]-a[1])*(c[0]-a[0])-(b[0]-a[0])*(c[1]-a[1]);
  if(up<0){drape.append(target,a,c,b,.247);drape.append(target,a,d,c,.247);}
  else{drape.append(target,a,b,c,.247);drape.append(target,a,c,d,.247);}
 };
 const stripe=(a:P,b:P,width:number,target=out.white)=>{
  const len=Math.hypot(b[0]-a[0],b[1]-a[1]);if(len<.001)return;
  const dx=(b[1]-a[1])/len*width/2,dz=(a[0]-b[0])/len*width/2;
  quad(target,[a[0]+dx,a[1]+dz],[b[0]+dx,b[1]+dz],[b[0]-dx,b[1]-dz],[a[0]-dx,a[1]-dz]);
 };
 for(const [a,b,c,d] of zebras){
  // A fixed pitch along the crossing avoids tapered bars at an oblique kerb.
  const ux=b[0]-a[0],uz=b[1]-a[1],length=Math.hypot(ux,uz),along=(p:P)=>(p[0]*ux+p[1]*uz)/length;
  const start=Math.min(along(a),along(c)),end=Math.max(along(b),along(d));
  for(const [lo,hi] of [[0,.475],[.525,1]]){
   const p=mix(a,c,lo),q=mix(b,d,lo),r=mix(a,c,hi),s=mix(b,d,hi);
   const at=(v:number,f:P,t:P)=>mix(f,t,Math.max(0,Math.min(1,(v-along(f))/(along(t)-along(f)))));
   const near=Math.max(along(p),along(r)),far=Math.min(along(q),along(s));
   for(let m=start+.25;m<end;m+=1.08){
    const m0=Math.max(m,near),m1=Math.min(m+.50,far);
    if(m1-m0<.30)continue;
    quad(out.white,at(m0,p,q),at(m1,p,q),at(m1,r,s),at(m0,r,s));
   }
  }
 }
 for(const stop of sajikStops)stripe([...stop.a],[...stop.b],.46);
 // Northbound lanes and the taper of the painted median before the stop bar.
 for(const x of [13.4,16.9,20.45])stripe([x+.9,-57.5],[x,-95.4],.14);
 for(const x of [8.55,8.86])stripe([x+.5,-57.5],[x,-98.1],.13,out.yellow);
 stripe([8.86,-89.8],[11.4,-95.4],.13,out.yellow);
 stripe([11.4,-95.4],[11.4,-98.2],.13,out.yellow);
 for(const x of [-1.5,1.85,5.2])for(let z=-93;z<-57.5;z+=8)stripe([x,z],[x+.04,z+3],.14);
 for(const [x,z] of [[12,-76.7],[15.42,-76.7],[18.95,-76.7],[23.05,-76.7],[-3.15,-70],[.2,-70],[3.55,-70],[7,-70]]){
  const shape:P[]=[[x,z-1.95],[x+.55,z],[x,z+1.95],[x-.55,z]];
  for(let j=0;j<4;j++)stripe(shape[j],shape[(j+1)%4],.14);
 }
 // Guide dashes bend left into Sajik-ro. No straight lane continues into the palace.
 for(const offset of [0,3.3,6.6]){
  const p:P=[11.7+offset,-111.6],ctrl:P=[11.7+offset,-132-offset*.3],q:P=[-13.3,-130.5-offset];
  const at=(t:number)=>mix(mix(p,ctrl,t),mix(ctrl,q,t),t);
  for(let j=0;j<12;j++){stripe(at(j/12),at((j+.48)/12),.13);}
 }
}
