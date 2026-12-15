#include "SeoulRoute.h"
#include <fstream>
#include <cassert>
#include <iostream>
int main(){
 using namespace Hongdae;
 std::ifstream data("Content/StreetData/network.csv");
 double x,y,X,Y;int mode;char comma;
 Roads drive,walk;
 while(data>>x>>comma>>y>>comma>>X>>comma>>Y>>comma>>mode){
  walk.Connect({x,y},{X,Y},true);
  if(mode)drive.Connect({x,y},{X,Y},mode==2);
 }
 for(Point target:std::vector<Point>{{-5.28,99.44},{62.49,88.45},{-198.82,355.21},{144.83,3.72}}){
  for(auto* net:{&walk,&drive}){
   auto p=net->Route({-51,-6},target);
   assert(p.size()>=2);double d=0;
   for(size_t i=1;i<p.size();i++)d+=Dist(p[i],p[i-1]);
   assert(d>0&&d<2400);assert(Dist(p.back(),target)<10.);
   std::cout<<(net==&walk?"foot ":"car ")<<"from Exit 9 approach to "<<target.x<<", "<<target.y<<" length "<<d<<" m. End gap "<<Dist(p.back(),target)<<std::endl;
  }
 }
 Roads r;r.Connect({0,0},{100,0},false);
 assert(r.Route({2,0},{75,0}).size()==2);assert(r.Route({75,0},{2,0}).empty());
}
