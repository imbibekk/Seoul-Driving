#pragma once
#include "StreetMotion.h"
#include <algorithm>
#include <cmath>

namespace Hongdae {
// Metres on the Exit 9 grid. Times are continuous so frame rate does not
// change the path. The final framing matches the free first-person camera.
struct HotelTour {
 struct View {
  double x,y,z,u,v,w,mm;
  double yaw()const{return std::atan2(v-y,u-x);}
  double pitch()const{return std::atan2(w-z,std::hypot(u-x,v-y));}
  double fov()const{return 2.*std::atan(18./mm);}
 };
 static constexpr double length=8.;
 double elapsed=0.;
 bool active=false;
 void start(){active=true;elapsed=0.;}
 void skip(){active=false;elapsed=length;}
 void advance(double seconds){
  if(!active)return;
  elapsed+=std::max(0.,seconds);
  if(elapsed>=length-1.e-8)skip();
 }
 static View sample(double seconds){
  const double t=std::clamp(seconds,0.,length);
  const int scene=std::min(3,int(t*.5));
  const double s=.5*t-scene;
  const double eased=s*s*(3.-2.*s);
  if(!scene)return {-200.+13.*s,-5.89,2.4985-.146*s,-108.+9.*s,-12.35,13.828+4.25*eased,22.7+.65*s};
  if(scene==1)return {-180.5-1.67*s,5.35+.11*s,2.2171+.026*s,-108.+4.*eased,-40.,37.9038+.64*eased,20.2};
  if(scene==2)return {-146.7+.82*s,-30.7+.074*s,.2856-.009*s,-89.+4.*eased,10.,35.4966+2.6*eased,20.};
  return {-108.3+2.5*s,3.54+.21*s,1.1545-.0055*s,-95.2+3.63*s,9.84,4.5802-1.71*eased,21.+1.2281488176*eased};
 }
 static double arrive(Motion& pawn){
  auto p=sample(length);
  pawn=Motion{};pawn.walking=true;pawn.x=p.x;pawn.y=p.y;pawn.heading=p.yaw();
  return p.pitch();
 }
};
}
