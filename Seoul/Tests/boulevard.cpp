#include "Boulevard.h"
#include <cassert>
#include <iostream>
using namespace SeoulBoulevard;
int main(){
 for(int n=1;n<=8;n++)for(bool one:{true,false}){
  double lane=3.2,half=.5*n*lane;
  double mid=centre(half,n,one);
  if(half>=2.75)assert(std::abs(std::fmod((half+mid)/lane,1.)-.5)<1e-8);
  assert(std::abs(mid)<half);
 }
 for(int fps:{8,15,24,30,60,120})for(int limit=10;limit<=110;limit+=5){
  double dt=1./fps;
  Hongdae::Motion m;m.metropolitan=true;
  auto step=[&](double input,bool brake,bool assist,int posted){
   Hongdae::Input keys;
   keys.drive=throttle(dt,m.speed,input,posted,assist,brake);keys.brake=brake;
   m.Step(dt,keys,[](double,double){return true;});
  };
  for(int k=0;k<12*fps;k++){
   step(1.,false,true,limit);assert(m.speed*3.6<limit+.07);
  }
  assert(m.speed*3.6>std::min(double(limit),86.4)-.15);
  for(int k=0;k<fps;k++)step(1.,false,true,0);
  assert(m.speed*3.6>std::min(double(limit+1),86.39));
  step(-1.,false,true,limit);
  for(int k=0;k<3*fps;k++)step(0.,true,true,limit);
  assert(m.speed==0.);
  step(-1.,false,true,limit);assert(m.speed<0.);
  assert(throttle(dt,0.,1.,limit,false,false)==1.);
 }
 std::cout<<"All lane counts and 126 speed / time step combinations passed.\n";
}
