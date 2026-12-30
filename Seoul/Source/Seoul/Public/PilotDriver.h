#pragma once
#include "PilotMap.h"
#include "StreetMotion.h"

// Shared steering and longitudinal control for the live car and repeatable surveys.
// The driver has no access to the player's transform or to collision settings.
namespace SeoulPilot {
struct Sensors {
 double gap=1.e6,ceiling=1.e6;
 enum Cause{Clear,Signal,Vehicle,Person,Coach,Obstacle} cause=Clear;
 void limit(double distance,Cause by,double pace=0.){
  distance=std::max(0.,distance);
  // A stopped driver must never initiate a courtesy manoeuvre at a red
  // light just because a pedestrian or a car requests the same hold.
  if(distance>gap||(distance==gap&&by!=Signal))return;
  gap=distance;cause=by;
  ceiling=std::min(ceiling,std::max(0.,pace+.68*(gap-1.85)));
 }
};
struct Controller {
 std::vector<float> limits;
 // Tight one-way access needs a shorter sight target. Ease into the
 // approach before the front overhang enters and unwind on departure.
 std::vector<float> precision;
 // Only retire the leading bumper's stop when the entry phase allowed it.
 // Advancing the signal clock a frame later cannot revoke this entry.
 size_t enteredStops=0;
 template<class Red> void recordEntry(const Path& path,double front,Red red){
  while(enteredStops<path.stops.size()&&path.stops[enteredStops].s<=front){
   if(red(path.stops[enteredStops]))break;
   ++enteredStops;
  }
 }
 double s=0.,errorM=0.,peak=0.,target=0.,remaining=0.,metres=0.,duration=0.;
 int edge=-1,peakEdge=-1;double peakS=0.;XY peakPoint;
 bool arrived=false,offPath=false;
 void begin(const Network& net,const Path& path){
  *this=Controller{};
  remaining=path.length();
  if(path.track.size()<2){offPath=true;return;}
  // Two metre samples. Propagate corner speeds backwards for a comfortable approach.
  int last=int(std::ceil(remaining*.5));
  limits.resize(last+1);
  double next=0.;
  for(int i=last;i>=0;--i){
   double at=2.*i;
   auto sample=path.at(at);
   auto left=path.heading(at-2.75),right=path.heading(at+2.75);
   double k=(right-left).length()/5.5;
   double curve=std::max(3.55,std::sqrt(3.55/std::max(.001,k)));
   double speed=std::min({14.4,net.links[sample.id].speed*.966,curve});
   const auto& road=net.links[sample.id];
   if(road.width<5.)speed=std::min(speed,6.);
   if(road.lanes==1&&(road.flags&~16)==8&&std::abs(road.width-5.76)<.005){
    if(precision.empty())precision.resize(limits.size());
    for(int j=std::max(0,i-9);j<=std::min(last,i+5);++j){
     float strength=float(std::clamp((j<i?9.-(i-j):5.-(j-i))*.25,0.,1.));
     precision[j]=std::max(precision[j],strength);
    }
    speed=std::min(speed,std::clamp(5.4-23.*k,3.15,5.4));
   }
   next=std::min(speed,std::sqrt(next*next+4.*3.15));
   limits[i]=float(next);
  }
 }
 Hongdae::Input command(const Hongdae::Motion& car,const Path& path,const Sensors& surroundings,double dt,double aimShift=0.){
  const Hongdae::Input hold{0.,0.,true};
  if(offPath||arrived||limits.empty()||path.track.size()<2)return hold;
  XY at{car.x,car.y};
  auto near=path.nearest(at,std::max(0.,s-5.),s+16.);
  if(near.id<0||near.score>8.*8.||car.walking){offPath=true;return hold;}
  s=near.s;remaining=path.length()-s;
  edge=path.track[near.id].id;errorM=std::sqrt(near.score);if(errorM>peak){peak=errorM;peakEdge=edge;peakS=s;peakPoint=at;}
  duration+=dt;
  double v=car.speed;
  double gap=(at-path.track.back().p).length();
  if(remaining<2.4&&gap<3.6&&std::abs(v)<.16){arrived=true;return hold;}
  if(remaining<.05&&gap>3.6){offPath=true;return hold;}
  double preview=std::clamp(3.5+v*.485,4.85,10.);
  if(!precision.empty()){
   const double weight=precision[std::min(size_t(s*.5),precision.size()-1)];
   preview+=(std::clamp(2.85+v*.25,3.25,5.5)-preview)*weight;
  }
  auto aim=path.at(s+preview).p-at;
  if(aimShift!=0.)aim=aim+path.heading(s+preview).right()*std::clamp(aimShift,-1.25,1.25);
  XY f{std::cos(car.heading),std::sin(car.heading)};
  double curve=2.*f.det(aim)/std::max(1.,aim.size2());
  double maxAngle=std::min(.52,std::atan(car.wheelbase*car.lateralLimit/std::max(1.,v*v)));
  double steer=std::clamp(std::atan(curve*car.wheelbase)/maxAngle,-1.,1.);
  target=std::min(double(limits[std::min(size_t(s*.5),limits.size()-1)]),surroundings.ceiling);
  // Braking includes the front bumper. At the destination stop the vehicle centre on the pin.
  target*=car.contact.caution();
  const double allowance=std::min(1.,car.contact.braking()/7.);
  target=std::min(target,SeoulRoads::safeVelocity(surroundings.gap,.7,3.1*allowance));
  target=std::min(target,SeoulRoads::safeVelocity(remaining,1.15,2.65*allowance));
  if(remaining<1.25||surroundings.gap<.84)target=0.;
  bool brake=target<.1||v>target+.62;
  double gas=brake?0.:std::clamp(.65*(target-v)+(.28+.004*v*v+car.contact.gravity()+.12*car.contact.wet+.25*car.contact.snow)/4.7,0.,1.);
  return {gas,steer,brake};
 }
};
struct Start {
 Fix road;
 XY pin;
};
struct Catalog {
 std::vector<Start> points;
 Fix goal;
 bool load(const Network& net,const Rules& rules,const uint8_t* bytes,size_t size){
  if(!bytes||size<16)return false;
  size_t pos=0;
  auto i32=[&](){int32_t v;std::memcpy(&v,bytes+pos,4);pos+=4;return int(v);};
  auto f32=[&](){float v;std::memcpy(&v,bytes+pos,4);pos+=4;return double(v);};
  int magic=i32(),n=i32();
  if(magic!=0x31544C50||n<2||n>100000||size!=16+16u*n)return false;
  auto valid=[&](Fix v){return rules.accepts(net,v.id)&&v.s>=0.&&v.s<=net.links[v.id].len+.01;};
  Fix end{i32(),f32()};
  if(!valid(end)||(net.laneAt(end.id,end.s)-campus).length()>12.)return false;
  std::vector<Start> pending;
  for(int j=0;j<n;++j){
   Fix start{i32(),f32()};XY source{f32(),f32()};
   if(!valid(start)||!(source.length()<45000.))return false;
   pending.push_back({start,source});
  }
  points=std::move(pending);goal=end;
  return true;
 }
};
} // namespace SeoulPilot
