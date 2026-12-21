export type Point = {x:number;z:number};
export type Obstacle = {ring:Point[]; minX:number;maxX:number;minZ:number;maxZ:number;height?:number;holes?:Point[][]};
export const ORIGIN = {lat:37.574,lon:126.977};
export function project(lat:number,lon:number):Point {return {x:(lon-ORIGIN.lon)*111320*Math.cos(ORIGIN.lat*Math.PI/180),z:-(lat-ORIGIN.lat)*111320};}
export function inside(p:Point,ring:Point[]) {let c=false;for(let i=0,j=ring.length-1;i<ring.length;j=i++){const a=ring[i],b=ring[j];if((a.z>p.z)!==(b.z>p.z)&&p.x<(b.x-a.x)*(p.z-a.z)/(b.z-a.z)+a.x)c=!c;}return c;}
export function distanceSegment(p:Point,a:Point,b:Point){const dx=b.x-a.x,dz=b.z-a.z,t=Math.max(0,Math.min(1,((p.x-a.x)*dx+(p.z-a.z)*dz)/(dx*dx+dz*dz||1)));return Math.hypot(p.x-a.x-t*dx,p.z-a.z-t*dz);}
export function obstacle(ring:Point[]):Obstacle {return {ring,minX:Math.min(...ring.map(p=>p.x)),maxX:Math.max(...ring.map(p=>p.x)),minZ:Math.min(...ring.map(p=>p.z)),maxZ:Math.max(...ring.map(p=>p.z))};}
export function blocked(p:Point,r:number,obs:Obstacle[]){return obs.some(o=>p.x>=o.minX-r&&p.x<=o.maxX+r&&p.z>=o.minZ-r&&p.z<=o.maxZ+r&&((inside(p,o.ring)&&!o.holes?.some(h=>inside(p,h)))||[o.ring,...(o.holes||[])].some(ring=>ring.some((a,i)=>distanceSegment(p,a,ring[(i+1)%ring.length])<r))));}
export function cameraFraction(target:Point&{y:number},desired:Point&{y:number},obs:Obstacle[]){const dx=desired.x-target.x,dz=desired.z-target.z,dy=desired.y-target.y;const candidates=obs.filter(o=>o.maxX>=Math.min(target.x,desired.x)-2&&o.minX<=Math.max(target.x,desired.x)+2&&o.maxZ>=Math.min(target.z,desired.z)-2&&o.minZ<=Math.max(target.z,desired.z)+2);const steps=Math.ceil(Math.hypot(dx,dy,dz)/1.5);for(let i=1;i<=steps;i++){const t=i/steps,p={x:target.x+dx*t,z:target.z+dz*t};if(candidates.some(o=>(o.height??30)+2>target.y+dy*t&&blocked(p,1.2,[o])))return Math.max(.06,(i-1)/steps);}return 1;}
export type Vehicle={x:number;z:number;yaw:number;speed:number;steering?:number};
export type Input={throttle:number;steer:number;brake:boolean};
export const BOUNDS={minX:-570,maxX:570,minZ:-690,maxZ:690};
export function advance(s:Vehicle,input:Input,dt:number,obs:Obstacle[],dynamicBlocked:(p:Vehicle)=>boolean=()=>false,grip=1):boolean{
 // Fixed internal steps keep handling consistent across callers and sweep both rotation and translation.
 if(!Number.isFinite(dt)||dt<=0)return false;
 const steps=Math.max(1,Math.ceil(dt/(1/120))),h=dt/steps;
 const throttle=Math.max(-1,Math.min(1,input.throttle)),steer=Math.max(-1,Math.min(1,input.steer));
 const opposing=throttle*s.speed<0; // Brake to zero before selecting the opposite direction.
 for(let i=0;i<steps;i++){
  const speed=Math.abs(s.speed),direction=Math.sign(s.speed);
  if(input.brake||opposing)s.speed=direction*Math.max(0,speed-(input.brake?11:8)*grip*h);
  else if(throttle)s.speed+=throttle*grip*(throttle>0?5.8/(1+speed/22):3.2)*h;
  else s.speed=direction*Math.max(0,speed-(.22+.012*speed*speed)*h);
  s.speed=Math.max(-6,Math.min(24,s.speed));
  // Bicycle steering, limited to a comfortable lateral acceleration at road speeds.
  const maxAngle=Math.min(.52,Math.atan(grip*5.5*2.85/Math.max(1,s.speed*s.speed)));
  const target=steer*maxAngle,previousYaw=s.yaw;
  s.steering=(s.steering??0)+(target-(s.steering??0))*(1-Math.exp(-h*7));
  if(s.speed===0)continue;
  const yawRate=Math.max(-1.2,Math.min(1.2,s.speed/2.85*Math.tan(Math.max(-maxAngle,Math.min(maxAngle,s.steering)))));
  s.yaw+=yawRate*h;
  const p={...s,x:s.x+Math.sin(s.yaw)*s.speed*h,z:s.z-Math.cos(s.yaw)*s.speed*h};
  if(p.x<BOUNDS.minX||p.x>BOUNDS.maxX||p.z<BOUNDS.minZ||p.z>BOUNDS.maxZ||blocked(p,1.7,obs)||dynamicBlocked(p)){
   s.yaw=previousYaw;s.speed=0;return true;
  }
  s.x=p.x;s.z=p.z;
 }
 return false;
}
export type MissionPhase='idle'|'pickup'|'deliver'|'complete';
export class Delivery {
 phase:MissionPhase='idle';elapsed=0;
 constructor(public pickup:Point,public destination:Point){}
 start(){this.phase='pickup';this.elapsed=0;}
 tick(dt:number){if(this.phase==='pickup'||this.phase==='deliver')this.elapsed+=dt;}
 interact(p:Point,onFoot:boolean){if(!onFoot)return false;const goal=this.phase==='pickup'?this.pickup:this.destination;if(Math.hypot(p.x-goal.x,p.z-goal.z)>10)return false;if(this.phase==='pickup'){this.phase='deliver';return true;}if(this.phase==='deliver'){this.phase='complete';return true;}return false;}
}
