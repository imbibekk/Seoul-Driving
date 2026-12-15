#include "StreetInspection.h"
#include <cassert>
#include <iostream>
#include <fstream>
using namespace Hongdae;
int main(int argc,char** argv){
 std::ofstream route;
 if(argc>1)route.open(argv[1]);
 for(int hz:{10,15,30,60,144}){
  Motion m;StreetInspection trip;
  int shots=0;double delay=0;
  while(trip.elapsed<65&&trip.phase!=StreetInspection::Phase::Done){
   Input keys;
   double dt=1./hz;
   delay-=dt;
   trip.input(dt,m,keys,delay<0,[&](){m.walking=true;m.speed=0;m.y+=1.73;});
   if(trip.capture==3)assert(keys.run&&m.walking&&m.y>=18.&&m.y<19.&&std::abs(m.x+7.72)<.1);
   if(trip.capture==2)assert(std::hypot(m.x+10.52,m.y-4.81)<.241);
   if((trip.phase==StreetInspection::Phase::RedWalk||trip.phase==StreetInspection::Phase::RedFrame)&&argc>1)route<<hz<<' '<<m.x<<' '<<m.y<<'\n';
   if(trip.capture){++shots;assert(shots==trip.capture);delay=.4;}
   m.Step(dt,keys,[&](double x,double y){
    // Posts at the edge of the Exit 9 sidewalk.
    if(m.walking&&std::abs(y+.355)<.35&&std::abs(std::remainder(x,3.))<.35)return false;
    return true;
   });
  }
  assert(trip.phase==StreetInspection::Phase::Done&&shots==4&&trip.chaseSaved&&m.walking);
  assert(std::hypot(m.x+5.28,m.y-99.44)<.221);
 }
 Motion driver;StreetInspection invalid;Input keys;
 for(int k=0;k<500;k++)invalid.input(.1,driver,keys,false,[](){});
 assert(invalid.phase==StreetInspection::Phase::Failed);
 std::cout<<"Standalone review input, brake, Exit 9 to Red Road approach and timeout passed\n";
}
