#include "StationHall.h"
#include "StationSound.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <vector>
int main(){
 using namespace SeoulHall;
 // Two mirror images of the same relay. Check panning, air,
 // the first footfall, the reflected tail and a passing train.
 for(double direction:{-1.,1.}){
  Ambience noise;
  std::int16_t stereo[2048];
  noise.through();noise.stepAt(direction);
  double left=0.,right=0.,quiet=0.,loud=0.;
  for(int i=0;i<64;++i){
   noise.mix(stereo,1024,direction,i<32?0.:1.);
   for(int j=0;j<2048;j++){
    double v=stereo[j];assert(std::abs(v)<32767.);
    if(i<4)(j&1?right:left)+=v*v;
    if(i>=16&&i<32)quiet+=v*v;
    if(i>=48)loud+=v*v;
   }
  }
  assert((right-left)*direction>0.&&quiet>0.&&loud>quiet*4.);
 }
 // Test all five channels in both directions and each physical blocker.
 int samples=0;
 for(int lane=-2;lane<=2;lane++)for(int dir:{-1,1}){
  for(int n=0;n<=2250;++n){
   const double x=dir>0?1.+n*.01:23.5-n*.01;
   assert(SeoulHall::free(x,pitch*lane,.31));++samples;
  }
 }
 for(auto b:{kiosk(1),kiosk(-1),bench(1),bench(-1),fence(1),fence(-1),routeDesk(),gate(0),gate(5),gate(3),post(0),post(1),post(2),post(3)}){
  assert(!SeoulHall::free(b.x,b.y));
  assert(!SeoulHall::free(b.x+.5*b.w+.19,b.y));
 }
 assert(!SeoulHall::free(NAN,0.)&&!SeoulHall::free(2.,INFINITY)&&!SeoulHall::free(end,0.));
 assert(passengers(0,0)==0&&passengers(1200,2500)>1&&passengers(50000,64000)==6);
 Stop key{};Passport p;
 while(std::cin>>key.line>>key.x>>key.y){
  assert(p.visit(key)==1);
  assert(p.visit(key)==2);
 }
 assert(p.size==341&&p.serial==682);
 std::vector<std::uint8_t> buf(p.bytes());
 assert(p.encode(buf.data(),int(buf.size())));
 Passport restored;
 assert(restored.decode(buf.data(),int(buf.size())));
 assert(restored.size==341&&restored.serial==682);
 for(int i=0;i<341;++i){
  assert(restored.lookup(p.entries[i].key)==i);
  assert(restored.entries[i].count==2);
 }
 // Truncation, duplicates, bogus sizes, missing versions, bad totals
 // and invalid coordinates must leave the live passport unchanged.
 for(int i=0;i<p.bytes();i++)assert(!restored.decode(buf.data(),i));
 auto test=[&](int at){auto damage=buf;damage[at]=255;assert(!restored.decode(damage.data(),int(damage.size())));};
 for(int at:{0,7,8,12,19,27,31})test(at);
 std::copy(buf.begin()+12,buf.begin()+32,buf.begin()+32);
 assert(!restored.decode(buf.data(),p.bytes()));
 assert(restored.size==341&&restored.visit(key)==3&&restored.serial==683);
 std::cout<<samples<<" walkway probes, 341 station IDs and "<<p.bytes()<<" truncated saves passed.\n";
}
