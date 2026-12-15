#include "FootTraffic.h"
#include "StreetWear.h"
#include "StreetAttention.h"
#include "StreetTraffic.h"
#include "StreetMotion.h"
#include <cassert>
#include <iostream>
#include <fstream>
#include <string>
#include <iomanip>
#include <iterator>
using namespace Hongdae;

void review(FootTraffic crowd,const char* dest,const char* drive){
 std::ofstream log(dest);
 std::ofstream bus(std::string(dest)+".bus");
 assert(bus.good());bus<<std::setprecision(12);
 std::ofstream poses(std::string(dest)+".poses");
 assert(poses.good());poses<<std::setprecision(12);
 auto write=[&](const StreetAttention& a){
  poses<<a.px<<" "<<a.py<<" "<<a.pz<<" "<<a.low<<" "<<a.high<<" "<<a.cy<<" "<<a.sy<<" "
       <<a.cp<<" "<<a.sp<<" "<<a.lean<<" "<<a.shift<<" "<<a.rise<<"\n";
 };
 assert(log.good());log<<std::setprecision(10);
 std::ifstream file("Content/StreetData/traffic.csv");
 std::string name;
 std::vector<Vehicle> fleet;
 while(std::getline(file,name,',')){
  double x,y,v,d;char sep;
  assert(file>>x>>sep>>y>>sep>>v>>sep>>d);
  file.ignore(100,'\n');
  fleet.emplace_back(x,y,v,d);
 }
 SignalClock lights;
 Motion car;
 std::ofstream player;
 if(drive){player.open(drive);assert(player.good());player<<std::setprecision(10);}
 for(int frame=0;frame<240;frame++){
  if(drive)player<<car.x<<" "<<car.y<<" "<<car.heading<<" "<<car.speed<<"\n";
  for(const auto& w:crowd.people){
   auto p=crowd.routes[w.route].at(w.s);
   write(StreetAttention::pose(crowd.clips[w.cycle],w.phase,w.speed/crowd.routes[w.route].pace,
                                &w-crowd.people.data(),crowd.time,p));
   log<<crowd.clips[w.cycle].model<<" "<<p.x<<" "<<p.y<<" "<<p.z<<" "<<p.angle<<" "<<w.phase<<" "<<w.speed/crowd.routes[w.route].pace<<"\n";
  }
  assert(crowd.clips[0].model==0);
  write(StreetAttention::pose(crowd.clips[0],0.,0.,0,crowd.time,{},true));
  for(const auto& v:fleet)if(v.bus())bus<<v.wheel<<" "<<v.doorAngle()<<"\n";
  for(auto& v:fleet)log<<"-1 "<<v.x<<" "<<v.y<<" "<<int(lights.state(0))<<" "<<int(lights.state(1))<<" "<<v.velocity<<" "<<v.braking<<"\n";
  for(int j=0;j<5;j++){
   if(drive)car.Step(1./120,{car.speed<9.15?1.:0.,0.,false,false},[](double,double){return true;});
   crowd.step(1./120,car.x,car.y,2.36);
   for(auto& v:fleet){
    double gap=v.gap(car.x,car.y,2.32,1.);
    for(auto& other:fleet)if(&other!=&v)gap=std::min(gap,v.gap(other.x,other.y,other.halfLength(),other.halfWidth()));
    v.advance(1./120,std::min(gap,v.signalGap(lights)));
   }
   lights.advance(1./120);
  }
 }
}
int main(int argc,char** argv){
 std::ifstream f("Content/StreetData/walk.bin",std::ios::binary);
 std::vector<uint8_t> data(std::istreambuf_iterator<char>(f),{});
 FootTraffic crowd;
 assert(crowd.load(data.data(),data.size()));
 assert(!crowd.load(data.data(),data.size()-1));
 assert(crowd.people.size()==80&&crowd.routes.size()==11&&crowd.clips.size()==5);
 StreetWear gear;
 std::ifstream g("Content/StreetData/gear.bin",std::ios::binary);
 std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(g),{});
 assert(gear.load(bytes.data(),bytes.size(),crowd));
 assert(!gear.load(bytes.data(),bytes.size()-1,crowd));
 bytes[bytes.size()-crowd.people.size()]=254;
 assert(!gear.load(bytes.data(),bytes.size(),crowd));
 size_t equipped=0;
 for(size_t i=0;i<crowd.people.size();++i)if(gear.get(i))++equipped;
 assert(equipped==44&&gear.clips.size()==9);
 for(const auto& c:gear.clips){
  for(double weight:{0.,.38,1.})for(int k=0;k<64;k++){
   c.sample(k/64.,[&](size_t,double x,double y,double z,double nx,double ny,double nz){
    assert(std::isfinite(nx+ny+nz)&&std::abs(x)<.38&&std::abs(y)<.26&&z>.87&&z<1.85);
   },weight);
  }
 }
 std::cout<<equipped<<" walkers wear fitted accessories with phase and stop blending checked"<<std::endl;
 if(argc>1)review(crowd,argv[1],argc>2?argv[2]:nullptr);
 for(const auto& c:crowd.clips){
  for(int k=0;k<64;k++){
   double zmin=5.,zmax=0.;
   c.sample(k/64.,[&](size_t,double x,double y,double z,double nx,double ny,double nz){
    assert(std::isfinite(nx+ny+nz)&&std::abs(x)<.8&&std::abs(y)<.6);
    zmin=std::min(zmin,z);zmax=std::max(zmax,z);
   });
   assert(zmin<.007&&zmin>=0&&zmax>1.52&&zmax<1.91);
  }
 }
 for(int hz:{30,60,144}){
  auto sim=crowd;
  for(int t=0;t<160*hz;++t)sim.step(1./hz,-51.,-6.,2.36);
  for(size_t i=0;i<sim.people.size();++i){
   const auto& p=sim.people[i];const auto& r=sim.routes[p.route];
   double expected=crowd.people[i].s+160.*r.pace;
   assert(std::abs(p.s-std::fmod(expected,r.length))<1.e-5);
   auto now=r.at(p.s);
   assert(std::isfinite(now.x+now.y+now.z+now.angle));
   double step=160.*r.pace/sim.clips[p.cycle].stride;
   assert(std::abs(p.phase-std::fmod(crowd.people[i].phase+step,1.))<1.e-5);
  }
 }
 auto& first=crowd.people.front();
 for(int k=0;k<200;k++)crowd.step(.05,-12.,5.36,.78);
 auto waiting=crowd.routes.front().at(first.s);
 assert(first.speed<.001&&waiting.x< -12.74&&waiting.x> -12.83);
 for(int k=0;k<100;k++)crowd.step(.05,0.,0.,.78);
 assert(crowd.routes.front().at(first.s).x> -9.);
 std::cout<<"80 walkers, 160 seconds at 30/60/144 Hz, foot contact, route loops and stop/resume passed\n";
}
