#pragma once
#include <algorithm>
#include <cmath>

namespace Hongdae {
struct StreetMedia {
 struct Stop {double x,y,u,v,pitch;};
 static constexpr Stop stops[]={
  {-8.24,2.81,-5.4,-41.,16.5},
  {-1.61,8.31,-16.12,15.47,43.45},
  {-1.94,20.59,-16.5,20.035,14.62},
  {-10.64,10.39,-16.49,14.097,10.18},
  {-27.34,-34.4,-52.8,10.97,15.18},
  {-46.03,4.19,-53.3,10.93,12.04},
  {-32.27,6.16,-44.364,13.50,15.57}
 };
 struct Frame { int stop,cue; double settle; const char* file; };
 static constexpr Frame review[]={
  {0,0,.84,"YanghwaFirst.png"}, {0,1,3.35,"YanghwaNext.png"},
  {1,0,.98,"NineFirst.png"}, {1,1,3.60,"NineNext.png"}, {1,2,6.60,"NineLast.png"},
  {2,0,.98,"NineShops.png"}, {3,0,.98,"NineDoor.png"},
  {4,0,.98,"TrackFirst.png"}, {4,1,3.60,"TrackNext.png"}, {4,2,6.60,"TrackLast.png"},
  {5,0,.98,"TrackShop.png"}, {6,0,.98,"TrackCorner.png"}
 };
 static constexpr int captureCount=sizeof(review)/sizeof(Frame);
 static constexpr int stopCount=sizeof(stops)/sizeof(Stop);
 struct Tint { unsigned char red,green,blue; };
 // Approximate the low-frequency spill with the two existing point lights.
 static constexpr Tint spill[2][3]={
  {{255,147,115},{133,224,255},{237,126,175}},
  {{146,149,255},{146,245,169},{245,134,196}}
 };
 double elapsed=0.;
 void advance(double dt){elapsed=std::fmod(elapsed+std::clamp(dt,0.,.15),9.);}
 bool ready(int step,int stop,const int* cues)const{
  if(step<0||step>=captureCount)return false;
  const Frame& wanted=review[step];
  const int first=stop==0?0:2;
  return stop==wanted.stop&&elapsed>=wanted.settle&&
         cues[first]==wanted.cue&&cues[first+1]==wanted.cue;
 }
 int slide(int board)const{
  // Each panel holds a design for three seconds. The 148 and 152 boards share one cue.
  const double offset=board==1?1.5:(board==2||board==3)?.75:0.;
  return int((elapsed+offset+1e-9)/3.)%3;
 }
};
}
