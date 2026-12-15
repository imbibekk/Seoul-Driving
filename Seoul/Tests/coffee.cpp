#include "CoffeePlan.h"
#include <cassert>
#include <iostream>
int main(){
 using namespace SeoulCoffee;
 for(int i=0;i<25;i++){
  for(double dx:{-.59,-.3,0.,.3,.59})
   for(int step=-310;step<=409;step++)assert(!solid(dx,step*.01,.24,i));
  for(double r:{.12,.24,.33}){
   assert(solid(0,4.345,r,i)&&solid(1.23,.1,r,i));
   for(int s:{-1,1}){
    for(double y:{1.43,3.39}){
     assert(solid(2.24*s,y,r,i));
     assert(solid(1.566*s,y,r,i));
     assert(solid(2.914*s,y,r,i));
    }
    assert(solid(3.246*s,i%2?.436:4.078,r,i));
    assert(solid(3.56*s,2.47,r,i));
   }
  }
  assert(counter(.9,3.25)&&counter(0.,4.08)&&!counter(.4,3.21)&&!counter(1.29,3.75));
 }
 std::cout<<"25 doorways and counter approaches checked at 1 cm intervals\n";
}
