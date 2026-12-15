#include "StreetRecording.h"
#include "HotelTour.h"
#include <cassert>
#include <iomanip>
#include <iostream>
using namespace Hongdae;
int main(int argc,char**){
 using Event=StreetRecording::Action;
 for(bool station:{false,true})for(int rate:{10,24,60,144}){
  StreetRecording record;record.exit9=station;
  int shots=0,steps=0,wait=0;
  for(int k=0;k<40000;++k){
   const auto action=record.tick(1./rate,record.waiting&&++wait==5);
   assert(action!=Event::Timeout);
   if(action==Event::Capture){assert(record.frame==shots);shots++;wait=0;}
   if(action==Event::Step){steps++;assert(steps==shots);}
   if(action==Event::Done)break;
  }
  assert(shots==(station?96:192)&&steps==shots-1&&record.frame==shots);
 }
 StreetRecording stalled;
 for(int k=0;k<110;++k)stalled.tick(.5,false);
 assert(stalled.tick(.5,false)==Event::Timeout&&stalled.frame==0);
 HotelTour tour;
 for(int hz:{10,15,24,30,60,144}){
  tour.start();
  for(int i=0;i<8*hz;++i){
   assert(tour.active);
   const auto view=HotelTour::sample(tour.elapsed+1e-10);
   assert(view.fov()>1.24&&view.fov()<1.51&&view.pitch()>0.);
   tour.advance(1./hz);
  }
  assert(!tour.active&&tour.elapsed==8.);
 }
 tour.start();tour.advance(.25);tour.skip();assert(!tour.active&&tour.elapsed==8.);
 Motion car;car.speed=12.;
 const double pitch=HotelTour::arrive(car);
 const auto end=HotelTour::sample(8.);
 assert(car.walking&&car.speed==0&&car.heading==end.yaw()&&car.x==end.x&&car.y==end.y);
 assert(pitch==end.pitch()&&std::abs(end.fov()*180./3.141592653589793-78.)<.01);
 std::cout<<std::setprecision(14);
 for(int i=0;i<(argc>1?96:193);i++){
  const auto p=argc>1?StreetRecording::sidewalk(i):HotelTour::sample(i/24.);
  std::cout<<p.x<<" "<<p.y<<" "<<p.z<<" "<<p.u<<" "<<p.v<<" "<<p.w<<" "<<p.mm<<"\n";
 }
}
