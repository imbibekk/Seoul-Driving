#pragma once
#include <algorithm>
#include <cmath>
#include "StreetMotion.h"
namespace SeoulBoulevard {
// A signed cross-track coordinate is positive on the driver's right.
inline double centre(double halfWidth,int lanes,bool oneWay){
 if(halfWidth<2.75)return oneWay?0.:halfWidth*.47;
 return lanes>0&&lanes%2==0?halfWidth/lanes:0.;
}
inline double throttle(double dt,double v,double input,int posted,bool enabled,bool braking){
 if(!enabled||posted<=0||v<0||input<=0||braking||dt<=0)return input;
 const double target=posted/3.6;
 if(v>target+.025)return 0.;
 // Account for the two resistance terms in Motion::Step.
 double request=(target-v)/std::max(.145,dt)+.28+.004*v*v;
 return std::clamp(request/4.7,0.,input);
}
}
