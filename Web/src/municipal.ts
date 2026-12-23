import timetable from '../pipeline/bus-hours.json';
import type {Point} from './simulation';
type Edge=[number,number,number,number,number,number];
export type Site=[number,string,number,number,number,number,number];
export type Zone=[number,string,string,number,number];
export type Stop=[number,string,number,number,number,number];
export type Service=[number,string,[number,number,number][]];
export type Trace=[number,number,number[]];
export type BusData={lines:Service[];stops:Stop[]};
export type FieldData={edges:Edge[];speeds:string;ids:number[];volumes:[number,number,string][];zones:Zone[];sites:Site[];districts:string[];coverage:number[]};
type Window=[number,number,number];
const hours=timetable.routes as unknown as Record<number,[string,Window,Window,Window]>;
export const timetableDate=timetable.asOf;
export function kst(now:number){
 const t=new Date(now+9*3600000),day=t.getUTCDay(),hour=t.getUTCHours();
 return {slot:t.getUTCMonth()*48+Number(day===0||day===6)*24+hour,day,minute:hour*60+t.getUTCMinutes()};
}
export function serviceWindow(id:number,now:number){
 const row=hours[id];if(!row)return;
 const {day,minute}=kst(now);
 const windowFor=(d:number)=>row[d===0?3:d===6?2:1] as Window;
 // A late departure belongs to the previous operating day until midnight rollover.
 const previous=windowFor((day+6)%7),today=windowFor(day);
 for(const [w,m] of [[previous,minute+1440],[today,minute]] as const){
  const [a,b,gap]=w;
  if(a<0||b<0||a===b)continue;
  if(m>=a&&m<=(b<a?1440+b:b))return {type:row[0],start:a,end:b,gap,running:true};
 }
 const [start,end,gap]=today;
 return {type:row[0],start,end,gap,running:false};
}
const bytes=(s:string)=>Uint8Array.from(atob(s),ch=>ch.charCodeAt(0));
const cell=(x:number,z:number)=>Math.floor(x/80)*10000+Math.floor(z/80);
function push<T>(map:Map<number,T[]>,key:number,t:T){let l=map.get(key);if(!l)map.set(key,l=[]);l.push(t)}
type Boarding={id:number;number:string;type:number;stop:Stop;dx:number;dz:number;gap:number;seq:number};
export class Municipal {
 readonly speeds:Uint8Array;
 readonly volumes:{x:number;z:number;ratio:Uint8Array}[];
 readonly links=new Map<number,Edge[]>();readonly grid=new Map<number,Edge[]>();
 readonly departures=new Map<number,Boarding[]>();
 readonly stops=new Map<number,Stop>();readonly services=new Map<number,Service>();
 readonly atStop=new Map<number,Service[]>();
 readonly index=new Map<number,number>();
 readonly current=new Map<number,{kph:number;until:number}>();
 slot=0;now=0;revision=0;
 constructor(readonly data:FieldData,readonly buses:BusData,now:number){
  this.speeds=bytes(data.speeds);
  if(this.speeds.length!==data.ids.length*576)throw Error('Invalid TOPIS profile length');
  data.ids.forEach((id,i)=>this.index.set(id,i));
  this.volumes=data.volumes.map(([x,z,b])=>({x,z,ratio:bytes(b)}));
  for(const e of data.edges){push(this.links,e[0],e);push(this.grid,cell(e[1],e[2]),e);}
  for(const s of buses.stops)this.stops.set(s[0],s);
  for(const line of buses.lines){
   this.services.set(line[0],line);
   for(const id of new Set(line[2].map(q=>q[1])))if(id)push(this.atStop,id,line);
  }
  this.clock(now,true);
 }
 clock(time:number,force=false){
  const prev=this.now;this.now=time;
  for(const [i,v] of this.recentRoads)if(time>=v.until){this.recentRoads.delete(i);this.revision++;}
  for(const [i,v] of this.current)if(time>=v.until){this.current.delete(i);this.revision++;}
  if(!force&&Math.floor(prev/60000)===Math.floor(time/60000))return;
  this.slot=kst(time).slot;this.revision++;this.departures.clear();
  for(const [id,number,visits] of this.buses.lines){
   const w=serviceWindow(id,time);if(!w?.running)continue;
   const type=w.type==='간선'||w.type==='심야'?1:w.type==='광역'?3:2;
   for(let i=0;i<visits.length-1;i++){
    const [seq,sid]=visits[i],s=this.stops.get(sid),next=this.stops.get(visits[i+1][1]);
    if(!s||!next||seq+1!==visits[i+1][0])continue;
    const x=next[2]-s[2],z=next[3]-s[3],d=Math.hypot(x,z);
    if(d>15)push(this.departures,cell(s[2],s[3]),{id,number,type,stop:s,dx:x/d,dz:z/d,gap:w.gap,seq});
   }
  }
 }
 // A measurement with an explicit provider time takes priority over a
 // recent TOPIS popup lookup. Keep the latter separately as a short fallback.
 readonly recentRoads=new Map<number,{kph:number;until:number}>();
 ingestRoad(received:number,rows:number[][]){
  if(!Number.isFinite(received)||received>this.now||this.now-received>=90000)return;
  for(const [id,kph] of rows){
   const i=this.index.get(id);
   if(i===undefined||!(kph>0&&kph<=160)||(this.recentRoads.get(i)?.until??0)>received+90000)continue;
   this.recentRoads.set(i,{kph,until:received+90000});
  }
  this.revision++;
 }
 nearestProfile(p:Point){
  let best=400**2,profile=-1;
  const k=cell(p.x,p.z);
  for(let i=-5;i<=5;i++)for(let j=-5;j<=5;j++){
   const list=this.grid.get(k+i*10000+j);
   if(list)for(const [,x,z,,,index] of list){
    const d=(x-p.x)**2+(z-p.z)**2;
    if(d<best){best=d;profile=index}
   }
  }
  return this.data.ids[profile];
 }
 ingest(stamp:number,rows:number[][]){
  if(!Number.isFinite(stamp)||stamp>this.now||this.now-stamp>=600000)return;
  for(const [id,kph] of rows){
   const i=this.index.get(id);
   if(i===undefined||!(kph>0&&kph<=160)||(this.current.get(i)?.until??0)>stamp+600000)continue;
   this.current.set(i,{kph,until:stamp+600000});
  }
  this.revision++;
 }
 pace(i:number){
  if(i<0)return 0;
  return this.current.get(i)?.kph??this.recentRoads.get(i)?.kph??this.speeds[i*576+this.slot]*.5;
 }
 // Speed observations include junction delays. Preserve acceleration/braking
 // and allow partial speed recovery between stops, capped by driver and road.
 moving(i:number){const k=this.pace(i);return k?Math.max(2.5,k*1.22/3.6):Infinity}
 density(p:Point){
  let weight=0,total=0;
  for(const q of this.volumes){
   const d2=(q.x-p.x)**2+(q.z-p.z)**2;
   const w=1/(d2+300**2)**2;
   total+=w*q.ratio[this.slot]/150;weight+=w;
  }
  return weight?Math.min(1,.47+.62*total/weight):1;
 }
 match(x:number,z:number,dx:number,dz:number,way?:number){
  let best=-1,score=Infinity;
  const check=(edges:Edge[]|undefined)=>{
   if(!edges)return;
   for(const [,px,pz,u,v,i] of edges){
    const dot=(dx*u+dz*v)*.01;
    if(dot<.921)continue;
    const across=Math.abs((x-px)*dz-(z-pz)*dx),distance=Math.hypot(x-px,z-pz);
    if(across>(way===undefined?8:12)||distance>(way===undefined?32:58))continue;
    const cost=distance+across+30*(1-dot);
    if(cost<score){best=i;score=cost;}
   }
  };
  if(way!==undefined)check(this.links.get(way));
  else {const k=cell(x,z);for(let i=-1;i<=1;i++)for(let j=-1;j<=1;j++)check(this.grid.get(k+i*10000+j));}
  return best;
 }
 // Only board at a registered stop on the correct side in the onward direction.
 boarding(pts:number[][],cum:number[],offset:number){
  let found:(Boarding&{s:number})|undefined,best=15;
  for(let i=1;i<pts.length;i++){
   const a=pts[i-1],b=pts[i],len=cum[i]-cum[i-1];if(len<1)continue;
   const u=(b[0]-a[0])/len,v=(b[1]-a[1])/len;
   for(let d=0;d<len;d+=55){
    const k=cell(a[0]+d*u,a[1]+d*v);
    for(let ix=-1;ix<=1;ix++)for(let iz=-1;iz<=1;iz++)for(const q of this.departures.get(k+ix*10000+iz)??[]){
     if(u*q.dx+v*q.dz<.77)continue;
     const x=q.stop[2]-a[0],z=q.stop[3]-a[1],t=x*u+z*v,right=x*v-z*u-offset;
     if(t<0||t>len||right< -2||right>11)continue;
     const cost=Math.abs(right-2.5)+Math.min(q.gap,30)/10;
     if(cost<best){best=cost;found={...q,s:cum[i-1]+t};}
    }
   }
  }
  return found;
 }
}
