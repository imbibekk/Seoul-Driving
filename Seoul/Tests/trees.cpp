#include "TreeWalk.h"
#include <iostream>
#include <cassert>
#include <iomanip>
using namespace Hongdae;
int main(){
 TreeWalk stops;
 Motion pawn;
 for(int k=0;k<9;k++){
  pawn.x=-993;pawn.y=800;pawn.speed=-9.;pawn.walking=false;
  const double pitch=stops.next(pawn);
  assert(stops.current==k%3);
  assert(pawn.speed==0.&&pawn.steer==0.&&pawn.walking);
  const auto& stop=TreeWalk::stops[stops.current];
  assert(pawn.x==stop.x&&pawn.y==stop.y);
  const double heading=pawn.heading;
  assert(std::abs(std::atan2(stop.focusY-stop.y,stop.focusX-stop.x)-heading)<1.e-9);
  if(k<3)std::cout<<std::setprecision(13)<<pawn.x<<" "<<pawn.y<<" "<<heading<<" "<<pitch<<"\n";
  Input input;input.drive=1.;
  for(int step=0;step<30;step++)pawn.Step(1./60.,input,[](double,double){return true;});
  assert(std::hypot(pawn.x-stop.x,pawn.y-stop.y)>.3);
 }
}
