#include "StreetMotion.h"
#include "CityDynamics.h"
#include <cassert>
#include <cstdio>
using namespace SeoulDynamics;

static double stop(Contact surface,int hz) {
 Hongdae::Motion m;
 m.metropolitan=true;m.x=0.;m.contact=surface;m.speed=15.;
 for(int i=0;i<10*hz;i++) {
  m.Step(1./hz,{0.,0.,true},[](double,double){return true;});
  assert(m.speed>=0.);
 }
 assert(m.speed==0.);
 return m.x;
}
int main(){
 Contact dry{},rain{1.,0.,0.},snow{1.,1.,0.};
 for(int hz:{15,24,30,60,90,144}){
  auto flat=stop(dry,hz),wet=stop(rain,hz),ice=stop(snow,hz);
  assert(flat>9.8&&flat<10.5&&wet>flat*1.20&&ice>wet*1.6);
  assert(stop({0.,0.,.09},hz)<flat&&stop({0.,0.,-.09},hz)>flat);
  assert(snow.lateral(8.,-5.,16.)<rain.lateral(8.,-5.,16.));
  Contact c;
  for(int i=0;i<hz*2;i++)c.observe(-11./hz,-1.1/hz);
  assert(std::abs(c.grade-.1)<.001);
  c.observe(0.,12.);assert(c.grade>.09);
  c.observe(1.,4.);assert(c.grade==0.);
  ViewMotion eye;
  Response queue;
  for(int i=0;i<hz;i++){
   assert(!queue.pause(true,0.,1./hz,5));
   eye.advance(1./hz,13.,-8.,.46,.04,.01);
  }
  assert(eye.yaw>1.7&&eye.roll<-.75&&eye.lean<-.02&&eye.pitch<0.);
  int hold=0;
  while(queue.pause(false,0.,1./hz,5))assert(++hold<hz*2);
  assert(hold/double(hz)>=.37&&hold/double(hz)<1.17);
  double speed=0.,prev=0.;
  for(int i=0;i<hz*5;i++){
   double v=queue.next(speed,12.,100.,1./hz,rain);
   assert(v>=speed&&v<=12.&&queue.acceleration-prev<=4.41/hz);
   speed=v;prev=queue.acceleration;
   eye.advance(1./hz,0.,0.,0.,0.,0.);
  }
  assert(speed>8.&&speed<9.&&std::abs(eye.yaw)<.0001&&std::abs(eye.pitch)<.0001);
  assert(queue.next(speed,0.,.5,1./hz,rain)<speed-5./hz);
  std::printf("%d Hz, 54 km/h to rest dry %.2f m rain %.2f m snow %.2f m\n",hz,flat,wet,ice);
 }
}
