#pragma once
#include "FootTraffic.h"
namespace Hongdae {
// Index 255 means the pedestrian only needs a body section.
struct StreetWear {
 std::vector<WalkCycle> clips;
 std::vector<uint8_t> assignments;
 const WalkCycle* get(size_t i) const{
  return i<assignments.size()&&assignments[i]<clips.size()?&clips[assignments[i]]:nullptr;
 }
 bool load(const uint8_t* data,size_t bytes,const FootTraffic& crowd){
  WalkReader stream{data,bytes};
  uint32_t magic,n,count;
  if(!stream.take(magic)||magic!=0x31474448u||!stream.take(n)||n==0||n>64)return false;
  StreetWear next;
  next.clips.resize(n);
  for(auto& clip:next.clips){
   if(!clip.read(stream))return false;
   for(auto u:clip.uv)if(!(u>=0.f&&u<=1.f))return false;
  }
  if(!stream.take(count)||count!=crowd.people.size()||!stream.block(next.assignments,count)||stream.left)return false;
  for(size_t i=0;i<count;i++){
   if(next.assignments[i]==255)continue;
   auto* clip=next.get(i);
   const auto& body=crowd.clips[crowd.people[i].cycle];
   if(!clip||clip->model!=body.model||clip->stride!=body.stride||clip->frames!=body.frames)return false;
  }
  *this=std::move(next);
  return true;
 }
};
}
