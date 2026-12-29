#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SeoulHall {
struct Ambience {
 // 24 kHz ventilation noise, footfalls and a gate relay. Short return
 // paths (37 and 61 ms) put the transients in a hard, enclosed room.
 std::uint32_t state=8832189;
 std::array<double,1464> wall{};
 int cursor=0,relay=9000,step=9000;
 double low=0.,motor=0.,train=0.,pan=0.;
 void stepAt(double azimuth){
  pan=std::clamp(azimuth,-1.,1.);step=0;
 }
 void through(){relay=0;}
 void mix(std::int16_t* output,int frames,double azimuth,double service){
  azimuth=std::clamp(azimuth,-1.,1.);
  for(int i=0;i<frames;++i){
   state=state*1664525u+1013904223u;
   double raw=(state>>8)/8388608.-1.;
   low+=(raw-low)*.086;motor+=(low-motor)*.052;
   train+=(std::clamp(service,0.,1.)-train)*.00033;
   double heel=0.,gate=0.;
   if(step<4200){
    double t=step++/24000.;
    heel=7800.*std::exp(-34.*t)*low+2910.*std::exp(-150.*t)*raw;
   }
   if(relay<8400){
    double t=relay++/24000.;
    gate=2600.*std::exp(-114.*t)*raw+1330.*std::exp(-44.*std::abs(t-.121))*low;
    if(t>.019&&t<.109)gate+=1110.*std::sin(7521.*t)*std::min({1.,(t-.019)*170.,(.109-t)*83.});
   }
   const double echo=wall[cursor],early=wall[(cursor+576)%1464];
   const double bed=240.*low+440.*motor+train*(2100.*motor+330.*low);
   wall[cursor]=(heel+gate)*.25+.21*echo+.074*early;
   cursor=(cursor+1)%1464;
   auto pcm=[](double v){return std::int16_t(std::clamp(v,-32767.,32767.));};
   *output++=pcm(bed+heel*(1.-.42*pan)+gate*(1.-.62*azimuth)+echo+.48*early);
   *output++=pcm(bed+heel*(1.+.42*pan)+gate*(1.+.62*azimuth)+early+.48*echo);
  }
 }
};
}
