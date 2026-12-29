// clang++ -std=c++20 -ISource/Seoul/Public Tests/ApproachWidths.cpp
#include "CityRoutes.h"
#include <cassert>
#include <iostream>

int main(){
 using namespace SeoulRoads;
 namespace cut=ItaewonSplit;
 int samples=0;
 for(int sign:{1,-1}){
  const XY branch=sign>0?XY{860.387,4217.058}:XY{874.874,4192.768};
  const XY axis=(cut::spine[1]-cut::spine[0]).unit();
  auto side=axis.right()*sign;
  XY previous{};
  for(int i=0;i<=1000;++i){
   const XY p=cut::spine[0]+(branch-cut::spine[0])*(i/1000.);
   const auto lane=cut::section(p,sign);
   assert(lane.half>=1.62&&lane.half<=3.20);
   const double edge=side.dot(lane.p-cut::spine[0])-lane.half;
   assert(edge>7.65&&edge<7.74);
   for(double offset:{-1.6,1.6}){
    XY car=cut::guide(p,sign,offset);
    assert((car-lane.p).length()+.92<lane.half);
    assert(side.dot(car-cut::spine[0])>7.65+.92);
    ++samples;
   }
   if(i)assert((lane.p-previous).length()<.043);
   previous=lane.p;
  }
  auto p=cut::spine[0]+side*5.05;
  assert((cut::approach(p,sign)-cut::section(cut::spine[0],sign).p).length()<1.e-6);
  p=p-axis*61.;
  assert((cut::approach(p,sign)-p).length()<1.e-6);
 }
 assert(cut::side(298135)==0&&cut::side(299207)==0&&cut::surface(122,1)==0);
 std::cout<<samples<<" surface lane poses clear the Itaewon retaining walls and preserve the through links\n";
}
