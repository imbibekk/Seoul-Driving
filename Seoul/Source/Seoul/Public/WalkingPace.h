#pragma once
#include <algorithm>
#include <cmath>

namespace SeoulWalking {
// Distances in metres. Use the grade and bend of the actual walkable
// segment. The responses are animation heuristics, not pedestrian counts.
struct Step {
 double factor=1.,turn=0.,grade=0.,bank=0.;
 void sense(double rise,double run,double angle,double wet,double snow){
  grade=run<.45?0.:std::clamp(rise/run,-.22,.22);
  turn=std::clamp(angle,-1.4,1.4);
  // Shorten steps before a sharp turn, on uphill sections and icy descents.
  const double load=1.25*std::max(0.,grade)+.62*std::max(0.,-grade);
  factor=std::clamp((1.-load)*(1.-.22*std::abs(turn))*
        (1.-.06*wet-snow*(.16+.26*std::abs(grade))),.54,1.);
  bank=turn*.056;
 }
};
struct Attention{
 double yaw=0.,pitch=0.,lean=0.;
 void advance(double dt,double look,double nod,double roll){
  const auto settle=[dt](double& v,double target,double response,double slew){
   double limit=std::max(0.,dt)*slew;
   v+=std::clamp((target-v)*(1.-std::exp(-response*dt)),-limit,limit);
  };
  settle(yaw,std::clamp(look,-.98,.98),6.8,2.5);
  settle(pitch,std::clamp(nod,-.23,.14),7.,.8);
  settle(lean,std::clamp(roll,-.073,.073),6.,.39);
 }
};
}
