#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace SeoulCycle {
constexpr double radius=.326, axle=1.07, arm=.167, tau=6.283185307179586;
struct Bike{
 double speed=0,steer=0,lean=0,rate=0,crank=0,front=0,rear=0,metres=0;
 bool pedalling=false;
 template<class Test> void move(double dt,bool push,bool brake,double input,double slope,bool wet,Test allow){
  dt=std::clamp(dt,0.,.15);
  pedalling=push&&!brake;
  while(dt>1.e-8){
   double t=std::min(dt,1./100.);dt-=t;
   double traction=wet?2.55:3.35;
   double accel=pedalling?std::min(2.42,5.37/(1.6+speed)):0.;
   accel-=.112+.0144*speed*speed+9.81*std::clamp(slope,-.19,.19);
   if(brake)accel-=wet?3.65:5.17;
   speed=std::clamp(speed+accel*t,0.,10.5);
   double cap=std::min(.645,std::atan(axle*traction/std::max(.01,speed*speed)));
   steer+=(input*cap-steer)*(1.-std::exp(-t*8.));
   double curve=std::tan(steer)/axle;
   double want=std::clamp(std::atan(speed*speed*curve/9.81),-.377,.377);
   rate+=(130.*(want-lean)-17.*rate)*t;lean+=rate*t;
   double distance=speed*t;
   if(!allow(distance,distance*curve)){speed=0;pedalling=false;continue;}
   metres+=distance;rear=std::fmod(rear+distance/radius,tau);
   front=std::fmod(front+distance/(radius*std::cos(steer)),tau);
   if(pedalling)crank=std::fmod(crank+distance/(radius*2.23),tau);
  }
 }
};
struct Bell{
 uint32_t seed=2789;double bell=3.,ratchet=0.,low=0.,click=1.;
 void ring(){bell=0.;}
 void mix(int16_t* dest,int n,const Bike& bike,double near){
  for(int i=0;i<n;i++){
   constexpr double t=1./24000.;
   seed=1664525u*seed+1013904223u;
   double noise=(seed>>8)/8388608.-1.;
   low+=.074*(noise-low);
   ratchet+=bike.speed*t*24./(radius*tau);
   if(ratchet>=1.){ratchet-=1.;click=0.;}
   double sample=low*bike.speed*bike.speed*53.+noise*bike.speed*32.;
   if(!bike.pedalling&&click<.024)sample+=std::exp(-click*410.)*std::sin(click*14500.)*1330.;
   if(bell<1.65){
    double time=bell*tau;
    sample+=std::exp(-bell*4.8)*(4700.*std::sin(1471.*time)+3370.*std::sin(1483.*time)+2110.*std::sin(3029.*time));
    if(bell>.124)sample+=std::exp(-4.8*(bell-.124))*4150.*std::sin(1637.*(time-.124*tau));
   }
   dest[i]=int16_t(std::clamp(dest[i]+sample*near,-32767.,32767.));
   bell+=t;click+=t;
  }
 }
};
}
