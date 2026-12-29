#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// A playable local representation of a metro concourse. Dimensions are
// modelled in metres. Entrance coordinates, stations, service edges and
// hourly totals come from the transit readers, never from this layout.
namespace SeoulHall {
inline constexpr double end=25.4,side=6.08,bar=12.25,pitch=1.54;
inline constexpr int ways=5;
struct Box {
 double x,y,w,d;
 bool contains(double a,double b,double r)const{
  const double dx=std::max(0.,std::abs(x-a)-w*.5),dy=std::max(0.,std::abs(y-b)-d*.5);
  return dx*dx+dy*dy<=r*r;
 }
};
inline constexpr Box gate(int k){return {bar,pitch*(k-2.5),1.93,.276};}
inline constexpr Box fence(int sign){return {bar,sign*(side+2.5*pitch)*.5,.113,side-2.5*pitch};}
inline constexpr Box post(int k){return {k<2?5.26:19.53,k%2?3.84:-3.84,.696,.696};}
inline constexpr Box kiosk(int sign){return {8.61,sign*(side-.405),3.03,.81};}
inline constexpr Box bench(int sign){return {16.54,sign*(side-.491),3.12,.934};}
inline constexpr Box routeDesk(){return {end-.64,0.,1.28,4.62};}
inline bool free(double x,double y,double r=.266){
 if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(r)||r<=0.||x<r||x>end-r||std::abs(y)>side-r)return false;
 if(Box{end-.39,0.,.80,6.67}.contains(x,y,r))return false;
 for(int k=0;k<=ways;k++)if(gate(k).contains(x,y,r))return false;
 for(int k=0;k<4;k++)if(post(k).contains(x,y,r))return false;
 for(int sign:{1,-1})if(fence(sign).contains(x,y,r)||kiosk(sign).contains(x,y,r)||bench(sign).contains(x,y,r))return false;
 return !routeDesk().contains(x,y,r);
}
inline constexpr unsigned stripes[]={0x25394d,0x135298,0x148c4f,0xe37620,0x24a3d4,0x8853ab,0xa66132,0x637d25,0xe04782,0xb3995b};
inline int passengers(int boarding,int leaving){
 int count=std::max(0,boarding)+std::max(0,leaving);
 return count?std::clamp(int(1.+std::sqrt(double(count))*.068),1,6):0;
}
// Explicit little-endian fields. Station identity includes the line and
// projected platform centre, since some interchange names and codes repeat.
struct Stop {
 int line,x,y;
 bool operator==(const Stop& b)const{return line==b.line&&x==b.x&&y==b.y;}
};
struct Visit {
 Stop key{};
 int count=0,sequence=0;
};
struct Passport{
 static constexpr int capacity=341;
 std::array<Visit,capacity> entries{};
 int size=0,serial=0;
 static constexpr int head=12,step=20;
 int lookup(Stop key)const{
  for(int i=0;i<size;++i)if(entries[i].key==key)return i;
  return -1;
 }
 static bool valid(Stop key){
  return key.line>0&&key.line<=9&&key.x>=-350000&&key.x<=350000&&key.y>=-350000&&key.y<=350000;
 }
 int visit(Stop key){
  if(!valid(key)||serial>=99999999)return 0;
  int id=lookup(key);
  if(id<0){
   if(size>=capacity)return 0;
   id=size++;entries[id].key=key;
  }
  entries[id].sequence=++serial;
  return ++entries[id].count;
 }
 int bytes()const{return head+size*step;}
 bool encode(std::uint8_t* out,int len)const{
  if(!out||len!=bytes())return false;
  auto push=[&](std::uint32_t value){for(int i=0;i<4;i++){*out++=std::uint8_t(value);value>>=8;}};
  push(0x314c4853u);push(size);push(serial);
  for(int i=0;i<size;i++){
   const auto& r=entries[i];
   push(r.key.line);push(r.key.x+350000);push(r.key.y+350000);push(r.count);push(r.sequence);
  }
  return true;
 }
 bool decode(const std::uint8_t* in,int len){
  if(!in||len<head||len>head+capacity*step)return false;
  auto pop=[&](){
   std::uint32_t v=0;
   for(unsigned i=0;i<4;i++)v|=std::uint32_t(*in++)<<(8*i);
   return v;
  };
  if(pop()!=0x314c4853u)return false;
  const auto n=pop(),total=pop();
  if(n>capacity||total>99999999u||len!=int(head+n*step))return false;
  Passport next;
  std::uint64_t sum=0;
  bool latest=!n;
  for(unsigned i=0;i<n;++i){
   auto line=pop(),x=pop(),y=pop(),c=pop(),s=pop();
   if(line>9||x>700000||y>700000||c==0||c>s||s>total)return false;
   Stop key{int(line),int(x)-350000,int(y)-350000};
   if(!valid(key)||next.lookup(key)>=0)return false;
   for(int j=0;j<next.size;j++)if(next.entries[j].sequence==int(s))return false;
   next.entries[next.size++]={key,int(c),int(s)};
   latest|=s==total;sum+=c;
  }
  if(!latest||sum!=total)return false;
  next.serial=int(total);*this=next;return true;
 }
};
}
