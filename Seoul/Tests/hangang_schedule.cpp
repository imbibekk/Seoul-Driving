#include "../Source/Seoul/Public/HangangSchedule.h"
#include <cassert>
#include <iostream>
int main(){
 using namespace HangangSchedule;
 int cases=0,transfers=0;
 for(int r=0;r<runs;++r){
  const Journey downstream{7,0,r},upstream{0,7,r};
  assert(upstream.inbound(hub)==724+60*r && downstream.inbound(hub)==762+60*r);
  assert(upstream.finish()==844+60*r && downstream.finish()==822+60*r);
  assert(upstream.minute(4)==791+60*r && downstream.minute(5)==699+60*r);
  for(int a=0;a<count;++a)for(int b=0;b<count;++b){
   Journey trip{a,b,r};
   assert(trip.valid()==(a!=b));
   if(a==b)continue;
   ++cases;
   assert(trip.finish()>trip.depart() && trip.position(trip.depart())==a && trip.position(trip.finish())==b);
   int pause=0;
   for(int j=trip.depart();j<trip.finish();++j){
    int i=trip.position(j);
    double u=trip.fraction(j,i);
    assert(trip.passes(i)&&i!=b&&u>=0.&&u<1.);
    if(trip.changing(j)){assert(i==hub&&u==0.);++pause;}
   }
   assert(pause==(trip.transfer()?18:0));
   transfers+=trip.transfer();
  }
 }
 assert(cases==448&&transfers==160);
 assert((!Journey{2,4,8}.valid()&&!Journey{-1,4,1}.valid()&&!Journey{3,8,1}.valid()));
 std::cout<<"Hangang schedule "<<cases<<" itineraries and "<<transfers<<" changes at Yeouido\n";
}
