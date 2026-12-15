#include "SidewalkRepair.h"
#include <cassert>
#include <cstdio>
using namespace SeoulRoads;
int main(){
 Path base;base.add({-6,2},0,0);base.add({-1,2},0,0);base.add({10,2},0,0);base.add({10,18},0,0);
 Path route;
 assert(SeoulDetour::fit(base,route,[](XY){return false;})==0&&route.length()==base.length());
 auto obstruction=[](XY p){
  return (p-XY{-1,2}).length()<.52||(p-XY{4.3,2.1}).length()<.72||
    (std::abs(p.x-10.)<1.23&&std::abs(p.y-10.)<3.1);
 };
 int changed=SeoulDetour::fit(base,route,obstruction);
 assert(changed==3&&route.length()>base.length());
 assert(route.track.front().p.x==-6&&route.track.back().p.y==18);
 for(double s=0;s<route.length();s+=.008)assert(!obstruction(route.at(s).p));
 Path sealed;
 assert(SeoulDetour::fit(base,sealed,[](XY p){return std::abs(p.x-8.)<.5;})==-1);
 assert(sealed.track.empty());
 printf("Unobstructed path unchanged, 3 detours, impassable path rejected, %.3f m extra.\n",route.length()-base.length());
}
