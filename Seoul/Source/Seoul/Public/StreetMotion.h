#pragma once
#include <algorithm>
#include <cmath>
namespace Hongdae {
struct Input { double drive=0,turn=0; bool brake=false,run=false; };
struct Motion {
 double x=-51,y=-6,heading=0,speed=0,steer=0;
 bool walking=false,metropolitan=false;
 double wheelbase=2.86,steerRate=7.,lateralLimit=8.3;
 void lookOnFoot(double pixels){
  if(walking)heading=std::remainder(heading+pixels*(.16*3.141592653589793/180.),6.283185307179586);
 }
 template <class Allow> void Step(double elapsed,Input keys,Allow allowed)
 {
  elapsed=std::clamp(elapsed,0.,.15);
  while(elapsed>1.e-7) {
   const double dt=std::min(1./90.,elapsed);elapsed-=dt;
   const double priorHeading=heading;
   if(walking){
    heading+=keys.turn*dt*2.45;
    speed=keys.drive*(keys.run?5.2:1.94);
   }else{
    const double a=keys.drive*(keys.drive*speed<0?7.4:4.7);
    speed+=dt*(a-.004*speed*std::abs(speed));
    const double drag=keys.brake?10.8:keys.drive==0?1.3:.28;
    speed=std::copysign(std::max(0.,std::abs(speed)-drag*dt),speed);
    speed=std::clamp(speed,-6.2,24.);
    steer+=(keys.turn-steer)*(1-std::exp(-dt*steerRate));
    const double limit=std::min(.52,std::atan(wheelbase*lateralLimit/std::max(1.,speed*speed)));
    heading+=dt*speed*std::tan(steer*limit)/wheelbase;
   }
   double X=x+dt*speed*std::cos(heading),Y=y+dt*speed*std::sin(heading);
   if((!metropolitan&&(X<-345||Y<-243||X>330||Y>400))||!allowed(X,Y)){
    // Reject the entire car pose. Preserve wheel steering at rest so the
    // driver can unwind it and reverse. Walkers can still turn in place.
    if(!walking){heading=priorHeading;if(keys.turn==0.)steer=0.;}
    speed=0;
   }
   else{x=X;y=Y;}
  }
 }
};
}
