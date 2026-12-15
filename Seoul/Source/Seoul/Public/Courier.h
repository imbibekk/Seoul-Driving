#pragma once
#include "FootTraffic.h"
#include <array>

namespace Hongdae {
// One indexed character section per material. Both speeds have the same UVs
// and the last frame of each sequence stores the stationary pose.
struct CourierSet {
 std::array<WalkCycle,4> clips;
 std::vector<uint32_t> soles;
 bool loaded=false;
 bool load(const uint8_t* data,size_t length){
  WalkReader in{data,length};
  uint32_t magic;
  if(!in.take(magic)||magic!=0x31504448u)return false;
  CourierSet next;
  for(int k=0;k<4;k++){
   auto& clip=next.clips[k];
   if(!clip.read(in,3.1f)||clip.model!=uint32_t(k/2))return false;
   if(k%2){
    const auto& walk=next.clips[k-1];
    if(clip.uv!=walk.uv||clip.triangles!=walk.triangles)return false;
   }
   if(std::abs(clip.stride-(k%2?2.94f:1.47f))>.0001f)return false;
  }
  if(in.left)return false;
  const auto& body=next.clips[0];
  for(uint32_t i=0;i<body.count;i++){
   if(body.xyz[3*((body.frames-1)*body.count+i)+2]<2400)next.soles.push_back(3*i+2);
  }
  if(next.soles.empty())return false;
  next.loaded=true;
  *this=std::move(next);return true;
 }
 template<class Writer>
 void pose(int section,double phase,double amount,double running,Writer write) const {
  const auto& a=clips[section*2];const auto& b=clips[section*2+1];
  const auto period=a.frames-1;
  const double key=(phase-std::floor(phase))*period;
  const uint32_t first=uint32_t(key)%period;
  const uint32_t second=(first+1)%period;
  const double t=key-std::floor(key);
  const size_t step=3*a.count;
  // Linear blending can lift the heel before the toe makes contact.
  // Measure the lowest interpolated sole, preserving the flight of a sprint.
  double low=1.e9;
  const auto& walkZ=clips[0].xyz;
  const auto& runZ=clips[1].xyz;
  const size_t bodyStep=3*clips[0].count;
  for(auto k:soles){
   auto z=[&](const auto& data){
    size_t i=bodyStep*first+k,j=bodyStep*second+k;
    return data[i]+t*(data[j]-data[i]);
   };
   low=std::min(low,(1.-amount)*walkZ[period*bodyStep+k]+amount*((1.-running)*z(walkZ)+running*z(runZ)));
  }
  const double ph=std::fmod(key/period,.5);
  const double air=ph>.29?std::sin(3.141592653589793*(ph-.29)/.21):0.;
  const double fix=.033*air*air*running*amount-low/12000.;
  for(uint32_t i=0;i<a.count;i++){
   auto component=[&](const auto& walk,const auto& run,int j){
    size_t k=i*3+j,one=step*first+k,two=step*second+k;
    const double v=walk[one]+t*(walk[two]-walk[one]);
    const double u=run[one]+t*(run[two]-run[one]);
    return (1-amount)*walk[period*step+k]+amount*(v+running*(u-v));
   };
   auto pos=[&](int j){return component(a.xyz,b.xyz,j)/12000.;};
   auto normal=[&](int j){return component(a.normals,b.normals,j)/127.;};
   write(i,pos(0),pos(1),pos(2)+fix,normal(0),normal(1),normal(2));
  }
 }
};
struct Stride {
 double phase=0.,amount=0.,running=0.;
 void advance(double dt,double distance,bool sprint){
  double secs=std::clamp(dt,0.,.15);
  bool moving=std::abs(distance)>.000001;
  amount=std::clamp(amount+(moving?8.:-6.)*secs,0.,1.);
  running=std::clamp(running+((sprint&&distance>0)?6.:-7.)*secs,0.,1.);
  if(!moving)return;
  phase+=distance/(1.47*(1.+running));
  phase-=std::floor(phase);
 }
};
struct FollowEye {
 double x,y,z,yaw,pitch,fov;
};
// The pawn owns its no-collision traffic meshes. The world sweep ignores them,
// so intersect the camera segment against inflated local vehicle bounds.
struct VehicleVolume {
 double x,y,z,heading,length,width,height;
 bool outside(double px,double py,double margin)const{
  const double u=std::cos(heading),v=std::sin(heading);
  return std::abs((px-x)*u+(py-y)*v)>=length+margin||
         std::abs((py-y)*u-(px-x)*v)>=width+margin;
 }
 double clearArm(double px,double py,double pz,FollowEye end,double radius=.17)const{
  if(std::abs(x-px)>length+width+8.||std::abs(y-py)>length+width+8.)return 1.;
  const double u=std::cos(heading),v=std::sin(heading);
  const double dx=end.x-px,dy=end.y-py;
  double enter=0,leave=1;
  auto cross=[&](double start,double delta,double extent){
   extent+=radius;
   if(std::abs(delta)<1.e-9)return std::abs(start)<=extent;
   double first=(-extent-start)/delta,last=(extent-start)/delta;
   if(first>last)std::swap(first,last);
   enter=std::max(enter,first);leave=std::min(leave,last);
   return enter<=leave;
  };
  if(!cross((px-x)*u+(py-y)*v,dx*u+dy*v,length)||
     !cross((py-y)*u-(px-x)*v,dy*u-dx*v,width)||
     !cross(pz-z-height*.5,end.z-pz,height*.5))return 1.;
  return std::max(0.,enter-.015);
 }
};
struct FollowCamera {
 double arm=1.,reveal=0.;
 // Ease back from a stopped courier facing Exit 8. Mouse input, resumed
 // movement, photo mode or a change of heading returns the normal lens.
 void settle(double dt,bool show){
  reveal=std::clamp(reveal+(show?1.05:-2.45)*std::clamp(dt,0.,.15),0.,1.);
 }
 bool visible=true;
 double lift=1.29;
 static constexpr double rad=.017453292519943295;
 static FollowEye desired(double x,double y,double z,double yaw,double pitch,double run,double revealTime=0.){
  const double wide=revealTime*revealTime*(3.-2.*revealTime);
  const double angle=std::clamp(pitch-7.3+9.3*wide,-53.,21.)*rad;
  const double length=3.96+run*.25+3.21*wide;
  const double back=length*std::cos(angle);
  return {x-back*std::cos(yaw)-(.54+.5*wide)*std::sin(yaw),y-back*std::sin(yaw)+(.54+.5*wide)*std::cos(yaw),
   z+1.29-length*std::sin(angle),yaw,angle,70.+4.*run+6.*wide};
 }
 // Compress immediately on a hit and ease back once the path clears.
 FollowEye place(double dt,FollowEye full,double x,double y,double z,double fraction){
  const double allowed=std::clamp(fraction,0.,1.);
  arm=allowed<arm?allowed:allowed+(arm-allowed)*std::exp(-9.*std::max(dt,0.));
  visible=arm>(visible?.255:.31);
  full.x=x+(full.x-x)*arm;full.y=y+(full.y-y)*arm;
  full.z=z+lift+(full.z-z-lift)*arm;
  return full;
 }
};
}
