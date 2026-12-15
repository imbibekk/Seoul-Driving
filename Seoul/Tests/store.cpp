#include "PalaceVisit.h"
#include <cassert>
#include <iostream>
#include <iomanip>
#include <fstream>
using namespace Hongdae;
int main(int argc,char** argv){
 std::ofstream data,clip;
 if(argc==3){data.open(argv[1]);clip.open(argv[2]);assert(data&&clip);data<<std::setprecision(10);clip<<std::setprecision(10);}
 for(int hz:{10,15,24,30,60,144}){
  PalaceVisit trip;
  Motion actor;
  trip.start(actor);
  bool saved=false,seen=false;
  double dt=1./hz;
  for(int frame=0;frame<50*hz&&!trip.done&&!trip.failed;++frame){
   if(argc==3){
    data<<hz<<" "<<actor.x<<" "<<actor.y<<" "<<trip.part<<"\n";
    if(hz==24&&frame<216)clip<<actor.x<<" "<<actor.y<<" "<<actor.heading<<" "<<trip.pitch(actor)<<"\n";
   }
   Input keys;
   trip.input(dt,actor,keys,saved);
   saved=false;
   if(trip.capture){
    assert(!seen&&std::abs(actor.x-30.25)<.14&&std::abs(actor.y-trip.aisle)<.14);
    seen=saved=true;
   }
   actor.Step(dt,keys,[](double,double){return true;});
  }
  assert(trip.done&&seen&&std::abs(actor.y-trip.sidewalk)<.14);
  std::cout<<"156 Yanghwa-ro, "<<hz<<" Hz, entry, aisle and return in "<<trip.elapsed<<" s\n";
 }
 Motion stuck;PalaceVisit visit;visit.start(stuck);Input keys;
 for(int i=0;i<550;i++)visit.input(.1,stuck,keys,false);
 assert(visit.failed);
}
