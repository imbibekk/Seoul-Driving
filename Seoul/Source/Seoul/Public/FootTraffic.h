#pragma once
#include <cstddef>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <vector>
#include <utility>

// Logic and pose sampling are shared with the command-line motion tests.
namespace Hongdae {
struct WalkReader {
 const uint8_t* data;size_t left;
 template<class T> bool take(T& item){
  if(left<sizeof(T))return false;
  std::memcpy(&item,data,sizeof(T));data+=sizeof(T);left-=sizeof(T);return true;
 }
 template<class T> bool block(std::vector<T>& dest,size_t n){
  if(n>left/sizeof(T))return false;
  dest.resize(n);
  std::memcpy(dest.data(),data,n*sizeof(T));data+=n*sizeof(T);left-=n*sizeof(T);return true;
 }
};
struct WalkCycle {
 uint32_t model=0,count=0,frames=0;
 float stride=0;
 size_t crown=0;
 double stature=0.;
 double rest(size_t i)const{return xyz[3*((frames-1)*count+i)+2]/12000.;}
 std::vector<float> uv;
 std::vector<uint16_t> triangles;
 std::vector<int16_t> xyz;
 std::vector<int8_t> normals;
 bool read(WalkReader& stream,float maxStride=1.8f){
  uint32_t faces;
  if(!stream.take(model)||model>7||!stream.take(count)||count<100||count>65535||
     !stream.take(faces)||faces<100||faces>60000||!stream.take(frames)||frames!=33||
     !stream.take(stride)||!(stride>.7f&&stride<maxStride))return false;
  if(!stream.block(uv,count*2)||!stream.block(triangles,faces*3)||
     !stream.block(xyz,count*3*frames)||!stream.block(normals,count*3*frames))return false;
  for(auto index:triangles)if(index>=count)return false;
  crown=0;
  for(size_t i=1;i<count;++i)if(rest(i)>rest(crown))crown=i;
  stature=rest(crown);
  return true;
 }
 template<class F> void sample(double phase,F writeVertex,double weight=1.)const{
  const uint32_t cycle=frames-1;
  double f=(phase-std::floor(phase))*cycle;
  uint32_t a=uint32_t(f)%cycle,b=(a+1)%cycle;
  double blend=f-std::floor(f);
  for(uint32_t i=0;i<count;++i){
   size_t v=3*(a*count+i),w=3*(b*count+i);
   auto mix=[&](const auto& data,int axis){
    double g=data[v+axis]+blend*(data[w+axis]-data[v+axis]);
    return weight>=1.?g:g*weight+(1.-weight)*data[3*(cycle*count+i)+axis];
   };
   writeVertex(i,mix(xyz,0)/12000.,mix(xyz,1)/12000.,mix(xyz,2)/12000.,
    mix(normals,0)/127.,mix(normals,1)/127.,mix(normals,2)/127.);
  }
 }
};
struct FootPoint {double x=0,y=0,z=0,angle=0;};
struct FootRoute {
 std::vector<float> points;
 float length=0,pace=0;
 FootPoint at(double s)const{
  size_t n=points.size()/3;
  double f=s/length*n;
  size_t a=size_t(f)%n,b=(a+1)%n;
  double t=f-std::floor(f);
  auto coord=[&](int j){
   return points[a*3+j]+t*(points[3*b+j]-points[a*3+j]);
  };
  auto dir=[&](int j){
   double da=points[3*b+j]-points[3*((a+n-1)%n)+j];
   double db=points[3*((b+1)%n)+j]-points[3*a+j];
   return da+t*(db-da);
  };
  return {coord(0),coord(1),coord(2),std::atan2(dir(1),dir(0))};
 }
};
struct Walker {
 size_t route,cycle;
 double s,phase,speed,delay=0.;
};
struct FootTraffic {
 double time=0.;
 std::vector<WalkCycle> clips;
 std::vector<FootRoute> routes;
 std::vector<Walker> people;
 bool load(const uint8_t* bytes,size_t size){
  WalkReader stream{bytes,size};
  uint32_t magic,numClips,numRoutes;
  if(!stream.take(magic)||magic!=0x31574448u||!stream.take(numClips)||numClips!=5||
     !stream.take(numRoutes)||!numRoutes||numRoutes>64)return false;
  FootTraffic next;
  next.clips.resize(numClips);
  for(auto& c:next.clips)if(!c.read(stream))return false;
  next.routes.resize(numRoutes);
  for(size_t i=0;i<numRoutes;i++){
   auto& route=next.routes[i];
   uint32_t count,walkers;
   if(!stream.take(count)||count<8||count>16000||!stream.take(walkers)||!walkers||walkers>96||
      !stream.take(route.length)||!(route.length>2.f&&route.length<3000.f)||
      !stream.take(route.pace)||!(route.pace>.1f&&route.pace<3.f)||!stream.block(route.points,count*3))return false;
   for(float q:route.points)if(!std::isfinite(q))return false;
   for(uint32_t j=0;j<walkers;++j){
    uint32_t id;float s,phase;
    if(!stream.take(id)||!stream.take(s)||!stream.take(phase)||!(s>=0&&s<route.length&&phase>=0&&phase<1))return false;
    size_t c=0;
    while(c<numClips&&next.clips[c].model!=id)++c;
    if(c==numClips)return false;
    next.people.push_back({i,c,s,phase,route.pace});
   }
  }
  if(stream.left)return false;
  *this=std::move(next);return true;
 }
 void step(double elapsed,double playerX,double playerY,double radius){
  elapsed=std::clamp(elapsed,0.,.15);
  while(elapsed>1e-9){
   double dt=std::min(elapsed,1./60.);elapsed-=dt;time+=dt;
   for(auto& w:people){
    const FootRoute& route=routes[w.route];
    auto p=route.at(w.s);
    double gap=10.;
    for(const auto& other:people)if(other.route==w.route && &other!=&w){
     double lead=other.s-w.s;
     if(lead<0)lead+=route.length;
     gap=std::min(gap,lead-.95);
    }
    double dx=playerX-p.x,dy=playerY-p.y;
    double fx=std::cos(p.angle),fy=std::sin(p.angle);
    if(dx*fx+dy*fy>0&&std::abs(dy*fx-dx*fy)<radius)
     gap=std::min(gap,std::hypot(dx,dy)-radius);
    double desired=std::min(double(route.pace),std::sqrt(3.6*std::max(0.,gap)));
    w.speed=std::clamp(desired,std::max(0.,w.speed-2.4*dt),w.speed+1.65*dt);
    double distance=std::clamp(w.speed*dt,0.,std::max(0.,gap));
    w.s=std::fmod(w.s+distance,route.length);
    w.phase=std::fmod(w.phase+distance/clips[w.cycle].stride,1.);
   }
  }
 }
};
}
