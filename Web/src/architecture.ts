import {isOpenRoof} from './canopies';
import {isSungnyemunPart} from './sungnyemun-layout';
import {buildingWindowPlan,type WindowPlan} from './window-lighting';
import {isGojongPart} from './gojong-layout';
import {isMapoLandmark} from './mapo-landmarks';
import {isNativeSite} from './native-sites';
import {inside} from './simulation';
import {SEJONG_FACADE_IDS} from './sejong-facade';
import {pilotFrontage,frontageFacesRoad,PILOT_PIER} from './pilot-frontage';
import {KYOBO_ID} from './kyobo-facade';
import {isHanok,DDP_IDS} from './city';
import * as T from 'three';
import {SignAtlas,SIGN_COLS,SIGN_ROWS,type Poi,type PoiStore} from './storefronts';
import {styleMaterial} from './world-style';
import {facadeProfile} from './facade-profile';
import {NumberAtlas,NameAtlas,blockNumber,complexLabel} from './apartment-numbers';
import {replacementHeight} from './landmarks';
import {buildingStyle,type Building,type Road} from './city';
import {RoadIndex,projectToRoad} from './road-index';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {masonry} from './materials';
import type {Terrain} from './terrain';
const trim=new T.MeshStandardMaterial({color:'#818783',roughness:.65,metalness:.18});
const dark=new T.MeshStandardMaterial({color:'#23292d',roughness:.65,metalness:.25});
const glass=styleMaterial(new T.MeshPhysicalMaterial({color:'#28343a',roughness:.06,metalness:0,ior:1.52,envMapIntensity:1.1}),{glass:true});
const roof=new T.MeshStandardMaterial({color:'#526d60',roughness:.94});
const canvasMat=new T.MeshStandardMaterial({color:'#ffffff',roughness:1});
const wood=new T.MeshStandardMaterial({color:'#705542',roughness:.9});
let palette:T.Material[]|undefined,signMaterial:T.MeshStandardMaterial|undefined,interiorMaterial:T.MeshStandardMaterial|undefined;
/** Keep projecting canopies out of narrow streets, including the rear camera's sightline. */
export function awningFits(index:RoadIndex,x:number,z:number,ux:number,uz:number,width:number){
 for(const d of [-width*.5,0,width*.5]){
  const px=x+ux*d,pz=z+uz*d;
  for(const segment of index.near(px,pz)){
   if(segment.road.bridge)continue;
   if(projectToRoad(px,pz,segment).distance<segment.road.width*.5+.35)return false;
  }
 }
 return true;
}
export function buildingSeed(id:number|string){let seed=0;for(const c of String(id))seed=(seed*31+c.charCodeAt(0))>>>0;return seed;}
function materials(){return palette??= [trim,dark,glass,roof,masonry('brick_wall_001','#b57a62',1),masonry('concrete_wall_006','#d9dad6',3),masonry('concrete_wall_006','#b2aaa0',3),canvasMat,wood];}
function shopSigns(){if(signMaterial)return signMaterial;const c=document.createElement('canvas');c.width=4096;c.height=512;const ctx=c.getContext('2d')!;const words=['서울 커피','우리 동네 마트','온누리 약국','김밥 · 분식','공인중개사','크린 세탁','서울 식당','헤어 살롱','베이커리','사진관','치과 의원','한식 백반','수제 버거','열린 문구','안경','꽃집','24시 편의점','돼지갈비','순대국','휴대폰 대리점','태권도장','네일 아트','반찬가게','정육점','떡볶이','한의원','PC방','노래연습장','부동산','세탁소','치킨 호프','과일 야채'],colors=['#292826','#306354','#e5e6da','#973f28','#e0d7bc','#334a61','#613d32','#353138'];words.forEach((word,i)=>{const x=i%8*512,y=Math.floor(i/8)*128;ctx.fillStyle=colors[i%8];ctx.fillRect(x,y,512,128);ctx.fillStyle=i%8===2?'#24764b':i%8===4?'#293b43':'#ece9de';ctx.font='bold 53px sans-serif';ctx.textAlign='center';ctx.fillText(word,x+256,y+68,466);ctx.font='17px sans-serif';ctx.fillText(['COFFEE & DESSERT','OPEN DAILY','건강한 하루','매일 정성껏'][i%4],x+256,y+105,400);ctx.fillStyle='#ffffff12';ctx.fillRect(x,y,512,4);ctx.fillStyle='#00000035';ctx.fillRect(x,y+120,512,8);});const texture=new T.CanvasTexture(c);texture.colorSpace=T.SRGBColorSpace;texture.anisotropy=16;signMaterial=new T.MeshStandardMaterial({map:texture,roughness:.7,side:T.DoubleSide,emissive:'#ffffff',emissiveMap:texture,emissiveIntensity:.12});signMaterial.userData.sign=true;return signMaterial;}
let verticalMaterial:T.MeshStandardMaterial|undefined;
/** Vertical lightbox signs (돌출간판) of Seoul's mixed-use streets: stacked Hangul on red, blue, white or yellow faces. Generic trades only. */
const VERTICAL_WORDS=['약국','치과','노래방','학원','병원','PC방','호프','당구장','부동산','미용실','피아노','태권도','한의원','안경','내과','고기','치킨','모텔','교회','수학','영어','네일','국밥','커피'];
export const VERTICAL_COLS=12,VERTICAL_ROWS=2;
function verticalSigns(){if(verticalMaterial)return verticalMaterial;const c=document.createElement('canvas');c.width=VERTICAL_COLS*96;c.height=VERTICAL_ROWS*384;const ctx=c.getContext('2d')!;
 const faces=[['#c8262c','#ffffff'],['#1d4f9c','#ffffff'],['#f4f1e6','#c8262c'],['#f2c230','#1d1d1d'],['#ffffff','#1d4f9c'],['#2b8a4a','#ffffff']];
 VERTICAL_WORDS.forEach((word,i)=>{const x=i%VERTICAL_COLS*96,y=Math.floor(i/VERTICAL_COLS)*384,[bg,fg]=faces[(i*5)%faces.length];ctx.fillStyle=bg;ctx.fillRect(x+2,y+2,92,380);ctx.strokeStyle=fg;ctx.lineWidth=3;ctx.strokeRect(x+8,y+8,80,368);
  ctx.fillStyle=fg;const chars=[...word],size=Math.min(74,300/chars.length);ctx.font=`bold ${size}px sans-serif`;ctx.textAlign='center';ctx.textBaseline='middle';chars.forEach((ch,k)=>ctx.fillText(ch,x+48,y+192+(k-(chars.length-1)/2)*size*1.08,84));});
 const t=new T.CanvasTexture(c);t.colorSpace=T.SRGBColorSpace;t.anisotropy=8;verticalMaterial=new T.MeshStandardMaterial({map:t,roughness:.6,emissive:'#ffffff',emissiveMap:t,emissiveIntensity:.13,side:T.DoubleSide});verticalMaterial.userData.sign=true;return verticalMaterial;}
