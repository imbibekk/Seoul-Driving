#include "CitySound.h"
#include <array>
#include <cassert>
#include <iostream>
int main(){
 SeoulAudio::Interior motor;
 std::array<int16_t,SeoulAudio::Interior::Rate> buf;
 double idle=0;
 for(int i=0;i<13;i++){
  const double v=i<=6?3*i:i==7?12:i==8?4:i==9?0:1.94;
  motor.render(buf.data(),buf.size(),v,i>0&&i<7,i==7||i==8,i>=10,.5,i==12);
  double energy=0;int peak=0;
  for(auto s:buf){energy+=double(s)*s;peak=std::max(peak,std::abs(int(s)));}
  double rms=std::sqrt(energy/buf.size());
  if(!i)idle=rms;
  if(i==5)assert(rms>idle*1.5);
  if(i==12)assert(rms<idle*.45);
  assert(peak<24000&&peak>22);
  std::cerr<<i<<" rms "<<int(rms)<<" peak "<<peak<<'\n';
  std::cout.write(reinterpret_cast<char*>(buf.data()),buf.size()*2);
 }
}
