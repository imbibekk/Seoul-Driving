#pragma once
#include "HotelTour.h"
#include "PalaceVisit.h"

namespace Hongdae {
struct LaneTour {
 static constexpr double length=6.;
 bool active=false;
 double elapsed=0.;
 void start(){active=true;elapsed=0.;}
 void skip(){active=false;elapsed=length;}
 void advance(double dt){
  if(active)elapsed+=std::clamp(dt,0.,.25);
  if(elapsed>=length-1.e-9)skip();
 }
 static HotelTour::View sample(double seconds){
  const double t=std::clamp(seconds,0.,length);
  int id=std::min(2,int(t/2.));
  double q=t*.5-id;
  const double f=q*q*(3.-2.*q);
  if(!id)return {-5.74+.68*q,-33.-3.29*q,.0184-.134*q,-5.59+.27*f,-55.-3.*q,1.0831-.37*q,25.+2.*q};
  if(id==1)return {-3.61-.408*q,-50.4-3.72*q,-.672-.134*q,-6.98-2.634*f,-71.2-2.881*q,-.0977+.484*f,26.+1.83*q};
  // Ease to a stop at the junction. Match the playable 78-degree lens.
  const double u=1.-(1.-q)*(1.-q);
  return {-4.849-2.761*u,-69.419+1.609*u,-1.474+.056*u,-12.19-1.77*u,-81.137-1.503*u,
          .242-.61*u,26.17+(18./std::tan(39.*3.14159265358979323846/180.)-26.17)*f};
 }
 static void release(WalkingEye& eye){
  // Ease from the final lens height onto the actual pavement trace.
  eye.z=sample(length).z;eye.ready=true;
 }
 static double arrive(Motion& pawn){
  const auto p=sample(length);
  pawn=Motion{};pawn.walking=true;pawn.x=p.x;pawn.y=p.y;pawn.heading=p.yaw();
  return p.pitch();
 }
};
}
