#include "StreetFrontage.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main(){
 Front::Profile p{0,34,64,34,3137,0,0,125,125,125,0};
 assert(p.valid());
 int checks=0;
 for(int reported:{0,1,2,3,4,5,6,7,14,38})for(int visible=1;visible<=7;visible++)
 for(double rise:{2.7,3.5,5.6,6.4,9.8,11.3,12.3,18.4,22.1,40.,67.,112.})for(bool trade:{true,false})
 for(int i=-40;i<=48;i++){
  double datum=-18.3,grade=datum+i*.15,roof=datum+rise;
  double ceiling=grade-.01;
  for(int j=1;j<=visible;++j){
   auto band=Front::store(p,datum,roof,reported,trade,j,grade,visible);
   checks++;
   if(!band.fits())continue;
   assert(band.sill>=grade-.001&&band.ceiling<=roof-.09);
   if(band.measured)assert(j<=reported);
   if(j==1)assert(std::abs(band.sill-grade)<1.e-7);
   assert(ceiling<band.sill);
   ceiling=band.ceiling;
  }
 }
 auto a=Front::store(p,5.,20.,4,true,2,5.,3);
 assert(a.measured&&std::abs(a.sill-8.65)<.001);
 assert(!Front::store(p,5.,20.,4,true,5,5.,5).fits());
 assert(!Front::finish(0,3).early&&!Front::finish(0,3).newer);
 assert(Front::finish(135,2).early&&Front::finish(135,2).wood);
 assert(Front::finish(221,1).steel&&Front::finish(221,1).newer);
 std::cout<<checks<<" storey, grade and lintel checks passed\n";
}
