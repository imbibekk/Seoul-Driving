#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// All distances are in metres. The weather record and sampled road elevations
// are observations. These vehicle coefficients are gameplay tuning, not
// measurements of a particular tyre, driver, vehicle or Korean road surface.
namespace SeoulDynamics {
struct Contact {
 double wet=0.,snow=0.,grade=0.;
 double grip() const {
  return std::clamp(1.-.23*wet-.33*snow,.44,1.);
 }
 double gravity() const {
  return 9.80665*grade/std::sqrt(1.+grade*grade);
 }
 double braking() const {return std::max(3.4,10.8*grip()+gravity());}
 double caution() const {return 1.-.14*wet-.22*snow;}
 // Use the signed distance in the car's own frame. In reverse the same hill
 // still pitches the bonnet up. Filter in distance, not frames. Ignore level
 // jumps (teleport, bridge change) and do not sample another deck by probing
 // terrain below the road. Hold the previous grade while the car is stopped.
 void observe(double run,double rise){
  if(std::abs(run)<.004)return;
  if(std::abs(run)>6.||std::abs(rise)>std::abs(run)*.32+.04){grade=0.;return;}
  const double u=1.-std::exp(-std::abs(run)/3.4);
  grade+=u*(std::clamp(rise/run,-.18,.18)-grade);
 }
 // Normalised finite grip budget for combined braking, cornering and
 // acceleration. Steering response is preserved when creeping or parking.
 double lateral(double limit,double requested,double speed)const{
  const double load=std::clamp(std::abs(requested)/(11.8*grip()),0.,.94);
  const double fast=std::clamp((std::abs(speed)-4.)/9.,0.,1.);
  return limit*grip()*(1.-fast*(1.-std::sqrt(1.-load*load))*.70);
 }
 double advance(double speed,double drive,bool brake,double dt)const{
  const bool opposing=drive*speed<0.;
  const double cap=10.8*grip();
  const double force=brake?0.:std::clamp(drive*(opposing?7.4:4.7),-cap,cap);
  const double drag=brake?cap:drive==0.?1.3:.28+.12*wet+.25*snow;
  // Hill hold prevents rolling through a junction after a complete stop.
  if((brake||drive==0.)&&std::abs(speed)<.001)return 0.;
  const double next=speed+dt*(force-.004*speed*std::abs(speed)-gravity());
  if((brake||opposing||drive==0.)&&speed*next<0.)return 0.;
  if(drive!=0.&&std::abs(speed)<.001&&next*drive<0.)return 0.;
  const double v=std::copysign(std::max(0.,std::abs(next)-drag*dt),next);
  return std::clamp(v,-6.2,24.);
 }
};

// Queue release is tied to a witnessed stop at a governed approach, not
// every vehicle spawning on a green light. An explicit hold always wins.
struct Response {
 double release=0.,acceleration=0.;
 bool stopped=false;
 bool pause(bool signal,double speed,double dt,uint32_t serial){
  if(signal&&speed<.32){
   stopped=true;release=0.;return false;
  }
  if(stopped&&!signal){
   stopped=false;
   release=.37+.046*((serial*2654435761u)>>28);
  }
  if(release<=0.)return false;
  release=std::max(0.,release-dt);
  return true;
 }
 double next(double speed,double goal,double gap,double dt,const Contact& tyres){
  if(dt<=0.)return speed;
  const double grip=tyres.grip();
  const double accel=2.32*grip;
  const double decel=6.8*grip;
  const double target=std::clamp((goal-speed)/dt,-decel,accel);
  // Let acceleration build through take-off. A close obstacle or a new
  // stop phase must never have to wait for a comfort ramp.
  if(speed<.01)acceleration=std::max(0.,acceleration);
  acceleration=std::clamp(target,acceleration-8.2*dt,acceleration+4.4*dt);
  if(target<0.&&(gap<speed*speed/(6.2*grip)+speed*.8+1.2||goal<.2))acceleration=target;
  double out=std::max(0.,speed+acceleration*dt);
  if(goal>=speed)out=std::clamp(out,speed,goal);
  else out=std::clamp(out,goal,speed);
  acceleration=(out-speed)/dt;
  return out;
 }
};
struct ViewMotion {
 double pitch=0.,roll=0.,lean=0.,yaw=0.,jounce=0.,dPitch=0.,dRoll=0.,dLean=0.,dYaw=0.,dJounce=0.;
 // Analytic critically damped spring, stable even at a streaming hitch.
 static void settle(double& value,double& rate,double target,double omega,double dt){
  const double error=value-target,impulse=rate+omega*error,decay=std::exp(-omega*dt);
  value=target+(error+impulse*dt)*decay;
  rate=(rate-impulse*omega*dt)*decay;
 }
 void advance(double dt,double speed,double acceleration,double yawPerSec,double grade,double bounce){
  dt=std::clamp(dt,0.,.15);
  const double bend=std::clamp(speed*yawPerSec,-8.,8.);
  settle(pitch,dPitch,std::clamp(acceleration*.097,-1.12,.68)+grade*12.,10.,dt);
  settle(roll,dRoll,std::clamp(-bend*.142,-1.08,1.08),9.,dt);
  settle(lean,dLean,-bend*.004,11.,dt);
  settle(yaw,dYaw,std::clamp(yawPerSec*4.25,-4.3,4.3),7.,dt);
  settle(jounce,dJounce,std::clamp(bounce,-.034,.034),17.,dt);
 }
};
}
