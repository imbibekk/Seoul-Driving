#include "SeoulWeather.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace SeoulWeather;
int main(){
 std::ifstream data("Content/Metro/weather.bin",std::ios::binary);
 uint32_t header[2];
 assert(data.read(reinterpret_cast<char*>(header),sizeof(header)));
 assert(header[0]==0x534b5931&&header[1]==count);
 assert(hour(-1)==count-1&&hour(count)==0&&hour(-7*24)==count-168);
 int snow=0,rain=0,clear=0;
 Sound sound;
 double peak=0;
 for(int i=0;i<count;i++){
  Reading r;
  assert(data.read(reinterpret_cast<char*>(&r),sizeof(r))&&r.valid());
  assert(r.dusk()>=0&&r.dusk()<=1&&r.strength()>=0&&r.strength()<=1);
  assert(std::abs(std::hypot(r.east(),r.south())-r.speed)<1e-4);
  assert((i%24!=0||r.altitude<0)&&(i%24!=13||r.altitude>0));
  if(!r.wet()){clear++;continue;}
  if(r.flurries())snow++;else rain++;
  int16_t pcm[1024]{};
  sound.mix(pcm,1024,&r,i%2==0);
  for(auto s:pcm)peak=std::max(peak,double(std::abs(s)));
  for(int j=0;j<75;j++){
   double t=i*.05,dt=.002;
   auto a=Drop::at(j,r,t,16521,-12097,36);
   auto b=Drop::at(j,r,t+dt,16521,-12097,36);
   assert(a.x>=16497&&a.x<16545&&a.y>=-12121&&a.y<-12073&&a.z>=31&&a.z<48);
   assert(std::abs(std::remainder(a.z-b.z,17.)-dt*a.fall)<1e-8);
   assert((a.fall<2.)==r.flurries());
  }
 }
 assert(data.peek()==std::char_traits<char>::eof()&&snow&&rain&&clear&&peak>100&&peak<30000);
 std::cout<<rain<<" rain dominant, "<<snow<<" snow dominant, "<<clear<<" dry, audio peak "<<peak<<std::endl;
}
