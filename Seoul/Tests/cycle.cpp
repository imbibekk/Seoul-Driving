#include "CityBicycle.h"
#include <cassert>
#include <cstdio>
using namespace SeoulCycle;
int main(){
 auto go=[](double,double){return true;};
 auto ride=[&](double slope,int hz){
  Bike a;
  for(int i=0;i<hz*5;i++)a.move(1./hz,true,false,0,slope,false,go);
  assert(a.front==a.rear&&a.speed<=10.5);
  assert(std::abs(a.crank-std::fmod(a.metres/(radius*2.23),tau))<1.e-8);
  return a;
 };
 Bike b=ride(0.,60),d=ride(-.08,60);
 assert(ride(.08,60).metres<b.metres&&b.metres<d.metres);
 assert(std::abs(ride(0.,20).metres-ride(0.,120).metres)<.04);
 double pedal=b.crank,prior=b.rear;
 b.move(.1,false,false,1,0,false,go);
 assert(b.crank==pedal&&b.rear!=prior&&b.lean>0&&b.front!=b.rear);
 Bike c=b;
 for(int j=0;j<60;j++){b.move(.05,false,true,0,0,false,go);c.move(.05,false,true,0,0,true,go);}
 assert(!b.speed&&!c.speed&&b.metres<c.metres&&std::abs(b.lean)<.001);
 b.move(.13,true,false,0,0,false,[](double,double){return false;});
 assert(!b.speed&&b.crank==pedal);
 int16_t pcm[4000]{};Bell ring;ring.ring();ring.mix(pcm,4000,b,1.);
 int peak=0;for(auto t:pcm)peak=std::max(peak,std::abs(int(t)));
 assert(peak>3500&&peak<16000);
 puts("Slope, cadence, freewheel, cornering, grip, audio and collision checks passed");
}
