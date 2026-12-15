#pragma once
#include <algorithm>
#include <cmath>

namespace Hongdae {
// One signed longitudinal coordinate per lane. Front doors line up with
// the stop node. This controller does not model a full transit timetable.
// Game-time sequence, independent of any real signal schedule. Each line
// follows the mapped crossing path with a 5.15 m stop-line setback.
struct SignalClock {
 double seconds=0.;
 enum class Colour { Green, Amber, Red };
 static constexpr double line(int junction,int sign){
  return junction==0?(sign>0?-197.91516:-133.90110):(sign>0?159.89570:170.19570);
 }
 Colour state(int junction)const{
  const double local=std::fmod(seconds+(junction?14.:3.),30.);
  return local<16.?Colour::Green:local<19.?Colour::Amber:Colour::Red;
 }
 void advance(double dt){seconds=std::fmod(seconds+std::clamp(dt,0.,.15),30.);}
};
struct Vehicle {
 double x,y,cruise,door,velocity,hold=0.,wheel=0.;
 bool served=false,braking=false;
 int committed=-1;
 Vehicle(double X,double Y,double Speed,double Stop):
  x(X),y(Y),cruise(Speed),door(Stop),velocity(std::abs(Speed)) {
   if(bus()&&std::abs(frontDoor()-door)<.02){velocity=0;hold=6;served=true;}
 }
 bool bus()const{return door!=0;}
 double halfLength()const{return bus()?5.38:2.35;}
 double halfWidth()const{return bus()?1.31:1.03;}
 int sign()const{return cruise<0?-1:1;}
 double frontDoor()const{return x+sign()*4.56;}
 // Radians track distance travelled. Both local X axes point forward.
 static constexpr double radius=.508;
 double doorAngle()const{
  if(!bus()||hold<=0||!served||velocity>.001)return 0.;
  const double f=std::clamp((std::min(hold,6.-hold)-.21)/.78,0.,1.);
  return 87.*f*f*(3.-2.*f);
 }
 double gap(double X,double Y,double Length,double Width)const{
  if(std::abs(Y-y)>halfWidth()+Width+.1)return 1.e6;
  double d=(X-x)*sign();
  // Include traffic just across the loop seam before respawning there.
  if(d< -313.&&std::abs(X)<=313.)d+=626.;
  if(d<=0)return 1.e6;
  return std::max(0.,d-Length-halfLength()-.82);
 }
 // When amber starts, continue only if already too close for a comfortable
 // stop. Once committed, clear the intersection without braking in the box.
 double signalGap(const SignalClock& lights){
  double limit=1.e6;
  for(int j=0;j<2;j++){
   const double distance=(lights.line(j,sign())-x)*sign()-halfLength();
   const auto colour=lights.state(j);
   if(distance<-.0001||colour==SignalClock::Colour::Green){
    if(committed==j)committed=-1;
    continue;
   }
   if(committed==j)continue;
   const double remaining=std::max(0.,distance-.74);
   if(colour==SignalClock::Colour::Amber&&velocity>1.&&remaining<velocity*velocity/8.3){
    committed=j;continue;
   }
   limit=std::min(limit,remaining);
  }
  return limit;
 }
 void advance(double Dt,double clearance){
  const double initialVelocity=velocity;
  Dt=std::clamp(Dt,0.,.15);
  while(Dt>1.e-8){
   double dt=std::min(Dt,1./90.);Dt-=dt;
   if(hold>0){hold=std::max(0.,hold-dt);continue;}
   const double rem=(door-frontDoor())*sign();
   const bool stopping=bus()&&!served&&rem>=0;
   const double stopGap=stopping?rem:1.e6;
   const double limit=std::min({std::abs(cruise),std::sqrt(3.4*stopGap),std::sqrt(6.5*clearance)});
   velocity=std::clamp(limit,std::max(0.,velocity-4.15*dt),velocity+(bus()?1.32:2.43)*dt);
   const double move=std::min({clearance,stopGap,velocity*dt});
   x+=move*sign();
   if(bus())wheel=std::fmod(wheel+move/radius,6.283185307179586);
   clearance=std::max(0.,clearance-move);
   if(clearance<.001)velocity=0;
   if(stopping&&stopGap-move<.001){x=door-sign()*4.56;hold=6.;served=true;velocity=0;}
   if(x>313||x< -313){x-=sign()*626.;served=false;committed=-1;}
  }
  braking=velocity<.06||velocity<initialVelocity-1.e-8;
 }
};
}
