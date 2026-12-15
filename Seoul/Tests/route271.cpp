#include "StreetRecording.h"
#include "StreetTraffic.h"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace Hongdae;
int main(){
 using Event=StreetRecording::Action;
 for(const int hz:{10,24,30,60,144}){
  StreetRecording take;
  take.route271=true;
  int frames=0,steps=0,delay=0;
  Vehicle bus(204.31929,-16.08,-7.4,199.75929);
  for(int i=0;i<20000;++i){
   const auto action=take.tick(1./hz,take.waiting&&++delay==3);
   assert(action!=Event::Timeout);
   if(action==Event::Done)break;
   if(action==Event::Step){
    for(int j=0;j<take.substeps();++j){bus.advance(1./120,1.e6);++steps;}
   }
   if(action!=Event::Capture)continue;
   delay=0;
   const int k=take.frame;
   assert(k==frames++&&steps==5*StreetRecording::routeTime(k));
   if(k==0||k>=84)assert(bus.doorAngle()==0.);
   if(k>=24&&k<=60)assert(bus.doorAngle()>86.9);
   if(k>=96)assert(bus.x<204.31929&&bus.velocity>0.);
   if(hz==24){
    const auto v=StreetRecording::platform(k);
    std::cout<<std::setprecision(12)<<v.x<<" "<<v.y<<" "<<v.z<<" "<<v.u<<" "<<v.v<<" "<<v.w<<" "<<v.mm<<" "
             <<steps/5<<" "<<bus.x<<" "<<bus.doorAngle()<<" "<<bus.wheel<<"\n";
   }
  }
  assert(frames==144&&steps==1015);
 }
}
