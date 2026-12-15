#include "Crosswalk.h"
#include <cstdio>
#include <cassert>
#include <fstream>
#include <cstdint>
using namespace SeoulWalk;
int main(){
 std::ifstream f("Content/Metro/crossings.bin",std::ios::binary);
 uint32_t magic,count;f.read((char*)&magic,4);f.read((char*)&count,4);
 assert(f&&magic==0x53435731&&count>8000&&count<40281);
 float rec[9];int controlled=0;long completed=0;
 for(unsigned i=0;i<count;i++){
  f.read((char*)rec,sizeof(rec));assert(f);
  for(auto n:rec)assert(std::isfinite(n));
  assert(std::abs(std::hypot(rec[2],rec[3])-1.)<.001);
  double depth=rec[5],a=rec[6],b=rec[7];
  assert(depth>rec[4]+.78&&std::abs(a)>=5.69&&std::abs(b)>=5.69);
  assert(rec[8]==1||rec[8]==2);controlled+=int(rec[8]==2);
  Crossing c;c.controlled=rec[8]==2;
  Commuter p[2];
  p[0].start(-1,depth,a,1.21,4);p[1].start(1,depth,b,1.65,6.1);
  double dt=1./(i%3==0?15:i%3==1?30:90);
  bool slow=false,held=false;int trips=0;
  for(double t=0;t<145&&trips<4;t+=dt){
   c.step(dt,p[0].waiting()&&p[1].waiting(),t>9.,p[0].clear()&&p[1].clear());
   slow|=c.phase==Phase::Slow;held|=c.phase==Phase::Clear;
   if(c.permit())assert(slow&&held&&t>9.6);
   for(auto& q:p){
    auto old=q.state;q.step(dt,depth,a,b,c.permit());
    if(q.state==Stage::Traverse)assert(c.permit()&&std::abs(q.x-q.edge())<.01);
    if(q.state==Stage::Depart&&old==Stage::Traverse){trips++;completed++;}
    assert(std::abs(q.y)<=depth+.001&&q.metres<=q.rate*dt+.0001);
   }
   assert(std::hypot(p[0].x-p[1].x,p[0].y-p[1].y)>1.4);
  }
  assert(trips==4);
 }
 assert(f.peek()==EOF);
 for(int s:{-1,1}){
  assert(Crossing::gap(23*s,2,-s,0,8,10,false)>17);
  assert(Crossing::gap(23*s,2,-s,0,8,10,false)<18);
  assert(Crossing::gap(23*s,15,-s,0,8,10,false)>100);
  assert(Crossing::gap(23*s,0,s,0,8,10,false)>100);
 }
 printf("%u connected crossings including %d signal tags, %ld traversals, two-way separation and clearance checks passed\n",count,controlled,completed);
}
