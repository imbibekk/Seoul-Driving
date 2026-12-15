#include "SejongWalk.h"
#include <cstdio>
#include <cassert>
using namespace SejongWalk;
int main(){
 int visits=0;
 for(double hz:{15.,24.,30.,60.,90.,120.})for(int slot=0;slot<2;slot++){
  double c=centre(slot);
  for(int dir:{-1,1})for(double dx:{-1.49,-.92,0.,.92,1.49})for(double gap:{1.95,2.5,3.1,4.15}){
   At a{c+dx,1.47-dir*gap};
   assert(!blocked(a,.24));
   Passage p;assert(p.begin(a)&&p.slot==slot&&p.sign==dir);
   assert(!p.begin(a));
   double last=0.;
   while(p.slot>=0){
    At b=p.advance(1./hz);
    auto x=world(b.u,b.d);auto q=local(x.u,x.d);
    assert(std::hypot(q.u-b.u,q.d-b.d)<.00001);
    assert(std::hypot(b.u-a.u,b.d-a.d)*hz<3.);
    double r=std::hypot(b.u-c,b.d-1.47);
    assert(r>.86&&p.angle>=last&&p.angle<=pi);
    if(r<1.01){
     double phase=std::atan2(b.u-c,1.47-b.d)-p.angle;
     assert(std::abs(std::sin(phase))<.001);
    }
    a=b;last=p.angle;assert(p.elapsed<7.);
   }
   assert(!blocked(a,.24)&&nearDoor(a)==slot);visits++;
  }
 }
 for(int k=0;k<5;k++)assert(blocked({(k+.5)*bay,6.65},.24));
 assert(blocked({width*.48,11.4},.24)&&!blocked({width*.48,9.4},.24));
 assert(nearDoor({2.5*bay,-1.})<0);
 for(double d=49;d>=.05;d-=.02)assert(std::abs(rise({1.,d})-rise({1.,d-.02}))<.25);
 printf("%d door transits passed, including both directions, six time steps and obstacle checks\n",visits);
}
