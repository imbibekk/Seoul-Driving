import {fieldLights} from './field-light';
import type {Vehicle, Input} from './simulation';
import type {Circle} from './traffic';
export type Trip={from:string;to:string;hash:string;length:number;points:number[][];lights:number[][];turns:number[][];/** Lights that follow a signal drawn in the scene. */shown?:Map<number[],()=>boolean>};
const clamp=(x:number,min:number,max:number)=>Math.min(max,Math.max(min,x));
export class Pilot{
 route?:Trip;
 auto=false; index=0; metres=0; offset=0; seconds=0; impacts=0; takeovers=0; limit=0; cue=''; arrived=false; peakError=0; travel=0;
 /** Seconds spent waiting for others to pass. After a while they let this car in. */
 patience=0;private contact=false;private pause=0;private nudges=0;/** Metres still to back up. */private back=0;private backTime=0;
 begin(route?:Trip,auto=false){Object.assign(this,new Pilot());this.route=route;this.auto=auto&&!!route;}
 /** Recorded height of the road here while the car is on its route. */
 level():number|undefined{return this.route&&!this.arrived&&this.offset<4?this.route.points[this.index]?.[4]:undefined;}
 manual(){if(this.auto)this.takeovers++;this.auto=false;}
 result(){return {hash:this.route?.hash,from:this.route?.from,to:this.route?.to,auto:this.auto,arrived:this.arrived,progress:this.metres,length:this.route?.length,elapsed:this.seconds,distance:this.travel,offset:this.offset,maxOffset:this.peakError,impacts:this.impacts,takeovers:this.takeovers,limit:this.limit,cue:this.cue};}
 /** The lane this car needs next: its stopping distance and a little more. Off a trip, straight ahead. */
 claim(v:Vehicle){const speed=Math.abs(v.speed),need=Math.max(5+speed*1.1+speed*speed/7,this.patience>5?18:0),out:{x:number;z:number}[]=[];if(speed<.3&&!this.auto)return out;
  if(this.route&&!this.arrived&&this.offset<3){const a=this.route.points;let last=-9;for(let i=this.index;i<a.length&&a[i][2]-this.metres<need;i++)if(a[i][2]-last>1.8){last=a[i][2];out.push({x:a[i][0],z:a[i][1]});}}
  else for(let d=2;d<need;d+=2)out.push({x:v.x+Math.sin(v.yaw)*d*Math.sign(v.speed),z:v.z-Math.cos(v.yaw)*d*Math.sign(v.speed)});
  return out;}
 /** `speed` is how fast the car was going. After a nudge the pilot stops, waits and drives on; a real collision, or a contact that will not clear, hands the wheel over. */
 record(hit:boolean,d:number,speed=Infinity){
  if(!this.route||this.arrived)return;
  this.travel+=d;if(hit&&!this.contact)this.impacts++;this.contact=hit;
  if(hit&&this.auto){if(speed>7||this.nudges>8){this.manual();this.cue='Blocked · steer around';}else if(this.pause<=0){this.pause=2.5;this.nudges++;this.patience=Math.max(this.patience,this.nudges>1?20:6);}}
  if(d>.05)this.nudges=0;
 }
 input(v:Vehicle,player:Input,dt:number,obstacles:Circle[],clock:number):Input{
  const r=this.route;if(!r||this.arrived)return player;
  if(player.throttle||player.steer||player.brake)this.manual();
  this.seconds+=dt;this.patience=Math.abs(v.speed)<.3&&this.cue==='Traffic ahead'?this.patience+dt:Math.abs(v.speed)>3||this.cue==='Red signal'?0:this.patience;
  const a=r.points,last=a.length-1;
  let best=Infinity,idx=this.index;
  const search=(lo:number,hi:number)=>{
   for(let i=lo;i<=hi;i++){const q=a[i],d=(v.x-q[0])**2+(v.z-q[1])**2;
    if(d<best){best=d;idx=i;}}
  };
  search(Math.max(0,idx-16),Math.min(last,idx+28));
  if(best>30*30&&!this.auto)search(0,last);
  this.index=idx;this.metres=a[idx][2];this.offset=Math.sqrt(best);this.peakError=Math.max(this.peakError,this.offset);
  const remaining=r.length-this.metres, speed=Math.abs(v.speed);
  this.limit=a[idx][3];this.cue='Continue';
  if(remaining<5&&this.offset<5&&speed<.45){this.arrived=true;this.auto=false;this.cue='Arrived';return {...player,brake:true};}
  if(this.offset>10){this.manual();this.cue='Return to route';return player;}
  const turn=r.turns.find(q=>q[0]>this.metres+1);
  if(turn&&turn[0]-this.metres<400)this.cue=(turn[1]<0?'Left':'Right')+' in '+Math.round(turn[0]-this.metres)+' m';
  let goal=Math.min(16,this.limit,Math.sqrt(Math.max(0,5*(remaining-1.5))));
  let j=idx;
  const look=4+speed*.43;
  while(j<last&&a[j][2]-this.metres<look)j++;
  // Preview local curvature and lower limits, reserving room to decelerate.
  for(let i=idx;i<last&&a[i][2]-this.metres<65;i+=2){
   const l=a[Math.max(0,i-3)],m=a[i],h=a[Math.min(last,i+3)];
   const ax=m[0]-l[0],az=m[1]-l[1],bx=h[0]-m[0],bz=h[1]-m[1];
   const curvature=2*Math.abs(ax*bz-az*bx)/Math.max(.01,Math.hypot(ax,az)*Math.hypot(bx,bz)*Math.hypot(ax+bx,az+bz));
   goal=Math.min(goal,Math.sqrt(Math.min(m[3]**2,3/Math.max(.001,curvature))+5*Math.max(0,m[2]-this.metres-4)));
  }
  const signal=r.lights.find(q=>q[0]>=this.metres-1);
  const observed=fieldLights.ahead(a,idx);
  if(observed&&observed.phase!=='green'){
   goal=Math.min(goal,Math.sqrt(6*Math.max(0,observed.distance-this.metres-3)));this.cue='C-ITS signal';
  }
  if(signal&&signal[0]-this.metres<60&&(!observed||Math.abs(signal[0]-observed.distance)>18)){
   const phase=(clock+signal[1])%70,green=r.shown?.get(signal)?.()??(signal[2]===0?phase<31:phase>=35&&phase<66);
   if(!green){goal=Math.min(goal,Math.sqrt(6*Math.max(0,signal[0]-this.metres-3)));this.cue='Red signal';}
  }
  // Whatever stands on the lane ahead, round bends too: the car's hull is 2.4 m wide and follows the route.
  // After a long wait it creeps past whoever stands beside the lane, with less room to spare.
  const beforeTraffic=goal;
  const room=this.patience>30?1.05:1.4;if(room<1.4)goal=Math.min(goal,2);
  for(const c of obstacles){
   if(Math.hypot(c.x-v.x,c.z-v.z)>46)continue;
   for(let i=idx+1;i<last&&a[i][2]-this.metres<42;i++){
    const reach=a[i][2]-this.metres;if(reach<1.6||Math.hypot(a[i][0]-c.x,a[i][1]-c.z)>c.radius+room)continue;
    const safe=Math.sqrt(7*Math.max(0,reach-3.6));if(safe<goal){goal=safe;this.cue='Traffic ahead';}break;
   }
  }
  // The front corners sweep across the inside of a turn before the centre reaches
  // the next route sample. Even on the line, check the immediate stopping path.
  const stopping=4+speed*.22+speed*speed/17;
  for(const c of obstacles){
   const dx=c.x-v.x,dz=c.z-v.z,along=dx*Math.sin(v.yaw)-dz*Math.cos(v.yaw);
   if(along<=0||along>(this.offset>1.2?42:stopping)||Math.abs(dx*Math.cos(v.yaw)+dz*Math.sin(v.yaw))>c.radius+(speed>2?1.24:1.05))continue;
   const safe=Math.sqrt(7*Math.max(0,along-c.radius-4));
   if(safe<goal){goal=safe;this.cue='Traffic ahead';}
  }
  if(!this.auto)return player;
  if(this.pause>0){this.pause-=dt;this.cue='Traffic ahead';return {throttle:0,steer:0,brake:true};}
  // Nose to flank with a car that is waiting for this one: back up along the lane just driven, wait, and let it go first.
  const beside=(c:Circle,from:number,to:number)=>{const dx=c.x-v.x,dz=c.z-v.z,f=dx*Math.sin(v.yaw)-dz*Math.cos(v.yaw);
   return Math.hypot(f-clamp(f,from,to),dx*Math.cos(v.yaw)+dz*Math.sin(v.yaw))-c.radius;};
  const forwardOf=(c:Circle)=>(c.x-v.x)*Math.sin(v.yaw)-(c.z-v.z)*Math.cos(v.yaw);
  const clearBehind=obstacles.every(c=>forwardOf(c)>-.5||beside(c,-3.6,0)>1.25);
  if(this.back<=0&&this.patience>45&&this.offset<3&&this.metres>8&&beforeTraffic>1.5&&goal<.15&&speed<.1&&clearBehind&&
     obstacles.some(c=>forwardOf(c)>-.5&&beside(c,-1.6,1.6)<1.9)){this.back=3.2;this.backTime=8;}
  if(this.back>0){
   this.back-=speed*dt;this.backTime-=dt;this.cue='Backing up';
   if(this.back<=0||this.backTime<=0||!clearBehind){this.back=0;this.pause=6;this.patience=10;return {throttle:0,steer:0,brake:true};}
   return {steer:0,throttle:speed<1?-.4:0,brake:false};
  }
  // A turn can put the planned centreline across a neighbouring queue
  // while the lane straight ahead remains clear. After a full signal cycle
  // inch straight past it, checking the whole swept width every frame.
  if(this.patience>90&&this.offset<1.85&&beforeTraffic>1.5&&goal<.15&&speed<1.5&&
     obstacles.every(c=>{
      const dx=c.x-v.x,dz=c.z-v.z,f=dx*Math.sin(v.yaw)-dz*Math.cos(v.yaw);
      return Math.hypot(f-clamp(f,-1.6,4.6),dx*Math.cos(v.yaw)+dz*Math.sin(v.yaw))>c.radius+1.14;
     }))return {steer:0,throttle:clamp((1-speed)*.6,0,.3),brake:speed>1.1};
  const dx=a[j][0]-v.x,dz=a[j][1]-v.z,angle=Math.atan2(dx,-dz)-v.yaw;
  const wheel=Math.atan2(5.7*Math.sin(angle),Math.max(.5,Math.hypot(dx,dz)));
  const maxAngle=Math.min(.52,Math.atan(5.5*2.85/Math.max(1,speed*speed)));
  return {steer:clamp(wheel/maxAngle,-1,1),throttle:clamp((goal-speed)*.9,0,1),brake:goal<.15||speed>goal+.5};
 }
}
