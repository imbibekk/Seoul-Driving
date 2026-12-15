#pragma once
#include "CityFleet.h"
namespace SeoulMotor {
// Half track and wheelbase in metres. Positive Y is the vehicle's right.
struct Fit {double front,rear,track,radius;};
constexpr Fit hub[]={
 {1.506,-1.294,.774,.344},{1.411,-1.411,.799,.355},{1.241,-1.241,.739,.303},
 {1.409,-1.409,.743,.304},{1.474,-1.315,.785,.354},{1.423,-1.289,.764,.339}};
inline int body(int id){return id>=4?0:id;}
inline int traffic(int i){int a=CityFleet::road(i);return a?a:i%4==0?5:i%3?4:0;}
struct Indicator{
 int mode=0;
 bool armed=false;
 double seconds=0;
 void toggle(int side){mode=mode==side?0:side;seconds=0;armed=false;}
 void update(double dt,double steering){
  if(!mode)return;
  seconds=std::fmod(seconds+dt,.74);
  if(mode==2)return;
  if(mode*steering>.35)armed=true;
  if(armed&&mode*steering<.075)toggle(0);
 }
 int output()const{return seconds<.37?mode:0;}
};
struct Motion{
 double phase[4]{},steering[4]{};
 double pitch=0,roll=0,vp=0,vr=0;
 void advance(int id,double distance,double curvature,double dt,double speed,double prior){
  auto d=hub[id];curvature=std::clamp(curvature,-.224,.224);
  for(int k=0;k<4;k++){
   double along=1.-(k%2?d.track:-d.track)*curvature;
   double across=k<2?(d.front-d.rear)*curvature:0.;
   steering[k]=std::atan2(across,along);
   phase[k]=std::remainder(phase[k]-distance*std::hypot(along,across)/d.radius,6.283185307179586);
  }
  if(dt<=0.)return;
  double a=std::clamp((speed-prior)/dt,-10.8,5.);
  double lateral=std::clamp(speed*speed*curvature,-8.,8.);
  // Two damped modes, integrated independently of frame rate. No weight shift enters the path solver.
  double spring=id==3?8.5:id==1?10.:11.5;
  double targetP=a*(id==3?.00133:.00106),targetR=-lateral*(id==3?.00276:.00193);
  dt=std::min(dt,.15);
  while(dt>1.e-8){
   double t=std::min(dt,1./180.);dt-=t;
   auto tick=[&](double& pos,double& vel,double goal,double w){
    vel+=t*(w*w*(goal-pos)-1.34*w*vel);pos+=vel*t;
   };
   tick(pitch,vp,targetP,spring);tick(roll,vr,targetR,spring*.91);
  }
 }
};
}
