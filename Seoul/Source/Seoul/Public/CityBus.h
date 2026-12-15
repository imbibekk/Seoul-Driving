#pragma once
#include <cmath>
#include <algorithm>

namespace SeoulBus {
enum Phase { Inbound, Pickup, Running, Drop, Leaving, Gone };
struct Service {
 Phase phase=Gone;
 double along=0,velocity=0,dwell=0,duration=0,first=0,last=0,end=0,travel=0;
 bool aboard=false,bell=false;
 int count=0;
 void start(double a,double b,double tail){
  *this={};first=a;last=b;end=tail;along=std::max(0.,a-23.);velocity=6.;phase=Inbound;
 }
 void connect(double a,double b,double tail){
  first=a;last=b;end=tail;along=a;phase=Running;
 }
 bool stopped()const{return phase==Pickup||phase==Drop;}
 double doors()const{
  if(!stopped())return 0.;
  double t=std::clamp((std::min(dwell,duration-dwell)-.15)/.82,0.,1.);
  return t*t*(3.-2.*t);
 }
 bool board(){
  if(phase!=Pickup||doors()<.98||aboard)return false;
  aboard=true;duration=std::min(duration,dwell+2.6);return true;
 }
 double target()const{return phase==Inbound?first:phase==Leaving?end:last;}
 void step(double dt,double clearance,double cap,bool onward){
  if(phase==Gone)return;
  if(stopped()){
   dwell+=dt;
   if(dwell>=duration){
    phase=phase==Pickup||aboard?Running:Leaving;
    dwell=0;
   }
   return;
  }
  double gap=std::max(0.,std::min(target()-along,clearance));
  double desired=std::min(cap,std::sqrt(3.46*gap));
  double speed=std::clamp(desired,std::max(0.,velocity-3.9*dt),velocity+1.69*dt);
  double moved=std::min(gap,dt*(velocity+speed)*.5);
  along+=moved;travel+=moved;velocity=moved>=gap?0:speed;
  if(target()-along>.002)return;
  if(phase==Leaving){phase=Gone;return;}
  bool pickup=phase==Inbound;
  phase=pickup?Pickup:Drop;dwell=velocity=0;
  duration=pickup?13.:6.;
  if(!pickup){count++;if(!onward||bell)aboard=false;}
 }
};
}
