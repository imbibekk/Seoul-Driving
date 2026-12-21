#include "CityFootings.h"
#include <cassert>
#include <random>
#include <iostream>
int main(){
 auto ridge=[](double x,double y){return .62*std::abs(x-y);};
 assert(std::abs(SeoulGrade::embed(0,9,10,1,3.,3.,ridge)-3.081)<1.e-9);
 assert(SeoulGrade::embed(0,0,0,20,-.7,-.7,ridge)==0.);
 std::mt19937 rng(52142);
 std::uniform_real_distribution<double> range(-90,90);
 auto height=[](int x,int y){return std::sin(x*.9+y*.28)*1.5+x*.7+std::cos(y*.42-x*.211)*1.1;};
 auto ground=[&](double x,double y){
  int i=int(std::floor(x*.1)),j=int(std::floor(y*.1));
  double u=x*.1-i,v=y*.1-j;
  return height(i,j)*(1-std::max(u,v))+height(i+1,j+1)*std::min(u,v)
         +std::abs(u-v)*(u>v?height(i+1,j):height(i,j+1));
 };
 int corrected=0;
 for(int k=0;k<2400;k++){
  double x=range(rng),y=range(rng),p=range(rng),q=range(rng);
  if(k%7==0)p=x;
  if(k%9==0)q=y;
  double a=ground(x,y)-.6,b=ground(p,q)-.6;
  double dz=SeoulGrade::embed(x,y,p,q,a,b,ground);
  assert(std::abs(dz-SeoulGrade::embed(p,q,x,y,b,a,ground))<1.e-7);
  if(dz>0.)++corrected;
  for(int j=0;j<=1000;j++){
   double t=j/1000.;
   assert(a+(b-a)*t-dz+.08099<=ground(x+(p-x)*t,y+(q-y)*t));
  }
 }
 std::cout<<"Ground support 2400 walls, "<<corrected<<" hollow crossings closed\n";
}
