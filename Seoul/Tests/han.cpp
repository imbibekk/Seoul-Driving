#include "HanBoat.h"
#include <cassert>
#include <iostream>
int main(){
 for(int fps:{8,15,24,30,60,120}){
  Han::Helm h;double x=0,y=0;int impacts=0;
  auto update=[&](double gas,double wheel){
   for(double left=1./fps;left>1.e-9;left-=.025){
    double dt=std::min(left,.025);h.step(dt,gas,wheel,-1.);
    if(!h.move(x,y,h.v*dt*std::cos(h.yaw),h.v*dt*std::sin(h.yaw),[](double a,double b){return a<30.&&a>-30.&&std::abs(b)<60.;}))++impacts;
    assert(x<30&&std::abs(y)<60&&h.v<=14&&h.v>=-4&&std::abs(h.heel)<16.);
   }
  };
  for(int i=0;i<6*fps;i++)update(1.,0.);
  assert(impacts&&x>29.6&&h.impact>0);
  for(int i=0;i<4*fps;i++)update(-1.,.36);
  assert(x<21.&&y>1.&&h.v<0.&&h.impact==0.);
  for(int i=0;i<5*fps;i++)update(1.,1.);
  assert(std::abs(h.yaw)>.3&&h.odometer>44.);
 }
 for(int x=-16000;x<18000;x++)assert(std::abs(Han::surface(x)-Han::surface(x+1))<.001);
 std::cout<<"Han helm, drag, shoreline, reverse, rudder and water surface passed.\n";
}
