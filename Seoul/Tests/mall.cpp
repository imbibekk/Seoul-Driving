#include "MallWalk.h"
#include <cassert>
#include <iomanip>
#include <iostream>
using namespace Hongdae;
int main(){
 MallWalk stops;
 Motion pawn;
 for(int i=0;i<10;i++){
  pawn.speed=14.;pawn.steer=1.;pawn.walking=false;
  double pitch=stops.next(pawn);
  assert(stops.current==i%2&&pawn.walking&&pawn.speed==0&&pawn.steer==0);
  if(i<2)std::cout<<std::setprecision(15)<<pawn.x<<" "<<pawn.y<<" "<<pawn.heading<<" "<<pitch<<"\n";
 }
 for(double rate:{30.,60.,144.}){
  for(double x:{20.1,22.34,24.8}){
   pawn.x=x;pawn.y=-38.;pawn.heading=-std::acos(-1.)*.5;
   auto allowed=[](double u,double v){return !MallWalk::well(u,v);};
   for(int i=0;i<int(rate);i++)pawn.Step(1./rate,{1.,0.,false,true},allowed);
   assert(pawn.y>=-40.28&&pawn.y< -40.21&&pawn.speed==0.);
   for(int i=0;i<int(rate);i++)pawn.Step(1./rate,{-1.,0.,false,true},allowed);
   assert(pawn.y> -36.);
  }
 }
}
