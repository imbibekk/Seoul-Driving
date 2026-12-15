#pragma once
#include "StreetMotion.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace CityFleet {
struct Axles {double axle,track,radius,length,width,height;};
constexpr Axles chassis[]={{1.39,.8,.35,2.365,1.02,1.55},{1.411,.799,.355,2.36,1.075,1.712},{1.241,.739,.303,2.01,1.005,1.53},{1.409,.743,.304,2.354,1.014,2.512}};
inline int parked(double x,double y){
 uint32_t h=uint32_t(int(std::floor(x)))*0x7feb352du+uint32_t(int(std::floor(y)))*0x846ca68bu;
 h=(h^(h>>16))*0x27d4eb2du;h=(h^(h>>15))%100;
 return h<48?0:h<76?1:h<94?2:3;
}
inline int road(int i){
 constexpr int roster[]={0,1,2,0,0,3,1,0,0,2,0,1};
 return roster[i%12];
}
// Tuning for the game, not manufacturer specifications. Parking lessons use the
// same low-speed reference path across bodies so the demonstration is repeatable.
struct Feel {double power,response,lateral,pitch;};
constexpr Feel tuning[]={{1.,7.,8.3,1.},{.90,6.5,7.9,.92},{.97,8.4,8.2,1.14},{.71,5.4,6.0,.77}};
inline void tune(int model,Hongdae::Motion& motion,Hongdae::Input& keys){
 auto handling=tuning[model];
 motion.wheelbase=model==0?2.86:2*chassis[model].axle;
 motion.steerRate=handling.response;motion.lateralLimit=handling.lateral;
 if(keys.drive*motion.speed>=0&&!motion.walking)keys.drive*=handling.power;
}
struct Rotation {
 double phase[4]{},steering[4]{};
 void advance(int model,double distance,double curvature){
  auto d=chassis[model];
  curvature=std::clamp(curvature,-.224,.224);
  for(int k=0;k<4;k++){
   double along=1.-(k%2?d.track:-d.track)*curvature;
   double lateral=k<2?2.*d.axle*curvature:0.;
   steering[k]=std::atan2(lateral,along);
   phase[k]=std::remainder(phase[k]-distance*std::hypot(along,lateral)/d.radius,6.283185307179586);
  }
 }
};
}
