#pragma once
#include "StreetMotion.h"

namespace Hongdae {
// Eye height follows uneven ground without snapping a whole riser at once.
struct WalkingEye {
 bool ready=false;
 double z=0.;
 double tick(double dt,double ground){
  const double target=ground+1.65;
  if(!ready||std::abs(target-z)>.52)z=target;
  else z+=(target-z)*(1.-std::exp(-dt*10.8));
  ready=true;
  return z;
 }
};
struct PalaceVisit {
 static constexpr double centre=23.65,sidewalk=5.12,deck=1.84,aisle=15.81;
 static constexpr double route[][2]={{centre,aisle},{30.25,aisle},{centre,aisle},{centre,sidewalk}};
 int part=0,capture=0;
 double elapsed=0.,delay=0.;
 bool waiting=false,failed=false,done=false;
 static void start(Motion& actor){
  actor=Motion{};
  actor.walking=true;actor.x=centre;actor.y=sidewalk;actor.heading=1.5707963267948966;
 }
 double pitch(const Motion& actor)const{
  double k=std::clamp((actor.y-6.1)/6.4,0.,1.);
  return part<2?8.-10.5*k*k*(3.-2.*k):-2.5;
 }
 void input(double dt,const Motion& actor,Input& keys,bool saved){
  keys=Input{};capture=0;
  if(done||failed)return;
  elapsed+=dt;
  if(elapsed>49.||!actor.walking){failed=true;return;}
  if(waiting){if(saved){waiting=false;part++;}return;}
  double dx=route[part][0]-actor.x,dy=route[part][1]-actor.y;
  if(std::hypot(dx,dy)<.137){
   if(part==3){done=true;return;}
   if(part==1){
    delay+=dt;
    if(delay>.72){capture=1;waiting=true;}
   }else ++part;
   return;
  }
  const double delta=std::remainder(std::atan2(dy,dx)-actor.heading,6.283185307179586);
  keys.turn=std::clamp(delta/(2.45*std::max(.001,dt)),-.62,.62);
  if(std::abs(delta)<.061)keys.drive=1.;
 }
};
}
