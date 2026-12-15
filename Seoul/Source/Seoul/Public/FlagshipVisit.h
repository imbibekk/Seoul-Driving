#pragma once
#include "StreetMotion.h"

namespace Hongdae {
// Controls used for the repeatable in-engine check. Ordinary play only
// calls start(). The visitor still has to pass the same collision sweeps.
struct FlagshipVisit {
 static constexpr double deck=-1.68,door=-22.985,street=-38.24;
 struct Stop {double x,y,u,v,pitch;int shot;};
 static constexpr Stop path[]={
  {door,-44.476,0.,0.,0.,0},
  {-21.46,-44.476,-23.227,-50.51,-4.73,1},
  {-21.46,-42.94,0.,0.,0.,0},
  {-19.44,-42.94,-15.72,-48.412,-12.353,2},
  {door,-42.94,0.,0.,0.,0},
  {door,street,0.,0.,0.,0}
 };
 static void start(Motion& p){
  p=Motion{};p.x=door;p.y=street;p.heading=-1.5707963267948966;p.walking=true;
 }
 // A second constraint inside the handrail protects against a dropped
 // collision triangle at a glass seam. It leaves the outer walk usable.
 static bool court(double x,double y){
  return x> -19.24&&x< -14.025&&y> -49.139&&y< -43.936;
 }
 int part=0,capture=0,received=0;
 double elapsed=0.,wait=0.,pitch=4.;
 bool pending=false,done=false,failed=false;
 void tick(double dt,const Motion& p,Input& keys,bool written){
  keys=Input{};capture=0;
  if(done||failed)return;
  elapsed+=dt;
  if(!p.walking||elapsed>48.){failed=true;return;}
  if(pending){
   if(written){pending=false;wait=0.;++received;++part;}
   return;
  }
  const Stop& goal=path[part];
  const bool close=std::hypot(goal.x-p.x,goal.y-p.y)<.11;
  const double targetPitch=close&&goal.shot?goal.pitch:-3.5;
  pitch+=std::clamp(targetPitch-pitch,-24.*dt,24.*dt);
  if(close&&!goal.shot){
   if(++part==6)done=true;
   return;
  }
  const double a=std::atan2((close?goal.v:goal.y)-p.y,(close?goal.u:goal.x)-p.x);
  const double delta=std::remainder(a-p.heading,6.283185307179586);
  keys.turn=std::clamp(delta/(2.45*std::max(.001,dt)),-.65,.65);
  if(!close){
   if(std::abs(delta)<.055)keys.drive=1.;
  }else if(std::abs(delta)<.002&&std::abs(pitch-goal.pitch)<.01){
   wait+=dt;
   if(wait>1.04){capture=goal.shot;pending=true;}
  }
 }
};
}
