import type {Vehicle, Input} from './simulation';
import type {Circle} from './traffic';
export type Trip={from:string;to:string;hash:string;length:number;points:number[][];lights:number[][];turns:number[][]};
const clamp=(x:number,min:number,max:number)=>Math.min(max,Math.max(min,x));
export class Pilot{
 route?:Trip;
 auto=false; index=0; metres=0; offset=0; seconds=0; impacts=0; takeovers=0; limit=0; cue=''; arrived=false; peakError=0; travel=0;
 private contact=false;
 begin(route?:Trip,auto=false){Object.assign(this,new Pilot());this.route=route;this.auto=auto&&!!route;}
 manual(){if(this.auto)this.takeovers++;this.auto=false;}
 result(){return {hash:this.route?.hash,from:this.route?.from,to:this.route?.to,auto:this.auto,arrived:this.arrived,progress:this.metres,length:this.route?.length,elapsed:this.seconds,distance:this.travel,offset:this.offset,maxOffset:this.peakError,impacts:this.impacts,takeovers:this.takeovers,limit:this.limit,cue:this.cue};}
 record(hit:boolean,d:number){
  if(!this.route||this.arrived)return;
  this.travel+=d;if(hit&&!this.contact)this.impacts++;this.contact=hit;
  if(hit&&this.auto){this.manual();this.cue='Blocked · steer around';}
 }
 input(v:Vehicle,player:Input,dt:number,obstacles:Circle[],clock:number):Input{
  const r=this.route;if(!r||this.arrived)return player;
  if(player.throttle||player.steer||player.brake)this.manual();
  this.seconds+=dt;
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
  if(signal&&signal[0]-this.metres<60){
   const phase=(clock+signal[1])%70,green=signal[2]===0?phase<31:phase>=35&&phase<66;
   if(!green){goal=Math.min(goal,Math.sqrt(6*Math.max(0,signal[0]-this.metres-3)));this.cue='Red signal';}
  }
  for(const c of obstacles){
   const dx=c.x-v.x,dz=c.z-v.z,along=dx*Math.sin(v.yaw)-dz*Math.cos(v.yaw);
   if(along<=0||along>42||Math.abs(dx*Math.cos(v.yaw)+dz*Math.sin(v.yaw))>c.radius+1.05)continue;
   const safe=Math.sqrt(7*Math.max(0,along-c.radius-4));
   if(safe<goal){goal=safe;this.cue='Traffic ahead';}
  }
  if(!this.auto)return player;
  const dx=a[j][0]-v.x,dz=a[j][1]-v.z,angle=Math.atan2(dx,-dz)-v.yaw;
  const wheel=Math.atan2(5.7*Math.sin(angle),Math.max(.5,Math.hypot(dx,dz)));
  const maxAngle=Math.min(.52,Math.atan(5.5*2.85/Math.max(1,speed*speed)));
  return {steer:clamp(wheel/maxAngle,-1,1),throttle:clamp((goal-speed)*.9,0,1),brake:goal<.15||speed>goal+.5};
 }
}
