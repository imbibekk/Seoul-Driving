#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace SeoulShoes {
// Hysteresis prevents a planted foot from firing twice as its sole rolls.
struct Landing{
 bool airborne=false;
 bool step(double clearanceCm,bool moving){
  if(!moving){airborne=false;return false;}
  if(clearanceCm>=1.8)airborne=true;
  if(airborne&&clearanceCm<=.15){airborne=false;return true;}
  return false;
 }
};
// A small ring buffer of overlapping, distance-attenuated steps at 24 kHz.
struct PavementSound {
 double ring[4096]{};
 unsigned offset=0,contacts=0;
 uint32_t seed=17491;
 bool add(double metres,int dye,double wetness,double pace){
  if(metres>=9.||pace<.18)return false;
  ++contacts;
  const bool heavy=dye==4||dye==6;
  const double pitch=(heavy?83.:113.)+(seed%17);
  const double amp=(heavy?2560.:2160.)*std::clamp(1.18*pace,.4,1.2)/
    (1.+.44*metres*metres)*(1.-metres/9.);
  double rumble=0,high=0;
  for(unsigned k=0;k<3552;++k){
   seed=seed*1664525u+1013904223u;
   const double noise=(seed>>8)/8388608.-1.;
   rumble+=.092*(noise-rumble);high+=.51*(noise-high);
   double t=k/24000.;
   double thump=std::exp(-54.*t)*(.69*std::sin(6.2831853*t*(pitch+54.*std::exp(-70.*t)))+2.1*rumble);
   double rub=(.42+.72*wetness)*(high-rumble)*std::exp(-25.*t);
   double toe=t>.039?std::exp(-67.*(t-.039))*(.28*high+1.3*rumble):0.;
   ring[(offset+k)%4096]+=amp*(thump+rub+toe)*std::min(1.,k/24.);
  }
  return true;
 }
 void mix(int16_t* dest,int count,double level){
  for(int i=0;i<count;++i){
   dest[i]=int16_t(std::clamp(dest[i]+ring[offset]*level,-32767.,32767.));
   ring[offset]=0;offset=(offset+1)%4096;
  }
 }
};
}
