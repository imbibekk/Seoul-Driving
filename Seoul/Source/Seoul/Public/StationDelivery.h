#pragma once
#include "StreetMotion.h"
namespace Hongdae {
// The finish point is on the pavement just beyond the outer stairs, east of
// the mapped entrance node. Aim for the unobstructed approach past the bike.
struct StationDelivery {
 static constexpr double entryX=141.86,entryY=3.72,dropX=144.83,turnX=148.31;
 static bool atDoor(double x,double y){
  return x>143.86&&std::hypot(x-dropX,y-entryY)<1.5;
 }
 static bool stairwell(double x,double y){
  return x>entryX-11.66&&x<entryX+.34&&std::abs(y-entryY)<2.19;
 }
 static int advanceStage(int stage,const Motion& m){
  if(stage==0&&std::hypot(m.x+152.,m.y+5.85)<11.)return 1;
  if(stage==1&&std::hypot(m.x+14.09,m.y+5.85)<11.)return 2;
  if(stage==2&&!m.walking&&std::abs(m.speed)<1.&&std::hypot(m.x-132.37,m.y+5.85)<11.)return 3;
  if(stage==3&&m.walking&&atDoor(m.x,m.y))return 4;
  return stage;
 }
 enum class Phase { Drive,Brake,Exit,Curb,Cross,Arrive,Frame,Photo,Done,Failed };
 Phase phase=Phase::Drive;
 double elapsed=0.,seconds=0.;
 bool capture=false;
 void go(Phase next){seconds=0.;phase=next;}
 template<class Leave> void input(double dt,Motion& m,Input& keys,int stage,bool saved,Leave leave){
  keys=Input{};elapsed+=dt;seconds+=dt;capture=false;
  if(elapsed>85||seconds>40){go(Phase::Failed);return;}
  switch(phase){
   case Phase::Drive:
    if(m.x<132.){keys.drive=m.speed<8.2?1.:0.;break;}
    go(Phase::Brake);
    [[fallthrough]];
   case Phase::Brake:
    keys.brake=true;
    if(std::abs(m.speed)<.01)go(Phase::Exit);
    break;
   case Phase::Exit:
    if(stage!=3||m.x<132.||m.x>142.){go(Phase::Failed);break;}
    leave();go(Phase::Curb);break;
   case Phase::Curb:
   case Phase::Cross:
   case Phase::Arrive:{
    if(!m.walking){go(Phase::Failed);break;}
    const double dx=(phase==Phase::Arrive?dropX:turnX)-m.x;
    const double dy=(phase==Phase::Curb?-4.27:entryY)-m.y;
    if(std::hypot(dx,dy)<.145){
     go(phase==Phase::Curb?Phase::Cross:phase==Phase::Cross?Phase::Arrive:Phase::Frame);
    }else{
     const double delta=std::remainder(std::atan2(dy,dx)-m.heading,6.283185307179586);
     keys.turn=std::clamp(delta/(2.45*dt),-.8,.8);
     if(std::abs(delta)<.07)keys.drive=1.;
    }
    break;
   }
   case Phase::Frame:
    m.heading=3.141592653589793;
    if(seconds>2.){
     if(stage!=4||!atDoor(m.x,m.y)){go(Phase::Failed);break;}
     capture=true;go(Phase::Photo);
    }break;
   case Phase::Photo:
    if(saved)go(Phase::Done);
    break;
   default:break;
  }
 }
};
}
