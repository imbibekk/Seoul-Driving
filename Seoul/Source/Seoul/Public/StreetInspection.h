#pragma once
#include "StreetMotion.h"
namespace Hongdae {
// The standalone review uses the normal movement, collision, camera, traffic
// and objective logic. Only its input and capture timing are scripted.
struct StreetInspection {
 enum class Phase { Warm, StartShot, Drive, Stop, Crossing, Sidewalk, Frame, EndShot, RedWalk, RedFrame, RedShot, Done, Failed };
 Phase phase=Phase::Warm;
 double seconds=0,elapsed=0;
 bool enabled=false,chaseRequested=false,chaseSaved=false;
 int capture=0,step=0;
 static constexpr double route[][2]={{-7.72,9.7},{-7.72,44.5},{-7.03,56.},{-2.86,90.1},{-5.28,99.44}};
 void go(Phase next){seconds=0;phase=next;}
 template<class ExitCar> void input(double dt,Motion& driver,Input& keys,bool received,ExitCar exitCar){
  seconds+=dt;elapsed+=dt;capture=0;keys=Input{};
  if(seconds>30||elapsed>125){go(Phase::Failed);return;}
  switch(phase){
   case Phase::Warm:
    if(seconds>=4){capture=1;go(Phase::StartShot);}
    break;
   case Phase::StartShot:
    if(received)go(Phase::Drive);
    break;
   case Phase::Drive:
    if(driver.x< -19.6){keys.drive=driver.speed<9.5?1.:0.;break;}
    go(Phase::Stop);
    [[fallthrough]];
   case Phase::Stop:
    keys.brake=true;
    if(std::abs(driver.speed)<.01){
     if(driver.x< -20.||driver.x> -11.){go(Phase::Failed);break;}
     exitCar();go(Phase::Crossing);
    }
    break;
   case Phase::Crossing:
   case Phase::Sidewalk:{
    bool crossing=phase==Phase::Crossing;
    const double dx=-10.52-driver.x,dy=(crossing?-1.32:4.81)-driver.y;
    if(!driver.walking){go(Phase::Failed);break;}
    if(std::hypot(dx,dy)<.24)go(crossing?Phase::Sidewalk:Phase::Frame);
    else {driver.heading=std::atan2(dy,dx);keys.drive=1.;}
    break;
   }
   case Phase::Frame:
    driver.heading=std::atan2(3.17-driver.y,.4-driver.x);
    if(seconds>2.){capture=2;go(Phase::EndShot);}
    break;
   case Phase::EndShot:
    if(received)go(Phase::RedWalk);
    break;
   case Phase::RedWalk:{
    if(!chaseRequested&&step==1&&driver.y>=18.){capture=3;chaseRequested=true;}
    else if(chaseRequested&&received)chaseSaved=true;
    const double dx=route[step][0]-driver.x,dy=route[step][1]-driver.y;
    constexpr int count=sizeof(route)/sizeof(route[0]);
    if(std::hypot(dx,dy)<.22){
     if(++step==count)go(Phase::RedFrame);
     else go(Phase::RedWalk);
    }else{
     driver.heading=std::atan2(dy,dx);
     keys.drive=1.;
     keys.run=std::hypot(dx,dy)>1.;
    }
    break;
   }
   case Phase::RedFrame:
    if(chaseRequested&&received)chaseSaved=true;
    if(seconds>2.&&chaseSaved){capture=4;go(Phase::RedShot);}
    break;
   case Phase::RedShot:
    if(received)go(Phase::Done);
    break;
   default:break;
  }
 }
};
}