export function shopInteriors(){if(interiorMaterial)return interiorMaterial;const c=document.createElement('canvas');c.width=1024;c.height=512;const ctx=c.getContext('2d')!;for(let j=0;j<4;j++){const x=j*256;ctx.fillStyle=['#333330','#373938','#4a3d33','#323b3a'][j];ctx.fillRect(x,0,256,512);ctx.fillStyle='#9b9383';ctx.beginPath();ctx.moveTo(x,0);ctx.lineTo(x+256,0);ctx.lineTo(x+215,90);ctx.lineTo(x+40,90);ctx.closePath();ctx.fill();ctx.fillStyle='#59534a';ctx.beginPath();ctx.moveTo(x,512);ctx.lineTo(x+256,512);ctx.lineTo(x+215,380);ctx.lineTo(x+40,380);ctx.closePath();ctx.fill();ctx.fillStyle='#e8dbc0';for(let n=0;n<3;n++)ctx.fillRect(x+52+n*61,28,33,7);for(let row=0;row<4;row++){ctx.fillStyle='#85705b';ctx.fillRect(x+42,145+row*58,170,6);for(let k=0;k<10;k++){ctx.fillStyle=['#aea18a','#beb9a0','#74816e','#bc9f74','#8c6e56'][(k+row+j)%5];ctx.fillRect(x+46+k*16,124+row*58,10,21);}}if(j!==1){ctx.fillStyle=j===0?'#60584d':j===2?'#696358':'#5c625f';ctx.fillRect(x+41,91,175,264);if(j===0){ctx.fillStyle='#242b2b';ctx.fillRect(x+65,110,125,85);ctx.fillStyle='#d4cbb7';ctx.font='14px sans-serif';ctx.fillText('COFFEE',x+85,143);for(let k=0;k<4;k++)ctx.fillRect(x+78,156+k*7,90-k*8,2);ctx.fillStyle='#2f382e';ctx.beginPath();ctx.ellipse(x+190,287,20,32,0,0,Math.PI*2);ctx.fill();}else if(j===2){for(let k=0;k<3;k++){ctx.fillStyle='#e5dac5';ctx.fillRect(x+52+k*52,110,43,90);ctx.fillStyle='#9e6545';ctx.beginPath();ctx.arc(x+74+k*52,148,15,0,Math.PI*2);ctx.fill();ctx.fillStyle='#3b3530';ctx.fillRect(x+59+k*52,179,28,4);}}else{ctx.fillStyle='#9c9e91';for(let k=0;k<22;k++)ctx.fillRect(x+44,100+k*9,170,5);ctx.fillStyle='#3a3f3b';ctx.fillRect(x+100,280,54,65);}}ctx.fillStyle='#716757';ctx.fillRect(x+48,366,160,72);ctx.fillStyle='#b3a38b';ctx.fillRect(x+43,356,170,10);ctx.fillStyle='#202524';ctx.fillRect(x+158,333,31,23);const shade=ctx.createLinearGradient(x,0,x+256,0);shade.addColorStop(0,'#000000b0');shade.addColorStop(.25,'#00000000');shade.addColorStop(.75,'#00000000');shade.addColorStop(1,'#00000099');ctx.fillStyle=shade;ctx.fillRect(x,0,256,512);}const map=new T.CanvasTexture(c);map.colorSpace=T.SRGBColorSpace;interiorMaterial=new T.MeshStandardMaterial({map,roughness:.7,emissiveMap:map,emissive:'#ffffff',emissiveIntensity:.28,side:T.DoubleSide});return interiorMaterial;}
// Only nearby façades receive depth. Shared instancing keeps the city within a bounded draw-call budget.
export class NearArchitecture {
 group=new T.Group();lastX=Infinity;lastZ=Infinity;revision=-1;buildMs=0;private builder:Generator<void>|undefined;
 needsUpdate(x:number,z:number,revision:number){return this.builder?(revision!==this.revision||Math.hypot(x-this.lastX,z-this.lastZ)>200):(revision!==this.revision||Math.hypot(x-this.lastX,z-this.lastZ)>=35);}
 /** Lit shopfronts around the player: position on the pavement and the direction along the wall. */
 shopLights:{x:number;z:number;yaw:number;w:number;tone:number}[]=[];
 constructor(private terrain:Terrain,private scene:T.Scene,private pois?:PoiStore){scene.add(this.group);}
 /** Korean shop signs are backlit: they glow strongly after dark. */
 setNight(night:boolean){const v=night?1.15:.13;for(const o of this.group.children){const m=(o as T.Mesh).material as T.MeshStandardMaterial|undefined;if(m&&(m.userData?.sign||m.userData?.realSigns)&&m.emissiveIntensity!==v)m.emissiveIntensity=v;}}
 update(x:number,z:number,buildings:Building[],roads:Road[],revision=0){if(!this.needsUpdate(x,z,revision))return;this.builder?.return(undefined);this.builder=this.build(x,z,buildings,roads,revision);this.buildMs=0;}
 get building(){return !!this.builder;}
 /** Builds for a few milliseconds per frame while driving; the loading screen can afford more. */
 pump(budget=3){if(!this.builder)return;const start=performance.now();let done=false;do{done=!!this.builder.next().done;}while(!done&&performance.now()-start<budget);this.buildMs=Math.max(this.buildMs,+(performance.now()-start).toFixed(2));if(done)this.builder=undefined;}
 private *build(x:number,z:number,buildings:Building[],roads:Road[],revision:number):Generator<void>{
  const index=new RoadIndex(roads,x,z);this.lastX=x;this.lastZ=z;this.revision=revision;

  // Real mapped businesses near the player, binned on a 20 m grid; each name is signed once per build.
  const poiGrid=new Map<string,Poi[]>();if(this.pois)for(const p of this.pois.near(x,z,320)){const k=`${Math.floor(p[0]/20)}_${Math.floor(p[1]/20)}`;let list=poiGrid.get(k);if(!list)poiGrid.set(k,list=[]);list.push(p);}
  const usedPoi=new Set<string>(),signAtlas=new SignAtlas(),realSigns:T.BufferGeometry[]=[],numberAtlas=new NumberAtlas(),numbers:T.BufferGeometry[]=[],nameAtlas=new NameAtlas(),names:T.BufferGeometry[]=[];
  // Street-level bays take businesses registered on the ground floor (or unknown); upper floors take that floor's tenants.
  // Native landmarks carry their own signs, so the businesses inside them are not offered to the neighbours.
  for(const b of buildings)if(isNativeSite(b.id)&&b.ring.some(p=>Math.hypot(p[0]-x,p[1]-z)<330)){const ring=b.ring.map(p=>({x:p[0],z:p[1]}));for(const list of poiGrid.values())for(const p of list)if(inside({x:p[0],z:p[1]},ring))usedPoi.add(p[2]);}
  const pickPoi=(wx:number,wz:number,storey?:number,reach=40)=>{let best:Poi|undefined,bd=reach;const ci=Math.floor(wx/20),cj=Math.floor(wz/20);for(let i=ci-2;i<=ci+2;i++)for(let j=cj-2;j<=cj+2;j++)for(const p of poiGrid.get(`${i}_${j}`)||[]){if(usedPoi.has(p[2]))continue;const f=p[4]??0;if(storey===undefined?f>1:f!==storey)continue;const d=Math.hypot(p[0]-wx,p[1]-wz);if(d<bd){bd=d;best=p;}}if(best)usedPoi.add(best[2]);return best;};
  const leds:T.BufferGeometry[]=[],signs:T.BufferGeometry[]=[],verticals:T.BufferGeometry[]=[],interiors:T.BufferGeometry[]=[],mats=materials(),buckets:{matrix:T.Matrix4;color:T.Color}[][]=mats.map(()=>[]),q=new T.Quaternion();
  const glassPlans:number[]=[];let plan:WindowPlan;
  const box=(type:number,x:number,y:number,z:number,w:number,h:number,d:number,yaw=0,color='#ffffff')=>{if(w<=0||h<=0||d<=0||buckets[type].length>=26000)return;if(type===2)glassPlans.push(...plan);q.setFromAxisAngle(new T.Vector3(0,1,0),yaw);buckets[type].push({matrix:new T.Matrix4().compose(new T.Vector3(x,y,z),q,new T.Vector3(w,h,d)),color:new T.Color(color)});};
  const seen=new Set<string>();const near=buildings.filter(b=>{const id=String(b.id);if(seen.has(id))return false;seen.add(id);return !isOpenRoof(b)&&!isSungnyemunPart(b.id)&&!isGojongPart(b.id)&&!isMapoLandmark(b.id)&&!isNativeSite(b.id)&&b.id!==KYOBO_ID&&b.type!=='train_station'&&!DDP_IDS.has(String(b.id))&&!SEJONG_FACADE_IDS.has(b.id)&&!replacementHeight(id)&&!b.palace&&!isHanok(b)&&!['roof','bridge','carport','shelter','city_gate','construction'].includes(b.type)&&b.ring.some(p=>Math.hypot(p[0]-x,p[1]-z)<260);}).sort((a,b)=>Math.hypot(a.ring[0][0]-x,a.ring[0][1]-z)-Math.hypot(b.ring[0][0]-x,b.ring[0][1]-z)).slice(0,150);
  const shopLights:NearArchitecture['shopLights']=[],nextGroup=new T.Group();let installed=false,realMaterial:T.MeshStandardMaterial|undefined,numberMaterial:T.MeshStandardMaterial|undefined,nameMaterial:T.MeshStandardMaterial|undefined;try{
  for(const b of near){const base=Math.min(...b.ring.map(p=>this.terrain.height(p[0],p[1]))),top=Math.max(...b.ring.map(p=>this.terrain.height(p[0],p[1])))+b.height,h=top-base,profile=facadeProfile(b);plan=buildingWindowPlan(b,base,h,profile.floor);const fh=1/plan[2],floors=Math.round((h-.3)/fh),seed=buildingSeed(b.id),style=profile.family==='curtain'?4:buildingStyle(b)===4?2:buildingStyle(b),wall=profile.brickFace?4:profile.family==='stone-office'?6:5;
   // Painted block number on the two longest walls of a mapped apartment tower.
   const label=b.type==='apartments'&&h>=25?blockNumber(b.name):null,numberSlot=label?numberAtlas.slot(label):-1,lengths=b.ring.map((p,i)=>Math.hypot(b.ring[(i+1)%b.ring.length][0]-p[0],b.ring[(i+1)%b.ring.length][1]-p[1])),numberWalls=new Set(numberSlot>=0?(()=>{
    // Seoul towers carry the number and complex name on the windowless end walls (측벽); on slab blocks those are the short sides.
    const edges=lengths.map((l,i)=>[l,i]).filter(p=>p[0]>=8),max=Math.max(...lengths),ends=edges.filter(p=>p[0]<=max*.6).sort((p,q)=>q[0]-p[0]).slice(0,2);
    return (ends.length?ends:edges.sort((p,q)=>q[0]-p[0]).slice(0,2)).map(p=>p[1]);})():[]);
   const area=b.ring.reduce((v,p,i)=>v+p[0]*b.ring[(i+1)%b.ring.length][1]-b.ring[(i+1)%b.ring.length][0]*p[1],0),side=area>0?1:-1;
   let numberPlane:(()=>void)|undefined;
   for(let i=0;i<b.ring.length;i++){const a=b.ring[i],c=b.ring[(i+1)%b.ring.length],dx=c[0]-a[0],dz=c[1]-a[1],len=Math.hypot(dx,dz);if(len<3)continue;const ux=dx/len,uz=dz/len,nx=uz*side,nz=-ux*side,yaw=-Math.atan2(dz,dx),mx=(a[0]+c[0])/2,mz=(a[1]+c[1])/2;
    if(Math.hypot(mx-x,mz-z)>245)continue;
    const wallColor=profile.color;
    const local=(type:number,u:number,y:number,out:number,w:number,h:number,d:number,color=(type===5||type===6)?wallColor:'#ffffff')=>box(type,a[0]+ux*u+nx*out,base+y,a[1]+uz*u+nz*out,w,h,d,yaw,color);
    local(0,len/2,h+.2,.03,len,.4,.5);local(1,len/2,.22,.22,len,.4,.42);
    const bays=Math.max(1,Math.round(len/profile.bay)),bw=len/bays;
    const facingRoad=frontageFacesRoad(index,mx,mz,profile.label);
    const shops=facingRoad&&profile.shops&&len>5;
    const pilot=pilotFrontage(mx,mz,len,h,profile.label,facingRoad)&&!shops;
    if(numberWalls.has(i)){const w=Math.min(len*.7,20),hh=w/4;const cl=complexLabel((b as {complex?:string}).complex),ns=cl?nameAtlas.slot(cl):-1;numberPlane=()=>{const blank=nameAtlas.slot('\u0000'),bh=hh+(ns>=0?w*1.1/8+.3:0)+1.6;if(blank>=0)plane(names,len/2,h-.8-bh/2,.42,Math.min(len-.4,w*1.25),bh,blank%nameAtlas.cols,nameAtlas.cols,nameAtlas.rows,Math.floor(blank/nameAtlas.cols));plane(numbers,len/2,h-hh/2-1.6,.5,w,hh,numberSlot%numberAtlas.cols,numberAtlas.cols,numberAtlas.rows,Math.floor(numberSlot/numberAtlas.cols));if(ns>=0){const nw=w*1.1,nh=nw/8;plane(names,len/2,h-hh-1.6-nh/2-.3,.5,nw,nh,ns%nameAtlas.cols,nameAtlas.cols,nameAtlas.rows,Math.floor(ns/nameAtlas.cols));}};}
    const plane=(list:T.BufferGeometry[],u:number,y:number,out:number,w:number,hh:number,col:number,cols:number,rows=1,row=0)=>{const g=new T.PlaneGeometry(w,hh),uv=g.getAttribute('uv');for(let n=0;n<uv.count;n++)uv.setXY(n,(col+uv.getX(n))/cols,(rows-1-row+uv.getY(n))/rows);g.rotateY(yaw+(side>0?Math.PI:0));g.translate(a[0]+ux*u+nx*out,base+y,a[1]+uz*u+nz*out);list.push(g);};
    // Large LED screens (대형 전광판) on the main wall of commercial towers, as filmed along Gangnam-daero, in Myeongdong, at COEX and in Hongdae.
    if(ledWall(b,h,lengths,i,seed)){const w=Math.min(len*.7,22),hh=Math.min(h*.4,w*.6,14);plane(leds,len/2,Math.min(h-hh/2-1.5,Math.max(8+hh/2,h*.62)),.4,w,hh,seed%LED_COLS,LED_COLS,LED_ROWS,(seed>>3)%LED_ROWS);}
    if(numberPlane){numberPlane();numberPlane=undefined;}
    if(shops){
     const spans=Math.max(1,Math.round(len/14));for(let k=0;k<spans;k++){const u=len*(k+.5)/spans;shopLights.push({x:a[0]+ux*u+nx*1.6,z:a[1]+uz*u+nz*1.6,yaw:Math.atan2(dx,-dz),w:len/spans,tone:(seed*7+i*3+k*5)%6});}
     // Opaque recessed display interiors with physical door frames and handles.
     local(1,len/2,1.8,.06,len,3.6,.1);
     for(let bay=0;bay<bays;bay++){const u=(bay+.5)*bw,id=(seed+bay+i)%16,generic=(seed*13+bay*7+i*3)%32,signW=bw-.28;
      plane(interiors,u,1.65,.13,bw-.35,2.85,[0,1,1,2,3,3,2,3,0,3,3,2,2,1,3,0][id],4);
      for(const offset of [-.5,.5])local(0,u+offset*bw,1.75,.38,.13,3.5,.45);
      local(1,u,1.65,.27,.075,2.8,.18);local(0,u+.25,1.3,.36,.04,.55,.06);local(0,u,3.25,.38,bw,.23,.5);local(0,u,.32,.35,bw,.12,.7);
      const poi=pickPoi(a[0]+ux*u,a[1]+uz*u),slot=poi?signAtlas.slot(poi):-1;
      const sign=(u2:number,y:number,out:number,w:number,hh:number)=>slot>=0?plane(realSigns,u2,y,out,w,hh,slot%SIGN_COLS,SIGN_COLS,SIGN_ROWS,Math.floor(slot/SIGN_COLS)):plane(signs,u2,y,out,w,hh,generic%8,8,4,Math.floor(generic/8));
      local(1,u,3.65,.34,signW,.85,.4);sign(u,3.65,.56,signW,.82);
      if(h<35&&(seed+bay)%3!==0&&awningFits(index,a[0]+ux*u+nx*1.78,a[1]+uz*u+nz*1.78,ux,uz,bw-.2)){const col=['#39584f','#713f34','#2f434f','#b0a18a'][id%4];local(7,u,3.05,.95,bw-.2,.12,1.65,col);local(7,u,2.91,1.73,bw-.2,.3,.08,col);for(const o of [-.42,.42])local(1,u+o*bw,2.98,.98,.035,.035,1.6);}
      if(bay===0&&h<35){local(0,u-bw*.4,5,.55,.7,1.55,.6);sign(u-bw*.4,5,.87,.66,1.45);}
     }
     // Upper-floor signboards: in Sinchon, Hongdae and Jongno photographs nearly every floor of a commercial building carries its own
     // wide horizontal board just under the next floor's slab (cafés, academies, clinics, karaoke), stacked up the façade.
     if(h>=7&&len>5){const upper=Math.min(Math.max(0,floors-1),4);for(let f=1;f<=upper;f++){if((seed+f*5+i)%5===0)continue;const per=len>14?2:1;
      for(let q=0;q<per;q++){const w=len/per-.8,u=len*(q+.5)/per,g2=(seed*7+f*11+q*5+i*3)%32,y=.3+(f+1)*fh-.5;local(0,u,y,.1,w+.12,.86,.08);plane(signs,u,y,.15,w,.72,g2%8,8,4,Math.floor(g2/8));}}}
     // Protruding vertical signs on the upper floors, perpendicular to the wall so they stack up along the street.
     if(h>=7&&len>5){const count=Math.min(3,Math.max(1,Math.floor(len/7)));for(let k=0;k<count;k++){const u=len*(k+.5)/count,slot=(seed*7+i*3+k*5)%VERTICAL_WORDS.length,sh=Math.min(h-4.6,Math.max(2.4,fh*1.9)),sy=4.6+sh/2,out=.95;
      local(1,u,sy,.45,.07,.09,.9);local(1,u,sy+sh/2-.15,.45,.07,.09,.9);
      for(const flip of [0,Math.PI]){const g=new T.PlaneGeometry(.68,sh),uv=g.getAttribute('uv'),col=slot%VERTICAL_COLS,row=Math.floor(slot/VERTICAL_COLS);for(let n=0;n<uv.count;n++)uv.setXY(n,(col+uv.getX(n))/VERTICAL_COLS,(VERTICAL_ROWS-1-row+uv.getY(n))/VERTICAL_ROWS);
       g.rotateY(yaw+Math.PI/2+flip);g.translate(a[0]+ux*(u+(flip?-.04:.04))+nx*out,base+sy,a[1]+uz*(u+(flip?-.04:.04))+nz*out);verticals.push(g);}
      local(0,u,sy,out,.06,sh+.08,.72);}}
    }
    if(style===4){
     const begin=shops?4.15:.3,hh=h-begin;
     if(hh>0){local(1,len/2,begin+hh/2,.02,len,hh,.08);for(let bay=0;bay<bays*2;bay++){const u=(bay+.5)*bw/2;local(2,u,begin+hh/2,.1,bw/2-.1,hh,.08,(seed+bay)%5===0?'#829394':'#d0d8dd');}for(let bay=0;bay<=bays*2;bay++)local(0,bay*bw/2,begin+hh/2,.27,.085,hh,.36);for(let floor=1;floor<floors;floor++){const y=floor*fh;if(y<begin)continue;local(1,len/2,y,.18,len,.5,.16);local(0,len/2,y+.28,.28,len,.08,.3);} }
    }else{
     const start=shops?Math.max(1,Math.ceil(4.15/fh)):pilot?1:0;
     // Hide the distant flat window atlas beneath the new façade, then create real recesses.
     const cladH=Math.min(h,16*fh+.3);local(1,len/2,cladH/2,.015,len,cladH,.02);
     if(shops&&start*fh>4.1)local(wall,len/2,(start*fh+4.1)/2,.2,len,start*fh-4.1,.32);
     // 1980s–2000s Seoul offices (Teheran-ro, Jongno, Yeouido) mostly have continuous ribbon windows between granite spandrels.
     const tower=b.type==='apartments'&&h>=25,ribbon=profile.family==='stone-office'&&seed%3!==0||tower;
     // Apartment slabs: the short end walls are windowless and carry the block number.
     const blankEnd=tower&&len<Math.max(...lengths)*.5&&len<24;
     if(blankEnd)local(wall,len/2,h/2,.04,len,h-.2,.06);
     for(let floor=start;floor<(blankEnd?0:Math.min(floors,16));floor++){
      const y0=.3+floor*fh,wh=fh*(profile.family==='civic'?.66:ribbon?.5:.58),wy=y0+fh*.55;
      local(wall,len/2,y0+fh*.12,.22,len,fh*.24,.4);local(wall,len/2,y0+fh*.92,.22,len,fh*.16,.4);
      for(let bay=0;bay<bays;bay++){const u=(bay+.5)*bw,ww=bw*(ribbon?.95:profile.window);
       for(const s of [-1,1])local(wall,u+s*(bw+ww)/4,wy,.22,(bw-ww)/2,fh*.6,.4);
       // A stable mix per bay avoids diagonal repeats on long elevations.
       const pane=buildingSeed(b.id+'_'+i+'_'+floor+'_'+bay);
       local(2,u,wy,.075,ww,wh,.08,['#b4c0c7','#859398','#d1d1c2','#9faeb9'][(pane^(pane>>>5)^(pane>>>11))&3]);
       for(const s of [-1,1]){local(0,u+s*ww/2,wy,.27,.075,wh+.12,.19);local(0,u,wy+s*wh/2,.27,ww+.12,.075,.19);}
       local(0,u,wy,.27,.065,wh,.19);local(0,u,wy-wh/2-.045,.3,ww+.16,.08,profile.family==='stone-office'?.22:.38);
       if(profile.family!=='civic'&&Math.hypot(mx-x,mz-z)<85&&(pane^(pane>>>4))%5===0){for(let slat=0;slat<5;slat++)local(7,u,wy+wh/2-.12-slat*.11,.145,ww-.1,.065,.025,'#a69f8c');}
       if(profile.family!=='civic'&&profile.family!=='stone-office'&&h<35&&floor<4&&(seed+floor+bay)%3===0){local(0,u+ww*.4,wy-wh/2-.47,.53,.85,.55,.6);local(1,u+ww*.4,wy-wh/2-.47,.85,.62,.39,.025);for(let l=0;l<5;l++)local(0,u+ww*.4,wy-wh/2-.62+l*.07,.87,.6,.025,.035);}
       if(b.type==='apartments'&&floor>0&&(tower||floor<7&&(seed+bay)%2===0)){local(0,u,wy-wh/2-.18,.7,ww+.3,.18,1.1);local(0,u,wy-wh/2+.55,1.2,ww+.25,.05,.05);for(let n=0;n<6;n++)local(0,u-ww/2+n*ww/5,wy-wh/2+.17,1.2,.035,.75,.035);}
      }
      // Upper-floor tenants from the business register (학원, 의원, 노래방, 부동산…) get the window-band signs Seoul streets are
      // known for, on the storey they are registered on.
      if(shops&&floor>=1&&floor<=9){const parts=len>16?2:1;for(let k=0;k<parts;k++){const u=len*(k+.5)/parts,poi=pickPoi(a[0]+ux*u,a[1]+uz*u,floor+1,30),slot=poi?signAtlas.slot(poi):-1;
       if(slot>=0){const w=Math.min(len/parts-.8,8.5);local(1,u,wy+wh*.12,.4,w+.2,fh*.4,.05);plane(realSigns,u,wy+wh*.12,.44,w,fh*.37,slot%SIGN_COLS,SIGN_COLS,SIGN_ROWS,Math.floor(slot/SIGN_COLS));}}}
     }
     // Drainpipes and restrained floor courses break up large blank expanses.
     if(h<60)for(const u of [.35,len-.35])local(1,u,h/2,.5,.08,h,.08);
     // City-gas risers: Seoul's low-rise villas and shophouses carry yellow gas pipes up the outside wall, with a branch to each floor.
     if(h<22&&len>6&&['brick','residential','retail'].includes(profile.family)&&(seed+i)%3===0){const u=len*(.12+((seed>>3)%5)*.04),gas='#e0b631';
      local(7,u,h/2,.46,.07,h-.4,.07,gas);for(let f=1;f<Math.min(floors,6);f++){const y=.3+f*fh+.25,run=Math.min(len*.35,4+((seed+f)%3));local(7,u+run/2,y,.46,run,.06,.06,gas);local(1,u+run,y-.18,.5,.18,.26,.12);}}
    }
    if(facingRoad&&!shops&&len>10){
     const entry=Math.min(7,len*.25),u=len/2;
     local(1,u,1.8,.24,entry,3.6,.32);plane(interiors,u,1.75,.43,entry-.3,3.2,3,4);
     for(const o of [-1,0,1])local(0,u+o*entry/2,1.85,.57,.1,3.7,.18);
     local(0,u,3.75,1.4,entry+1.5,.2,2.8);
     local(wall,u,.23,.9,entry+1.2,.14,1.8);
     if(profile.family==='civic')for(let bay=0;bay<=bays;bay++)local(wall,bay*bw,h*.5,.5,.48,h-.5,.95);
    }
    // The pilot avenue gets an articulated ground-floor podium. Keep new mass within
    // the existing entrance/canopy envelope; these are interpretations, not surveyed façades.
    if(pilot){
     const entry=Math.min(7,len*.25),u=len/2,podium=Math.min(fh+.3,h-.3);
     for(const side of [-1,1]){
      // Deep stone jambs, shadowed reveals and a sheltered threshold.
      local(wall,u+side*(entry/2+.2),PILOT_PIER.height/2,PILOT_PIER.out,PILOT_PIER.width,PILOT_PIER.height,PILOT_PIER.depth);
      local(1,u+side*(entry/2-.12),1.7,.72,.055,3.2,.7);
      local(0,u+side*.3,1.45,.48,.045,.65,.06);
     }
     // An inset door pair, transom and ceiling reveals remain visible as the
     // driver moves across the lobby. Frames fit within the existing jambs.
     const doorWidth=Math.min(.94,(entry-.55)/2);
     for(const side of [-1,1]){
      local(0,u+side*doorWidth,1.63,.59,.045,2.55,.09);
      local(0,u+side*.14,1.39,.66,.025,.58,.043);
      local(7,u+side*doorWidth*.51,1.22,.60,doorWidth-.08,.034,.022,'#afb7af');
     }
     local(0,u,2.90,.58,entry-.28,.085,.14);
     local(7,u,3.43,1.07,entry*.69,.035,.13,'#d5cbbc');
     local(1,u,3.54,.9,entry,.12,1.25);
     local(6,u,.35,.85,entry,.08,1.4,'#797c77');
     // Different bay widths and real metre-scale stone joints anchor the tall mass at eye level.
     for(let j=0;j<bays;j++){const bu=(j+.5)*bw;if(Math.abs(bu-u)<entry/2+1)continue;
      local(wall,bu,podium/2,.34,bw-.065,podium,.56);
      local(1,bu,1.05,.632,bw-.12,.025,.018);
      local(1,bu,2.1,.632,bw-.12,.025,.018);
      if(podium>3.2)local(1,bu,3.15,.632,bw-.12,.025,.018);
      local(6,bu,.46,.66,bw-.1,.22,.035,'#85867e');
      {const wh=Math.min(2.55,podium-1.1),wy=.8+wh/2;
       local(1,bu,wy,.66,bw*.66,wh,.06);
       local(2,bu,wy,.71,bw*.66-.12,wh-.12,.04);
       local(0,bu,wy,.77,.065,wh,.08);
      }
     }
    }
    if(h<35&&facingRoad){local(5,len/2,h+.45,.03,len,.75,.36);local(0,len/2,h+.86,.03,len+.3,.1,.6);}
   }
   yield;
  }
  realMaterial=realSigns.length?signAtlas.material():undefined;numberMaterial=numbers.length?numberAtlas.material():undefined;nameMaterial=names.length?nameAtlas.material():undefined;
  for(const [list,material] of [[leds,leds.length?ledScreens():undefined],[verticals,verticals.length?verticalSigns():undefined],[signs,shopSigns()],[interiors,shopInteriors()],[realSigns,realMaterial],[numbers,numberMaterial],[names,nameMaterial]] as const)if(list.length&&material){const mesh=new T.Mesh(mergeGeometries(list),material);mesh.receiveShadow=true;nextGroup.add(mesh);yield;}
  for(let i=0;i<mats.length;i++){if(!buckets[i].length)continue;const mesh=new T.InstancedMesh(new T.BoxGeometry(1,1,1),mats[i],buckets[i].length);if(i===2)mesh.geometry.setAttribute('windowPlan',new T.InstancedBufferAttribute(new Float32Array(glassPlans),3));
   nextGroup.add(mesh);for(let j=0;j<buckets[i].length;j++){const {matrix,color}=buckets[i][j];mesh.setMatrixAt(j,matrix);mesh.setColorAt(j,color);if(j%2000===1999)yield;}mesh.castShadow=mesh.receiveShadow=true;mesh.computeBoundingSphere();yield;}
  for(const o of [...this.group.children]){this.group.remove(o);if(o instanceof T.Mesh){if(o instanceof T.InstancedMesh)o.dispose();o.geometry.dispose();const m=o.material as T.MeshStandardMaterial;if(m.userData?.realSigns){m.map?.dispose();m.dispose();}}}
  for(const child of [...nextGroup.children])this.group.add(child);installed=true;this.shopLights=shopLights;
  }finally{for(const g of [...signs,...interiors,...realSigns,...numbers,...names])g.dispose();if(!installed){for(const o of nextGroup.children)if(o instanceof T.Mesh){if(o instanceof T.InstancedMesh)o.dispose();o.geometry.dispose();}if(realMaterial){realMaterial.map?.dispose();realMaterial.dispose();}if(numberMaterial){numberMaterial.map?.dispose();numberMaterial.dispose();}if(nameMaterial){nameMaterial.map?.dispose();nameMaterial.dispose();}}}
 }
}

