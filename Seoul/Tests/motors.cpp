#include "CitySuspension.h"
#include <cassert>
#include <cstdio>
using namespace SeoulMotor;
int main(){
 for(int i=0;i<6;i++){
  Fit d=hub[i];Motion m;
  m.advance(i,d.radius,0,.1,1.,0.);
  for(double p:m.phase)assert(std::abs(p+1)<1e-8);
  m.advance(i,-d.radius,0,.1,0.,1.);
  for(double p:m.phase)assert(std::abs(p)<1e-8);
  m.advance(i,.2,.13,.12,5,5);
  assert(m.steering[1]>m.steering[0]&&m.steering[0]>0&&m.roll<0);
  assert(m.steering[2]==0&&m.steering[3]==0&&m.phase[2]<m.phase[3]);
  double state=0;
  for(int hz:{24,60,120}){
   Motion b;
   for(int k=0;k<hz;k++)b.advance(i,0.,-.12,1./hz,5.,5.+9./hz);
   assert(b.roll>0&&b.pitch<0);
   if(state)assert(std::abs(b.pitch-state)<.00001);
   state=b.pitch;
   for(int k=0;k<3*hz;k++)b.advance(i,0,0,1./hz,0,0);
   assert(std::abs(b.pitch)+std::abs(b.roll)<1e-7);
  }
 }
 for(int s:{-1,1}){
  Indicator a;a.toggle(s);a.update(.38,-s);assert(!a.armed&&!a.output());
  a.update(.37,s);assert(a.armed&&a.output()==s);
  a.update(.09,0);assert(!a.mode);
  a.toggle(2);a.update(.5,s);a.update(.25,0);assert(a.output()==2);
  a.toggle(2);assert(!a.mode);
 }
 puts("PASS six axle fits, signed motion, steering, damping and signals");
}
