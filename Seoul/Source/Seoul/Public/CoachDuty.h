#pragma once
#include "CityRoutes.h"

namespace SeoulDuty {
using SeoulRoads::XY;
using SeoulRoads::Path;
struct Control {
 double turn=0.;
 bool gas=false,brake=false,emergency=false;
};
enum State { Approach, Exchange, Closing, Complete };
struct Bus {
 static constexpr double rear=3.046,axles=6.068,minimum=3.7;
 XY p{},dir{1,0};
 double speed=0,steer=0,s=0,lateral=0,angle=0,elapsed=0,doorTime=0,odometer=0;
 double soft=0,doorError=0,worst=0,peak=0;
 int stops=0,goal=3,harsh=0;
 bool assist=true,reverse=false,hard=false;
 State state=Approach;
 void start(const Path& line,double from,int count){
  *this={};goal=count;s=from;p=line.at(s).p;dir=line.heading(s);
 }
 void measure(const Path& line){
  auto f=line.nearest(p,s-6.,s+6.);
  if(f.id<0)return;
  s=f.s;
  XY u=line.heading(s);
  lateral=u.det(p-line.at(s).p);angle=std::atan2(u.det(dir),u.dot(dir));
  worst=std::max(worst,std::abs(lateral));
 }
 bool aligned(double end)const{
  return state==Approach&&std::abs(speed)<.018&&std::abs(end-s)<=1.48&&std::abs(lateral)<.81&&std::abs(angle)<.141;
 }
 bool door(double end){
  if(aligned(end)){
   state=Exchange;reverse=false;speed=0;doorTime=0;
   doorError+=std::abs(end-s)+1.55*std::abs(lateral);
   return true;
  }
  if(state==Exchange&&doorTime>=minimum){state=Closing;doorTime=0;return true;}
  return false;
 }
 double opening()const{
  if(state==Approach||state==Complete)return 0;
  double v=std::clamp((doorTime-.10)/.81,0.,1.);
  v=v*v*(3.-2.*v);return state==Exchange?v:1.-v;
 }
 bool dwell(double dt){
  if(state==Complete)return false;
  elapsed+=dt;
  if(state==Approach)return false;
  doorTime+=dt;
  if(state!=Closing||doorTime<1.02)return false;
  ++stops;doorTime=0;state=stops==goal?Complete:Approach;
  return true;
 }
 int score()const{return std::max(0,100-int(doorError*6+.5)-harsh*7-int(soft*.72));}
 // Pure pursuit from the rear axle. Manual steering overrides the guide.
 // The path only informs steering and the instruments. It never overwrites the pose.
 double guide(const Path& line)const{
  double reach=7.4+.46*std::abs(speed);
  XY to=line.at(s-rear+reach).p-(p-dir*rear);
  return std::clamp(std::atan2(2.*axles*dir.det(to),std::max(4.,to.size2())),-.58,.58);
 }
 template<class Legal> void drive(const Path& line,Control keys,double dt,double limit,double cap,Legal clear){
  if(state!=Approach||dt<=0)return;
  int steps=std::max(1,int(std::ceil(dt*48.)));dt/=steps;
  double target=assist&&!reverse&&keys.turn==0?guide(line):keys.turn*(reverse?.52:.57/(1.+.21*speed));
  double moved=0;
  for(int i=0;i<steps;i++){
   steer+=std::clamp(target-steer,-.91*dt,.91*dt);
   double v=std::abs(speed);
   double accel=keys.emergency?-6.4:keys.brake?-3.45:keys.gas?1.79-.045*v:-.41-.011*v;
   if(!reverse)accel=std::min(accel,std::max(-5.6,(std::sqrt(3.81*std::max(0.,limit-moved))-v)*5.));
   double top=reverse?2.55:std::clamp(cap,1.,14.8);
   double next=std::max(0.,std::min(v+accel*dt,std::max(v-2.41*dt,top)));
   if(next<.018&&!keys.gas)next=0.;
   double metres=(v+next)*.5*dt;
   if(!reverse&&metres>=limit-moved){metres=std::max(0.,limit-moved);next=0;}
   bool harshNow=(keys.emergency||accel< -4.5)&&v>2.2;
   if(harshNow&&!hard)++harsh;
   hard=harshNow;
   if(metres<1.e-9){speed=0;continue;}
   double dist=reverse?-metres:metres;
   double yaw=dist*std::tan(steer)/axles;
   XY u=dir*std::cos(yaw)+dir.right()*std::sin(yaw);
   XY q=p+(u-dir)*rear+(dir+u)*(.5*dist);
   if(!clear(q,u)){speed=0;break;}
   dir=u;p=q;speed=reverse?-next:next;moved+=metres;odometer+=metres;
   peak=std::max(peak,next);
  }
  measure(line);
  if(std::abs(lateral)>.6||std::abs(speed*speed*std::tan(steer)/axles)>2.4)soft+=dt;
 }
};
}