/** Districts where photographs and drive videos show big LED screens on building fronts (local metres). */
const LED_AREAS:[number,number,number,number][]=[[4000,7400,5000,9300],[300,800,1300,1600],[6800,6500,7800,7400],[-5300,1900,-4500,2700]];
export function inLedArea(b:{ring:number[][]}){const n=b.ring.length,x=b.ring.reduce((a,p)=>a+p[0],0)/n,z=b.ring.reduce((a,p)=>a+p[1],0)/n;return LED_AREAS.some(([x0,z0,x1,z1])=>x>x0&&x<x1&&z>z0&&z<z1);}
/** One screen per qualifying building, on its longest wall: commercial, retail or office blocks at least 20 m tall, about two in three of them. */
export function ledWall(b:{type:string;ring:number[][]},h:number,lengths:number[],edge:number,seed:number){
 if(h<20||!['commercial','retail','office','yes'].includes(b.type)||seed%3===0||!inLedArea(b))return false;const max=Math.max(...lengths);return max>=12&&lengths[edge]===max;}
const LED_COLS=4,LED_ROWS=2;let ledMaterial:T.MeshBasicMaterial|undefined;
const LED_ADS:[string,string,string,string][]=[['#ff2d75','#5b2bff','겨울 세일','UP TO 50%'],['#00c2ff','#003b8f','K-POP','LIVE CONCERT'],['#ffb800','#ff4d00','NEW','신제품 출시'],['#14d9a0','#0b5d7a','K-BEAUTY','뷰티 페스타'],['#ffffff','#c9d6e8','SEOUL','서울의 겨울'],['#8a2bff','#ff3cac','뮤지컬','12월 개막'],['#ff3b30','#7a0000','앱 다운로드','지금 바로'],['#00e676','#00796b','카페','시즌 메뉴']];
function ledScreens(){if(ledMaterial)return ledMaterial;const c=document.createElement('canvas');c.width=2048;c.height=1024;const g=c.getContext('2d')!;
 LED_ADS.forEach(([a,b,big,small],i)=>{const x=(i%LED_COLS)*512,y=Math.floor(i/LED_COLS)*512,gr=g.createLinearGradient(x,y,x+512,y+512);gr.addColorStop(0,a);gr.addColorStop(1,b);g.fillStyle=gr;g.fillRect(x,y,512,512);
  g.fillStyle='rgba(255,255,255,.18)';for(let k=0;k<5;k++){g.beginPath();g.arc(x+80+k*90,y+400-k*40,40+k*12,0,Math.PI*2);g.fill();}
  g.fillStyle='#ffffff';g.textAlign='center';g.font='bold 120px sans-serif';g.fillText(big,x+256,y+250,470);g.font='bold 56px sans-serif';g.fillText(small,x+256,y+350,470);
  g.fillStyle='#111';g.fillRect(x,y,512,10);g.fillRect(x,y+502,512,10);g.fillRect(x,y,10,512);g.fillRect(x+502,y,10,512);});
 const t=new T.CanvasTexture(c);t.colorSpace=T.SRGBColorSpace;t.anisotropy=8;ledMaterial=new T.MeshBasicMaterial({map:t,toneMapped:false,color:'#e8e8e8'});return ledMaterial;}
