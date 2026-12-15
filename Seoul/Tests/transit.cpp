#include "StreetTraffic.h"
#include <cassert>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
using namespace Hongdae;
int main(){
 std::ifstream file("Content/StreetData/traffic.csv");
 std::string name;
 std::vector<Vehicle> fleet;int buses=0;
 while(std::getline(file,name,',')){
  double x,y,v,d;char sep;
  assert(file>>x>>sep>>y>>sep>>v>>sep>>d);
  file.ignore(100,'\n');
  fleet.emplace_back(x,y,v,d);
  if(name=="Bus")buses++;
 }
 assert(fleet.size()==20&&buses==2);
 for(auto source:fleet)if(source.bus()){
  for(int hz:{30,60,144}){
   Vehicle bus=source;
   bool docked=false;
   double duration=0.;
   int stops=0;bool opened=false;
   for(int i=0;i<hz*205;i++){
    const double t=1./hz;
    const double angle=bus.doorAngle();
    const double roll=bus.wheel,x=bus.x;
    assert(angle>=0.&&angle<=87.);
    if(angle>0.)assert(bus.hold>.21&&bus.hold<5.79&&bus.velocity==0.);
    if(angle==87.)opened=true;
    if(bus.hold>0){
     assert(std::abs(bus.frontDoor()-bus.door)<1.e-5&&bus.velocity==0.);
     duration+=t;docked=true;
    }else if(docked){
     assert(opened&&angle==0.&&std::abs(duration-6.)<.06);opened=false;docked=false;duration=0.;++stops;
    }
    bus.advance(t,1000);
    const double distance=std::abs(std::remainder(bus.x-x,626.));
    const double arc=std::remainder(bus.wheel-roll,6.283185307179586)*Vehicle::radius;
    assert(std::abs(distance-arc)<.00101);
    assert(std::abs(bus.doorAngle()-angle)<=168.*t);
    if(angle>0.)assert(bus.x==x&&roll==bus.wheel);
    assert(std::isfinite(bus.x)&&std::abs(bus.x)<=313);
   }
   assert(stops>=2);
  }
  std::cout<<"Bus lane "<<source.y<<" docked and departed at "<<source.door<<" m"<<std::endl;
 }
 Vehicle car(-35,-6,9.1,0);
 for(int i=0;i<600;i++)car.advance(1./60,car.gap(0,-6,2.35,1));
 assert(car.velocity==0&&car.x<-5&&car.x>-6);
 for(int i=0;i<600;i++)car.advance(1./60,car.gap(0,-2,2.35,1));
 assert(car.x>0);
}
