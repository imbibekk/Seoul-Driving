#include "CityBus.h"
#include "CityRoutes.h"
#include <cassert>
#include <fstream>
#include <cstdio>
#include <zlib.h>
using namespace SeoulBus;
int main(){
 std::ifstream file("Content/Metro/transit.bin",std::ios::binary);
 uint32_t sz=0;file.read((char*)&sz,4);assert(sz>0&&sz<32000000);
 std::vector<uint8_t> packed(std::istreambuf_iterator<char>(file),{}),raw(sz);
 uLongf n=sz;
 assert(uncompress(raw.data(),&n,packed.data(),packed.size())==Z_OK&&n==sz);
 size_t offset=0;
 auto read=[&](auto v){assert(offset+4<=n);memcpy(&v,raw.data()+offset,4);offset+=4;return v;};
 assert(read(0)==0x53425431);
 int count=read(0),boards=0;double metres=0;assert(count==4340);
 for(int i=0;i<count;i++){
  int points=read(0),signals=read(0);
  float a=read(0.f),b=read(0.f);SeoulRoads::Path lane;
  for(int j=0;j<points;j++)lane.add({read(0.f),read(0.f)},0.,0);
  assert(lane.length()>b+29.&&b-a>=70.&&a>=20.);
  for(int j=0;j<signals;j++)lane.stops.push_back({read(0.f),read(0),read(0)});
  Service ride;ride.start(a,b,lane.length()-.25);assert(!ride.board());
  double dt=i%2?.05:1./24.;
  for(double t=0;t<1200&&ride.phase!=Gone;t+=dt){
   if(ride.phase==Pickup&&ride.doors()>.99&&!ride.aboard){assert(ride.board());boards++;}
   if(ride.doors()>0)assert(!ride.velocity);
   double limit=1.e6;
   for(auto pole:lane.stops){
    double d=pole.s-ride.along-8.4;
    if(d<-.05)continue;
    if(SeoulRoads::lamp(t,pole.group,pole.phase)==SeoulRoads::Lamp::Red)limit=std::max(0.,d);
    break;
   }
   double s=ride.along;
   ride.step(dt,limit,12.7,false);
   assert(ride.along>=s&&ride.along<=s+limit+.0001);
   if(ride.phase==Drop)assert(!ride.aboard&&std::abs(ride.along-b)<.003);
  }
  assert(ride.count==1&&ride.phase==Gone);metres+=b-a;
 }
 assert(offset==n&&count==boards);
 printf("City bus geometry, boarding, signal and exit checks on %d legs, %.0f simulated metres including shared routes\n",count,metres);
}
