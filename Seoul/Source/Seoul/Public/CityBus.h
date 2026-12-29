#pragma once
#include <cmath>
#include <algorithm>

namespace SeoulBus {
enum Phase { Inbound, Pickup, Running, Drop, Leaving, Gone };
// 2025 OA-12913 contains monthly counts by hour, not measured doors-open
// durations or a timetable. Line boardings and total stop exits have
// different denominators. Keep each separate, never invent a trip manifest.
struct Exchange {
 int boardPerHour=-1,exitAtStopPerHour=-1;
 double wet=0.;
 double boardingWork()const{
  if(boardPerHour<0)return 0.;
  const double load=std::sqrt(std::min(400.,double(boardPerHour)));
  return std::clamp(4.6+.57*load+wet*.74,4.6,16.);
 }
 double pickup()const{
  // Keep a reasonable interaction window for a player approaching on foot.
  return boardPerHour<0?13.:std::clamp(6.2+boardingWork(),10.8,22.);
 }
 double drop()const{
  if(exitAtStopPerHour<0)return 6.;
  return std::clamp(4.95+.237*std::sqrt(double(exitAtStopPerHour))+.58*wet,4.95,12.5);
 }
};
struct Service {
 Exchange exchange;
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
  aboard=true;
  // A player tapping in must not close the door on the rest of the line.
  duration=std::min(duration,std::max(dwell+2.6,exchange.boardingWork()));return true;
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
  duration=pickup?exchange.pickup():exchange.drop();
  if(!pickup){count++;if(!onward||bell)aboard=false;}
 }
};
}
