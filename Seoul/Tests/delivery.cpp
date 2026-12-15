#include "StationDelivery.h"
#include "Courier.h"
#include "StreetTraffic.h"
#include <cassert>
#include <iostream>
#include <fstream>
#include <string>
#include <iomanip>
#include <vector>
using namespace Hongdae;
struct Moment {
 Motion m;
 Stride gait;
 double reveal;
};
int main(int argc,char** argv){
 std::ofstream path;
 if(argc>1)path.open(argv[1]);
 std::ifstream source("Content/StreetData/traffic.csv");
 std::vector<Vehicle> initial;
 std::string name;
 while(std::getline(source,name,',')){
  double x,y,s,d;char c;
  assert(source>>x>>c>>y>>c>>s>>c>>d);
  source.ignore(100,'\n');
  initial.emplace_back(x,y,s,d);
 }
 assert(initial.size()==20);
 for(int hz:{10,15,24,30,60,144}){
  std::vector<Moment> moments;Stride gait;FollowCamera shoulder;
  auto fleet=initial;SignalClock lights;
  StationDelivery trip; Motion m; Input keys;
  int stage=1,photos=0,seen=0;
  double dt=1./hz,wait=0;
  VehicleVolume parked{0.,0.,0.,0.,2.32,1.,1.54};
  while(trip.phase!=StationDelivery::Phase::Done){
   wait-=dt;
   trip.input(dt,m,keys,stage,wait<0,[&](){
    parked.x=m.x;parked.y=m.y;
    m.walking=true;m.y+=1.73;m.speed=0;
   });
   assert(trip.phase!=StationDelivery::Phase::Failed);
   if(trip.capture){photos++;wait=.4;assert(stage==4&&m.walking);}
   const double x0=m.x,y0=m.y;
   m.Step(dt,keys,[&](double x,double y){
    if(StationDelivery::stairwell(x,y))return false;
    if(m.walking&&!parked.outside(x,y,.26))return false;
    for(const auto& v:fleet){
     if(std::abs(v.x-x)<v.halfLength()+(m.walking?.25:2.32)&&std::abs(v.y-y)<v.halfWidth()+(m.walking?.25:1.)){
      if(std::hypot(v.x-x,v.y-y)<std::hypot(v.x-m.x,v.y-m.y))return false;
     }
    }
    return true;
   });
   for(auto& v:fleet){
    double gap=v.gap(m.walking?parked.x:m.x,m.walking?parked.y:m.y,2.32,1.);
    if(m.walking)gap=std::min(gap,v.gap(m.x,m.y,.28,.28));
    for(const auto& p:fleet)if(&p!=&v)gap=std::min(gap,v.gap(p.x,p.y,p.halfLength(),p.halfWidth()));
    v.advance(dt,std::min(gap,v.signalGap(lights)));
   }
   lights.advance(dt);
   if(m.walking){
    gait.advance(dt,std::hypot(m.x-x0,m.y-y0),false);
    shoulder.settle(dt,stage==4&&std::cos(m.heading)<-.978&&gait.amount<.01&&trip.atDoor(m.x,m.y));
    if(hz==24&&photos==0)moments.push_back({m,gait,shoulder.reveal});
    if(trip.capture)assert(shoulder.reveal>.999);
   }
   stage=trip.advanceStage(stage,m);
   seen|=1<<stage;
   if(argc>1&&m.walking&&hz!=24)path<<hz<<' '<<m.x<<' '<<m.y<<'\n';
  }
  if(argc>2&&hz==24){
   std::ifstream grade("Content/StreetData/grade.bin",std::ios::binary);
   std::vector<float> grid(501*601);grade.read(reinterpret_cast<char*>(grid.data()),grid.size()*4);assert(grade.good());
   auto height=[&](double x,double y){
    x=.5*x+300;y=.5*y+250;int col=int(x),row=int(y);x-=col;y-=row;
    auto sample=[&](int j){return (1.-x)*grid[j*601+col]+x*grid[j*601+col+1];};
    return sample(row)*(1-y)+sample(row+1)*y+.154;
   };
   std::ofstream out(argv[2]);out<<std::setprecision(10);
   assert(moments.size()>96);
   for(size_t k=moments.size()-96;k<moments.size();k++){
    const auto& sample=moments[k];const auto& f=sample.m;
    const double z=height(f.x,f.y)+((f.x<149.1&&std::abs(f.y-3.72)<.3)?.021:0.);
    auto eye=FollowCamera::desired(f.x,f.y,z,f.heading,0.,0.,sample.reveal);
    out<<f.x<<' '<<f.y<<' '<<z<<' '<<f.heading<<' '<<sample.gait.phase<<' '<<sample.gait.amount<<" 0 "<<eye.x<<' '<<eye.y<<' '<<eye.z<<' '<<eye.yaw<<' '<<eye.pitch<<' '<<eye.fov<<'\n';
   }
  }
  FollowCamera entry;
  for(int k=0;k<hz;k++)entry.settle(dt,true);
  assert(entry.reveal==1.);
  auto eye=entry.desired(m.x,m.y,0.,m.heading,0.,0.,entry.reveal);
  // Horizontal FOV and the vertical angle of a 16:9 frame. Include the
  // full upper fascia as well as the courier's shoes in the finished shot.
  double halfV=std::atan(std::tan(eye.fov*entry.rad*.5)*9./16.);
  assert(std::atan2(4.28-eye.z,eye.x-trip.entryX-2.12)<eye.pitch+halfV);
  assert(std::atan2(-eye.z,eye.x-m.x)>eye.pitch-halfV);
  for(int k=0;k<hz;k++)entry.settle(dt,false);
  assert(entry.reveal==0.);
  assert(stage==4&&seen==30&&photos==1&&trip.elapsed<50);
  assert(std::hypot(m.x-trip.dropX,m.y-trip.entryY)<.15);
  std::cout<<hz<<" Hz delivery in "<<trip.elapsed<<" seconds, parked at "<<parked.x<<", arrived at "<<m.x<<", "<<m.y<<"\n";
 }
 assert(!StationDelivery::atDoor(141.86,1.1)&&StationDelivery::stairwell(141.86,3.72));
}
