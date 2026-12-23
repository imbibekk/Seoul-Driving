import {korean, onLanguageChange, t} from './language';
import {landmarkDestinations} from './landmarks';
import type {Atlas} from './streaming';
import type {Road} from './city';
import {blocked,inside,type Obstacle,type Point} from './simulation';
type Arrival = Point & {yaw:number;roadId?:number;deckLayer?:number};
export function nearestRoad(atlas:Atlas,p:Point):Arrival{let best:Arrival={x:p.x,z:p.z,yaw:0},distance=Infinity;for(const r of atlas.roads)for(let i=1;i<r.points.length;i++){const a={x:r.points[i-1][0],z:r.points[i-1][1]},b={x:r.points[i][0],z:r.points[i][1]},dx=b.x-a.x,dz=b.z-a.z,t=Math.max(.1,Math.min(.9,((p.x-a.x)*dx+(p.z-a.z)*dz)/(dx*dx+dz*dz||1))),q={x:a.x+dx*t,z:a.z+dz*t};const d=Math.hypot(q.x-p.x,q.z-p.z);if(d<distance&&atlas.boundary.some(r=>inside(q,r.map(v=>({x:v[0],z:v[1]}))))){distance=d;best={...q,roadId:r.id,yaw:Math.atan2(dx,-dz)};}}return best;}
export function setupAtlas(atlas:Atlas,travel:(p:Arrival,name:string)=>Promise<void>){
 const dialog=document.getElementById('city-atlas') as HTMLDialogElement,canvas=document.getElementById('atlas-map') as HTMLCanvasElement,c=canvas.getContext('2d')!,list=document.getElementById('district-list')!,status=document.getElementById('atlas-status')!;
 const [minx,minz,maxx,maxz]=atlas.bounds,pad=25,scale=Math.min((canvas.width-pad*2)/(maxx-minx),(canvas.height-pad*2)/(maxz-minz)),ox=(canvas.width-(maxx-minx)*scale)/2-minx*scale,oz=(canvas.height-(maxz-minz)*scale)/2-minz*scale;
 function ring(r:number[][]){c.beginPath();r.forEach((p,i)=>i?c.lineTo(ox+p[0]*scale,oz+p[1]*scale):c.moveTo(ox+p[0]*scale,oz+p[1]*scale));c.closePath();}
 function draw(){
 c.fillStyle='#e3e8dc';c.fillRect(0,0,canvas.width,canvas.height);for(const r of atlas.boundary){ring(r);c.fillStyle='#f3f2e8';c.fill();c.strokeStyle='#839886';c.lineWidth=2;c.stroke();}
 for(const a of atlas.areas){ring(a.ring);c.fillStyle=a.kind==='water'?'#6fa9b6':'#a6ba92';c.fill();}
 c.strokeStyle='#bbc2b3';c.lineWidth=.7;for(const road of atlas.roads){c.beginPath();road.points.forEach((p,i)=>i?c.lineTo(ox+p[0]*scale,oz+p[1]*scale):c.moveTo(ox+p[0]*scale,oz+p[1]*scale));c.stroke();}
 for(const d of atlas.districts){ring(d.ring);c.strokeStyle='#7e958377';c.lineWidth=.7;c.stroke();c.fillStyle='#294d40';c.font='bold 12px sans-serif';c.textAlign='center';c.fillText(korean?t(d.name):d.name.replace('-gu',''),ox+d.center[0]*scale,oz+d.center[1]*scale);}
 }
 let busy=false;const visit=async(p:Point,name:string)=>{if(busy)return;busy=true;status.textContent=korean?`${t(name)} 불러오는 중…`:`Loading ${name}…`;list.querySelectorAll('button').forEach(b=>b.disabled=true);try{await travel(nearestRoad(atlas,p),name);dialog.close();}catch(e){status.textContent=korean?`이동할 수 없어요. ${e instanceof Error?t(e.message):'다시 시도하세요.'}`:`Could not load this area. Try again. ${e instanceof Error?e.message:''}`;}finally{busy=false;list.querySelectorAll('button').forEach(b=>b.disabled=false);}};
 function refresh(){
 draw();
 list.replaceChildren();
 const home=document.createElement('button');home.textContent=t('Gwanghwamun · Starting point');home.onclick=()=>visit({x:19,z:220},'Gwanghwamun');list.append(home);
 for(const l of landmarkDestinations){const b=document.createElement('button');b.textContent=t(l.name);b.onclick=()=>visit({x:l.center[0],z:l.center[1]},l.name);list.append(b);}
 for(const d of [...atlas.districts].sort((a,b)=>t(a.name).localeCompare(t(b.name),korean?'ko':'en'))){const b=document.createElement('button');b.textContent=t(d.name);b.onclick=()=>visit({x:d.center[0],z:d.center[1]},d.name);list.append(b);}
 }
 refresh();onLanguageChange(refresh);
 canvas.onclick=e=>{const r=canvas.getBoundingClientRect(),x=((e.clientX-r.left)*canvas.width/r.width-ox)/scale,z=((e.clientY-r.top)*canvas.height/r.height-oz)/scale;if(atlas.boundary.some(r=>inside({x,z},r.map(v=>({x:v[0],z:v[1]})))))void visit({x,z},atlas.districts.find(d=>inside({x,z},d.ring.map(v=>({x:v[0],z:v[1]}))))?.name||'Seoul');};
 document.getElementById('atlas-close')!.onclick=()=>dialog.close();return ()=>{status.textContent=t('Choose a district or click the map to travel to its nearest mapped road.');dialog.showModal();};
}

/** Choose an unobstructed position using full-resolution loaded road geometry. */
export function safeRoadSpawn(roads:Road[],p:Point & {roadId?:number},obs:Obstacle[],valid:(p:Point)=>boolean):Arrival{
 const candidates:(Arrival & {distance:number})[]=[];
 for(const road of roads){
  if(['footway','path','cycleway','pedestrian','steps','bridleway'].includes(road.kind))continue;
  const lanes=Math.max(1,road.lanes??Math.round(road.width/3.3)),laneWidth=road.width/lanes;
  // Try lane centres only. A map click on a two-way centreline should put the
  // driver to the right of opposing traffic, facing along the selected way.
  const offsets=Array.from({length:road.oneway?lanes:Math.max(1,Math.floor(lanes/2))},
   (_,i)=>road.width/2-(i+.5)*laneWidth);
  for(let i=1;i<road.points.length;i++){
   const a=road.points[i-1],b=road.points[i],dx=b[0]-a[0],dz=b[1]-a[1],length=Math.hypot(dx,dz);
   if(length<4)continue;
   const t=Math.max(.1,Math.min(.9,((p.x-a[0])*dx+(p.z-a[1])*dz)/(length*length)));
   for(const right of offsets){
    const x=a[0]+dx*t-dz/length*right,z=a[1]+dz*t+dx/length*right;
    candidates.push({x,z,roadId:road.id,deckLayer:road.bridge?(road.layer??0):undefined,yaw:Math.atan2(dx,-dz),distance:Math.hypot(x-p.x,z-p.z)});
   }
  }
 }
 // The overview polyline is simplified. Retain the selected road locally
 // when a closer lane belongs to a different level of the interchange.
 const preferred=(q:Arrival & {distance:number})=>q.roadId===p.roadId&&q.distance<35?1:0;
 candidates.sort((a,b)=>preferred(b)-preferred(a)||a.distance-b.distance);
 for(const q of candidates.slice(0,150))if(valid(q)&&!blocked(q,1.7,obs))return q;
 throw Error('No unobstructed road nearby. Select another map point.');
}
