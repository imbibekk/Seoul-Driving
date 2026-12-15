#include "StreetAttention.h"
#include "StreetWear.h"
#include <cassert>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
using namespace Hongdae;
static std::vector<uint8_t> loadBytes(const char* file){
 std::ifstream input(file,std::ios::binary);
 return {std::istreambuf_iterator<char>(input),{}};
}
static double length(double x,double y,double z){
 return std::sqrt(x*x+y*y+z*z);
}
int main(int argc,char** argv){
 auto raw=loadBytes("Content/StreetData/walk.bin");
 auto wardrobe=loadBytes("Content/StreetData/gear.bin");
 FootTraffic crowd;
 StreetWear gear;
 assert(crowd.load(raw.data(),raw.size())&&gear.load(wardrobe.data(),wardrobe.size(),crowd));
 assert(crowd.clips[0].model==0&&gear.clips[0].model==0);
 std::ofstream reference;
 if(argc>1)reference.open(argv[1]);
 reference<<std::setprecision(13);
 // Sweep complete motions including time wrap, and the transition between
 // walking and waiting. Clip 0 is also the station reader's source body.
 size_t checks=0,upper=0;
 for(size_t i=0;i<=crowd.people.size();i++){
  const bool reader=i==crowd.people.size();
  const auto& w=crowd.people[reader?0:i];
  auto& clip=crowd.clips[w.cycle];
  auto& route=crowd.routes[w.route];
  auto* bag=reader?&gear.clips[0]:gear.get(i);
  StreetAttention last{};
  double yaw=0.,pitch=0.;
  for(int k=0;k<1200;k++){
   double t=k/60.;
   double speed=reader?0.:std::clamp(std::abs(t-9.)-1.,0.,1.);
   double phase=reader?0.:std::fmod(w.phase+route.pace*t/clip.stride,1.);
   auto p=route.at(std::fmod(w.s+route.pace*t,route.length));
   auto a=StreetAttention::pose(clip,phase,speed,reader?0:i,t,p,reader);
   if(k){
    assert(std::abs(a.sy-last.sy)<.04&&std::abs(a.sp-last.sp)<.034);
    assert(std::abs(a.shift-last.shift)<.0012);
   }else assert(!a.sy&&!a.sp&&!a.lean&&!a.shift&&!a.rise);
   assert(std::abs(a.sy)<.5&&std::abs(a.sp)<.4);
   yaw=std::max(yaw,std::abs(a.sy));pitch=std::max(pitch,std::abs(a.sp));
   last=a;
   if(k%71!=0)continue;
   double tx=0.,ty=0.,tz=0.;
   double bx=0.,by=0.,bz=0.;
   auto test=[&](const WalkCycle& c){
    c.sample(phase,[&](size_t v,double x,double y,double z,double nx,double ny,double nz){
     const double ox=x,oy=y,oz=z,n=length(nx,ny,nz);
     const double h=c.rest(v);
     a.apply(h,x,y,z,nx,ny,nz);
     assert(std::isfinite(x+y+z+nx+ny+nz));
     if(h<.47)assert(x==ox&&y==oy&&z==oz);
     if(h>=a.high){
      assert(std::abs(length(nx,ny,nz)-n)<1.e-10);
      assert(std::abs(length(x-tx,y-ty,z-tz)-length(ox-bx,oy-by,oz-bz))<1.e-10);
      ++upper;
     }
     ++checks;
    },speed);
   };
   clip.sample(phase,[&](size_t v,double x,double y,double z,double nx,double ny,double nz){
    if(v!=clip.crown)return;
    bx=x;by=y;bz=z;
    a.apply(clip.rest(v),x,y,z,nx,ny,nz);
    tx=x;ty=y;tz=z;
   },speed);
   test(clip);
   if(bag)test(*bag);
  }
  assert(yaw>.04&&pitch>.035);
 }
 // Reproduce individual vertex positions from the exact C++ sequence.
 for(int k=0;k<96;k++){
  if(k%7==0)for(size_t i=0;i<=80;i++){
   bool reader=i==80;
   auto& w=crowd.people[reader?0:i];
   auto& body=crowd.clips[w.cycle];
   auto& route=crowd.routes[w.route];
   double phase=reader?0.:w.phase,speed=reader?0.:w.speed/route.pace;
   auto a=StreetAttention::pose(body,phase,speed,reader?0:i,crowd.time,route.at(w.s),reader);
   for(int s=0;s<2;++s){
    const WalkCycle* clip=s?(reader?&gear.clips[0]:gear.get(i)):&body;
    if(!clip)continue;
    clip->sample(phase,[&](size_t v,double x,double y,double z,double nx,double ny,double nz){
     if(v%701&&v!=clip->crown)return;
     a.apply(clip->rest(v),x,y,z,nx,ny,nz);
     reference<<k<<" "<<i<<" "<<s<<" "<<v<<" "<<x<<" "<<y<<" "<<z<<"\n";
    },speed);
   }
  }
  for(int j=0;j<5;++j)crowd.step(1./120,-51.,-6.,2.36);
 }
 std::cout<<checks<<" vertices checked including "<<upper<<" rigid head and accessory samples\n";
}
