#pragma once
#include <algorithm>
#include "HotelTour.h"
namespace Hongdae {
// Wait for each screenshot before advancing the street simulation. The render
// thread may take longer than 1/24 s, especially after a change of viewpoint.
struct StreetRecording {
 enum class Action { Hold, Capture, Step, Done, Timeout };
 bool exit9=false,lane=false,route271=false;
 int total()const{return (lane||route271)?144:(exit9?96:192);}
 // Omit 60 frames from the middle of the dwell. Keep running traffic during the cut.
 static int routeTime(int frameIndex){return frameIndex+(frameIndex<48?0:60);}
 int substeps()const{return route271?5*(routeTime(frame)-routeTime(frame-1)):5;}
 // Platform 14-016. Both heights are relative to the bilinear road grade.
 static HotelTour::View platform(int index){
  const int k=std::clamp(index,0,143);
  const double u=double(k%48)/47.;
  if(k<48)return {197.83+.78*u,-18.67,1.712,200.32,-17.031,1.428,19.7};
  if(k<96)return {206.638-.432*u,-18.61,1.578,204.12,-17.164,1.358,20.75};
  return {195.47,-18.416,1.812,201.38-1.52*u,-15.734-.36*u,1.701,22.31};
 }
 // Two 48-frame takes beside the station. Keep the player's car at
 // its starting point so the same street simulation runs in both renderers.
 static HotelTour::View sidewalk(int index){
  const int k=std::clamp(index,0,95);
  const double u=double(k%48)/47.;
  if(k<48)return {-.68+2.21*u,7.43-.15*u,2.0908+.035*u,8.61+2.21*u,1.89+.48*u,2.9747-.71*u,32};
  return {-5.63+.62*u,2.87+.15*u,1.7006+.014*u,.55-1.45*u,-3.57-.38*u,1.8359-.04*u,36};
 }
 int frame=0;
 double seconds=0.;
 bool enabled=false,waiting=false;
 Action tick(double dt,bool written){
  if(frame==total())return Action::Done;
  seconds+=std::clamp(dt,0.,.5);
  if(seconds>45.)return Action::Timeout;
  if(waiting){
   if(!written)return Action::Hold;
   waiting=false;seconds=0.;
   return ++frame==total()?Action::Done:Action::Step;
  }
  if(seconds<(frame==0?4.:(frame%48==0?.7:.0)))return Action::Hold;
  waiting=true;seconds=0.;
  return Action::Capture;
 }
};
}
