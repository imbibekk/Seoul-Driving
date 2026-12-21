// The manufacturer's 65 mm figure refers to the entrance. The position of
// the opposite-side pivot, response times and driving gains are approximations.
export const busEntranceDrop = .065;
const riseTime = 1;
const bound = (x:number, limit:number) => Math.max(-limit,Math.min(limit,x));
function smooth(t:number) {
 const u=Math.max(0,Math.min(1,t));
 return u*u*(3-2*u);
}

export function busStopPose(dwell:number,total:number) {
 const remaining=total-dwell;
 const leveling=total>=9?riseTime:0;
 return {
  door:Math.max(0,Math.min(1,dwell/.85,(remaining-leveling)/.95)),
  kneel:leveling?smooth(dwell/.9)*smooth(remaining/riseTime):0
 };
}

class DampedAngle {
 value=0;
 private rate=0;
 // Analytic critical damping at a constant target over this simulation step.
 step(target:number,frequency:number,dt:number) {
  const offset=this.value-target,velocity=this.rate+frequency*offset;
  const decay=Math.exp(-frequency*dt);
  this.value=target+(offset+velocity*dt)*decay;
  this.rate=(this.rate-frequency*velocity*dt)*decay;
 }
}

export class BusSuspension {
 readonly pitch=new DampedAngle();
 readonly roll=new DampedAngle();
 step(dt:number,previousSpeed:number,speed:number,previousYaw:number,yaw:number) {
  if(dt<=0)return;
  const delta=yaw-previousYaw,turn=Math.atan2(Math.sin(delta),Math.cos(delta));
  const acceleration=(speed-previousSpeed)/dt;
  const lateral=(previousSpeed+speed)*.5*turn/dt;
  this.pitch.step(bound(acceleration*.005,.023),7,dt);
  this.roll.step(bound(lateral*.009,.04),5.6,dt);
 }
}
