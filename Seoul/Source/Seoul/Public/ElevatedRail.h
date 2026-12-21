#pragma once
#include <algorithm>
#include <cmath>
namespace ElevatedRail {
constexpr int cars=6;
constexpr double spacing=19.8,lateral=2.32,stopTime=7.,acceleration=1.06,limit=20.;
inline double smooth(double u){u=std::clamp(u,0.,1.);return u*u*(3.-2.*u);}
struct Run {
 double length=0.,cruise=0.,ramp=0.,duration=0.;
 explicit Run(double distance,double requested=0.):length(distance){
  cruise=std::min(limit,std::sqrt(acceleration*distance));
  // Keep a physical acceleration phase even if the published distance differs
  // from measured viaduct chainage. Solve d = v * (duration - v/a) for v.
  if(requested>cruise/acceleration+distance/cruise){
   double disc=std::max(0.,requested*requested-4.*distance/acceleration);
   cruise=2.*distance/(requested+std::sqrt(disc));
  }
  ramp=cruise/acceleration;duration=ramp+distance/cruise;
 }
 struct State{double distance,velocity;};
 State at(double seconds)const{
  const double t=std::clamp(seconds,0.,duration),left=duration-t;
  if(t<ramp)return {.5*acceleration*t*t,acceleration*t};
  if(left<ramp)return {length-.5*acceleration*left*left,acceleration*left};
  return {cruise*(t-.5*ramp),cruise};
 }
};
inline double door(double t){return smooth((t-.25)/1.18)*smooth((stopTime-.72-t)/1.33);}
inline double centre(double centreS,int direction,int i){return centreS+direction*((cars-1)*.5-i)*spacing;}
}
