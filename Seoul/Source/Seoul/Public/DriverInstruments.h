#pragma once
#include <cmath>
#include <algorithm>
namespace MotorSeat {
inline int gear(double speed){
 return speed<-.05?-1:speed<.05?0:speed<7?1:speed<13?2:speed<19?3:4;
}
inline double engineHz(double speed,double pedal,double tuning){
 double v=std::abs(speed);
 double ratio=speed<0?7.25:v<7.?7.6:v<13.?4.62:v<19.?3.25:2.43;
 return std::clamp((23.4+ratio*v+std::abs(pedal)*7.)*tuning,17.,155.);
}
struct Head {
 double phase=0,waiting=0,pitch=0,side=0,travel=0,last=0,rpm=702,swish=0;
 bool active=false;
 void update(double dt,double v,double turn,double rain,double pedal,double tune,bool manual){
  dt=std::clamp(dt,0.,.12);
  double f=1.-std::exp(-dt*6.);
  double accel=dt>0?(v-last)/dt:0.;
  pitch+=(std::clamp(accel*.115,-1.2,.85)-pitch)*f;
  side+=(std::clamp(turn*v*v*.00175,-.023,.023)-side)*f;
  rpm+=(engineHz(v,pedal,tune)*30.-rpm)*f;
  travel+=dt*std::abs(v);last=v;
  waiting-=dt;
  if(manual||(rain>0&&waiting<=0))active=true;
  if(active){
   phase+=dt*(.74+.46*rain);
   if(phase>=1){active=false;phase=0.;waiting=rain>0?2.*std::pow(1.-rain,3.):0;}
  }
  swish=std::abs(std::sin(phase*6.283185307179586));
 }
 double blade()const{return 39.*(1.-std::cos(phase*6.283185307179586));}
 double bounce()const{return std::min(std::abs(last)*.00039,.004)*(std::sin(travel*1.79)+.55*std::sin(travel*3.58));}
};
}
