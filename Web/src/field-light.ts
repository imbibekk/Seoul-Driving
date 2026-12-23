import type {Site} from './municipal';
import type {MappedStop} from './mapped-signals';
export type Phase='green'|'amber'|'red';
export type Packet={id:number;stamp:number;states:[number,number,number][]};
type Binding={site:Site;directions:Map<number,number>;stops:MappedStop[]};
export function sector(dx:number,dz:number){
 const degrees=(Math.atan2(dx,-dz)*180/Math.PI+360)%180;
 return degrees<27.5||degrees>=152.5?0:degrees<62.5?1:degrees<117.5?2:3;
}
export class FieldLights {
 private groups=new Map<number,Binding>();
 private pending:MappedStop[]=[];
 private sites:Site[]=[];
 live?:Packet;
 configure(sites:Site[]){this.sites=sites;this.attach(this.pending);}
 attach(stops:MappedStop[]){
  this.pending=stops;this.groups.clear();
  if(!this.sites.length)return;
  const groups=new Map<number,MappedStop[]>();
  for(const s of stops){const list=groups.get(s.id)??[];list.push(s);groups.set(s.id,list);}
  const nearby=new Set<Site>();
  if(stops.length)for(const site of this.sites)if(Math.hypot(stops[0].x-site[3],stops[0].z-site[4])<1400)nearby.add(site);
  for(const [id,rows] of groups){
   // Web map junction numbers and C-ITS IDs are independent. Reject a
   // close second candidate and any controller with contradictory headings.
   const x=rows.reduce((v,s)=>v+s.x,0)/rows.length,z=rows.reduce((v,s)=>v+s.z,0)/rows.length;
   const close=[...nearby].map(site=>({site,d:Math.hypot(site[3]-x,site[4]-z)})).filter(q=>q.d<42).sort((a,b)=>a.d-b.d);
   if(!close.length||close[0].d>32||close[1]&&close[1].d-close[0].d<10)continue;
   const site=close[0].site,directions=new Map<number,number>();
   for(const axis of [0,1]){
    const approaches=rows.filter(r=>r.axis===axis);
    const dirs=new Set(approaches.map(r=>sector(r.dx,r.dz)));
    const [d]=dirs;
    if(dirs.size===1&&(site[5]===d||site[6]===d)&&approaches.every(s=>Math.hypot(s.x-site[3],s.z-site[4])<55))directions.set(axis,d);
   }
   if(directions.size&&new Set(directions.values()).size===directions.size)this.groups.set(id,{site,directions,stops:rows});
  }
 }
 nearby(x:number,z:number){
  let best:Site|undefined,d=270;
  for(const {site} of this.groups.values()){
   const gap=Math.hypot(x-site[3],z-site[4]);if(gap<d){best=site;d=gap;}
  }
  return best;
 }
 set(packet:Packet,now=Date.now()){
  if(!Number.isFinite(packet.stamp)||packet.stamp>now+1000||packet.stamp<now-12000)return;
  if(this.live?.id===packet.id&&packet.stamp<this.live.stamp)return;
  const states=packet.states.filter(([axis,phase,end])=>Number.isInteger(axis)&&axis>=0&&axis<=3&&
    [0,1,2].includes(phase)&&end>now&&end<=packet.stamp+240000);
  if(!states.length||states.filter(q=>q[1]>0).length>1||new Set(states.map(q=>q[0])).size!==states.length)return;
  this.live={...packet,states};
 }
 reading(now=Date.now()){
  const p=this.live;
  return p&&now>=p.stamp-1000&&now-p.stamp<12000&&p.states.some(q=>q[2]>now)?p:undefined;
 }
 aspect(id:number,axis:number,now=Date.now()):Phase|undefined{
  if(!this.live)return;
  const b=this.groups.get(id);if(!b||b.site[0]!==this.live.id)return;
  const packet=this.reading(now);if(!packet)return;
  const d=b.directions.get(axis);
  const q=packet.states.find(r=>r[0]===d&&r[2]>now);
  if(q)return (['red','amber','green'] as const)[q[1]];
  // A valid through movement rules out a conflicting simulated green.
  if(packet.states.some(r=>r[1]>0&&r[2]>now))return 'red';
 }
 // Return a calibrated stop on the remaining route, never on a nearby parallel street.
 ahead(points:number[][],i:number){
  if(!this.live||!this.reading())return;
  let nearest:{distance:number;phase:Phase}|undefined;
  for(const [id,b] of this.groups)if(b.site[0]===this.live.id)for(const s of b.stops){
   const phase=this.aspect(id,s.axis);if(!phase)continue;
   for(let j=i+1;j<points.length&&points[j][2]-points[i][2]<65;j++){
    const a=points[j-1],p=points[j],dx=p[0]-a[0],dz=p[1]-a[1],len=Math.hypot(dx,dz);
    if(!len||(dx*s.dx+dz*s.dz)/len<.91||Math.hypot(s.x-p[0],s.z-p[1])>4)continue;
    const distance=p[2]+(s.x-p[0])*s.dx+(s.z-p[1])*s.dz-s.setback;
    if(distance>=points[i][2]-1&&(!nearest||distance<nearest.distance))nearest={distance,phase};
    break;
   }
  }
  return nearest;
 }
}
export const fieldLights=new FieldLights();
