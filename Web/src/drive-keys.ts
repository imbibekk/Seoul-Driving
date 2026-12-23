const driving=new Set(['KeyW','KeyS','KeyA','KeyD','ArrowUp','ArrowDown','ArrowLeft','ArrowRight','Space']);

/** A down/up pair can arrive between physics steps, especially on touch screens. */
export class DriveKeys extends Set<string>{
 private brakeTap=false;
 press(code:string,takeOver?:()=>void){
  this.add(code);
  if(!takeOver||!driving.has(code))return;
  takeOver();
  if(code==='Space'||code==='KeyS'||code==='ArrowDown')this.brakeTap=true;
 }
 brake(){
  const tap=this.brakeTap;
  this.brakeTap=false;
  // A held reverse key still uses normal throttle and opposing-direction braking.
  return this.has('Space')||tap&&!(this.has('KeyS')||this.has('ArrowDown'));
 }
 override clear(){super.clear();this.brakeTap=false;}
}
