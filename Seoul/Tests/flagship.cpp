#include "FlagshipVisit.h"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <cassert>
using namespace Hongdae;
int main(int argc,char** argv){
 assert(argc==2);
 std::ofstream out(argv[1]);out<<std::setprecision(12);
 for(int hz:{10,15,24,30,60,144}){
  FlagshipVisit trip;
  Motion pawn;
  FlagshipVisit::start(pawn);
  const double dt=1./hz;
  int ticks=0,photos=0;
  while(!trip.failed&&!trip.done){
   Input keys;
   trip.tick(dt,pawn,keys,ticks==1);
   if(ticks)--ticks;
   out<<hz<<" "<<pawn.x<<" "<<pawn.y<<" "<<pawn.heading<<" "<<trip.pitch<<" "<<trip.capture<<" "<<trip.part<<"\n";
   if(trip.capture){
    assert(trip.capture==++photos);
    ticks=hz/2;
   }
   pawn.Step(dt,keys,[](double x,double y){return !FlagshipVisit::court(x,y);});
  }
  assert(trip.done&&!trip.failed&&trip.received==2&&photos==2);
  assert(std::hypot(pawn.x-trip.door,pawn.y-trip.street)<.111);
  std::cout<<"151 entry, display, atrium, return "<<hz<<" Hz in "<<trip.elapsed<<" s\n";
 }
 for(int test=0;test<3;++test){
  FlagshipVisit f; Motion pawn;f.start(pawn);
  for(int i=0;i<500&&!f.failed;++i){
   Input k;
   f.tick(.1,pawn,k,false);
   if(test)pawn.Step(.1,k,[](double,double){return true;});
   if(test==2)pawn.walking=false;
  }
  assert(f.failed&&!f.done);
 }
 for(int hz:{10,60,144}){
  Motion pawn;FlagshipVisit::start(pawn);
  pawn.y=-42.5;pawn.x=-16.2;
  for(int tick=0;tick<hz;++tick)pawn.Step(1./hz,{1.,0.,false,true},[](double x,double y){return !FlagshipVisit::court(x,y);});
  assert(pawn.y> -44.01&&pawn.y< -43.8);
 }
}
