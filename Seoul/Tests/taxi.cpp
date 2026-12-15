#include "SeoulTaxi.h"
#include <cassert>
using namespace SeoulTaxi;
int main(){
 for(int i=0;i<3;i++){
  Meter m;m.band=i;m.begin();
  assert(m.amount()==(i==0?4800:i==1?5800:6700));
  assert(!m.accept(8,0,1,0)&&!m.accept(0,1,1,0)&&!m.accept(0,0,-1,0));
  assert(m.accept(2,0,1,0));m.step(2,59);
  m.tick(1,1600,10,10,true);assert(m.amount()==m.base());
  m.tick(1,1731,10,10,true);m.tick(1,500,10,10,true);
  assert(m.amount()==m.base()+100+20*i);
  m.tick(.1,1800,10,0,false);assert(m.rating()==4);
  m.tick(30,1731,0,0,true);assert(m.amount()==m.base()+200+40*i);
  assert(!m.accept(2,0,1,23)&&m.accept(2,0,1,0));
  m.step(2,59);m.step(2,59);
  assert(m.completed==1&&m.served[59]&&m.earnings==m.amount());
  m.begin();assert(m.completed==1&&m.shocks==0&&m.slow==0);
 }
}
