#include "CoachDuty.h"
#include <cassert>
#include <cstdio>
using namespace SeoulDuty;
int main(){
 Path line;for(int i=0;i<=300;i++)line.add({double(i),0},0,0);
 auto clear=[](XY,XY){return true;};
 auto trial=[&](int hz){
  Bus a;a.start(line,0,3);assert(!a.door(4.));
  for(int i=0;i<5*hz;i++)a.drive(line,{0,true},1./hz,200,14,clear);
  assert(a.speed>7&&a.s>19&&a.s<23&&!a.door(a.s));
  for(int i=0;i<hz*3;i++)a.drive(line,{0,false,true},1./hz,200,14,clear);
  assert(a.speed==0.&&a.door(a.s));
  auto x=a.s;
  for(int j=0;j<hz*4;j++){
   a.drive(line,{0,true},1./hz,90,12,clear);a.dwell(1./hz);
   assert(a.s==x&&a.opening()>=0.&&a.opening()<=1.);
   if(j<hz*3)assert(!a.door(x));
  }
  assert(a.door(x));for(int j=0;j<2*hz;j++)a.dwell(1./hz);
  assert(a.stops==1&&a.state==Approach&&a.opening()==0.);
  for(int i=0;i<hz*2;i++)a.drive(line,{.4,true},1./hz,100,14,clear);
  assert(a.p.y>.3&&a.angle>.055);
  for(int i=0;i<hz*5;i++)a.drive(line,{0,true},1./hz,100,12,clear);
  assert(std::abs(a.p.y)<.15&&std::abs(a.angle)<.035);
  for(int j=0;j<8*hz;j++)a.drive(line,{0,true},1./hz,std::max(0.,124.-a.s),13,clear);
  assert(a.s<=124.00001&&a.s>123.84&&a.speed<.02);
  a.reverse=true;
  for(int j=0;j<hz*2;j++)a.drive(line,{0,true},1./hz,0.,12.,clear);
  assert(a.speed< -2.4&&a.s<121.);
  a=Bus{};a.start(line,0,2);a.assist=false;
  for(int i=0;i<hz*5;i++)a.drive(line,{0,true},1./hz,100,13,[](XY q,XY){return q.x<3.;});
  assert(a.speed==0&&a.s<=3.);
  return x;
 };
 for(int hz:{12,20,24,30,60,120})assert(std::abs(trial(hz)-trial(48))<.1);
 puts("Six rates. Throttle, braking, steering recovery, reversing, obstacle, red phase and door interlock OK.");
}
