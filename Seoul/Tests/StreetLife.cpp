// c++ -std=c++20 -ISource/Seoul/Public Tests/StreetLife.cpp
#include "WalkingPace.h"
#include "CityBus.h"
#include <cassert>
#include <iostream>
#include <cmath>

int main(){
 using namespace SeoulBus;
 const Exchange missing{},empty{0,0,0.},crowd{300,800,0.},wet{300,800,1.};
 assert(missing.pickup()==13.&&missing.drop()==6.);
 assert(empty.pickup()<crowd.pickup()&&empty.drop()<crowd.drop());
 assert(wet.pickup()>crowd.pickup()&&wet.drop()>crowd.drop());
 assert((Exchange{99999,99999,1.}).drop()<=12.5);
 for(int hz:{15,30,60,90,144}){
  const double dt=1./hz;
  for(auto& flow:{missing,empty,crowd,wet}){
   Service b;b.start(30.,65.,88.);b.exchange=flow;
   assert(!b.board());
   for(int i=0;i<180*hz&&b.phase!=Gone;i++){
    b.step(dt,100.,6.,false);
    if(b.doors()>.00001)assert(b.velocity==0.&&b.stopped());
    if(b.phase==Pickup&&!b.aboard&&b.doors()>.99){
     assert(std::abs(b.duration-flow.pickup())<.001);
     assert(b.board());assert(!b.board());
     assert(b.duration>=flow.boardingWork());
    }
    if(b.phase==Drop)assert(!b.aboard&&std::abs(b.duration-flow.drop())<.001);
   }
   assert(b.phase==Gone&&b.count==1);
  }
  SeoulWalking::Step step;
  step.sense(0.,1.,0.,0.,0.);assert(step.factor==1.);
  step.sense(.15,1.,.3,0.,0.);double dry=step.factor;
  step.sense(.15,1.,.3,1.,.6);assert(step.factor<dry&&dry<1.);
  step.sense(200.,0.,12.,1.,1.);assert(step.factor>=.54&&step.grade==0.);
  SeoulWalking::Attention gaze;
  for(int i=0;i<2*hz;i++){
   double prior=gaze.yaw;gaze.advance(dt,1.2,.3,-.12);
   assert(gaze.yaw-prior<=2.5*dt+1.e-8&&gaze.yaw<=.98&&gaze.lean>=-.073);
  }
  assert(gaze.yaw>.979);
  for(int i=0;i<2*hz;i++)gaze.advance(dt,0.,0.,0.);
  assert(std::abs(gaze.yaw)<.001&&std::abs(gaze.lean)<.001);
 }
 std::cout<<"Street life passed at 15-144 Hz, including data gaps and door interlock.\n";
}
