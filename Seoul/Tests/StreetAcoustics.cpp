#include "StreetAcoustics.h"
#include <cassert>
#include <iostream>

int main(){
 using namespace SeoulAcoustics;
 const double c=celsiusSpeed(20.);
 assert(c>343.&&c<344.&&c>celsiusSpeed(-12.));
 assert(shift(c,0.,0.)==1.&&shift(c,20.,20.)==1.);
 assert(shift(c,12.,-12.)>1.07&&shift(c,-12.,12.)<.94);
 assert(shift(c,10.,0.)>1.&&shift(c,0.,10.)<1.);
 assert(earDelay(c,1.)>12.&&earDelay(c,-1.)==0.);
 assert(spray(0.,1.,0.)==0.&&spray(20.,1.,0.)>spray(20.,1.,1.));
 assert(spray(-15.,1.,0.)>spray(15.,0.,0.));
 double history[4096]{};
 for(int x:{0,4,128,4095}){
  for(double q:{.30,5.,10.,24.,100.}){
   double d=reflection(c,q);
   int head=(x+int(d))&4095;
   history[x]=1.;
   assert(tap(history,head-1,d)==0.);
   double a=tap(history,head,d),b=tap(history,head+1,d);
   assert(std::abs((a+b)-1.)<1.e-12&&std::abs(int(d)+b-d)<1.e-12);
   history[x]=0.;
  }
 }
 std::cout<<"24 kHz stereo delay, pan, speed, wet-road spray and reflections pass. Wall at 10 m: "<<reflection(c,10.)/24.<<" ms\n";
}
