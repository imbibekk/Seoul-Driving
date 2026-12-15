#include "LaneTour.h"
#include "StreetRecording.h"
#include <cassert>
#include <iomanip>
#include <iostream>
using namespace Hongdae;
int main(){
 for(int rate:{10,15,24,30,60,144}){
  LaneTour tour;Motion pawn;
  const double pitch=LaneTour::arrive(pawn);
  tour.start();
  for(int k=0;k<rate*6;k++){
   assert(tour.active);
   const auto p=tour.sample(tour.elapsed);
   assert(p.fov()>1.0&&p.fov()<1.4&&p.z> -1.5);
   tour.advance(1./rate);
  }
  assert(!tour.active&&tour.elapsed==6.);
  const auto p=tour.sample(6.);
  assert(pawn.walking&&pawn.speed==0&&pitch==p.pitch()&&pawn.heading==p.yaw());
  assert(p.x==pawn.x&&p.y==pawn.y&&std::abs(p.fov()*180./3.141592653589793-78.)<1.e-8);
  WalkingEye eye;
  LaneTour::release(eye);
  const double ground=-3.094517656774;
  assert(std::abs(eye.tick(0.,ground)-p.z)<1.e-9);
  for(int i=0;i<rate;++i){
   const double last=eye.z;
   const double z=eye.tick(1./rate,ground);
   assert(z<=last&&z>=ground+1.65&&last-z<.018);
  }
  assert(std::abs(eye.z-ground-1.65)<.00001);
  tour.start();tour.advance(.12);tour.skip();assert(!tour.active&&tour.elapsed==6.);
  StreetRecording record;record.lane=true;
  int submitted=0,steps=0;
  for(int i=0;i<6000;++i){
   const auto event=record.tick(1./rate,record.waiting&&i%4==0);
   if(event==StreetRecording::Action::Done)break;
   if(event==StreetRecording::Action::Capture)assert(record.frame==submitted++);
   if(event==StreetRecording::Action::Step)++steps;
   assert(event!=StreetRecording::Action::Timeout);
  }
  assert(submitted==144&&steps==143&&record.frame==144);
 }
 for(int i=0;i<=144;++i){
  const auto p=LaneTour::sample(i/24.);
  std::cout<<std::setprecision(12)<<p.x<<" "<<p.y<<" "<<p.z<<" "<<p.u<<" "<<p.v<<" "<<p.w<<" "<<p.mm<<"\n";
 }
}
