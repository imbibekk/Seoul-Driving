#include "StreetMotion.h"
#include <cassert>
#include <iostream>
using namespace Hongdae;
static auto pass=[](double,double){return true;};
Motion go(int hz){
 Motion m;
 for(int i=0;i<4*hz;i++)m.Step(1./hz,{1.,0.},pass);
 std::cout << hz << " " << m.x << " " << m.speed << std::endl;
 // dv/dt = a - b v² from rest, analytic solution.
 const double a=4.7-.28,b=.004;
 const double v=std::sqrt(a/b)*std::tanh(4*std::sqrt(a*b));
 const double x=-51+std::log(std::cosh(4*std::sqrt(a*b)))/b;
 assert(std::abs(m.x-x)<.13&&std::abs(m.speed-v)<.01);
 for(int i=0;i<2*hz;i++)m.Step(1./hz,{0.,0.,true},pass);
 std::cout << "brake " << m.x << std::endl;
 const double distance=std::log(1.+b*v*v/10.8)/(2.*b);
 assert(m.speed==0&&std::abs(m.x-x-distance)<.15);
 return m;
}
int main(){
 // A rejected turn used to rotate the body through a wall even though
 // the centre stayed still. The same wall then rejected reverse, too.
 for(int hz:{15,30,60,144}){
  Motion car;car.x=0.;car.y=1.;car.speed=15.;car.steer=1.;
  auto clear=[&](double,double y){return y+1.49*std::abs(std::sin(car.heading))<=1.;};
  for(int i=0;i<hz;i++)car.Step(1./hz,{1,1},clear);
  assert(car.speed==0.&&car.x==0.&&car.heading==0.&&clear(car.x,car.y));
  for(int i=0;i<hz;i++)car.Step(1./hz,{-1,0},clear);
  assert(car.x< -1.&&car.speed< -2.);
 }
 Motion walker;walker.walking=true;
 walker.Step(.1,{1.,1.},[](double,double){return false;});
 assert(walker.x==-51.&&walker.y==-6.&&walker.heading>.2&&walker.speed==0.);
 Motion mouse;
 mouse.lookOnFoot(562.5);
 assert(mouse.heading==0.);
 mouse.walking=true;mouse.lookOnFoot(562.5);
 mouse.Step(.1,{1.,0.},pass);
 assert(std::abs(mouse.x+51.)<1.e-6&&std::abs(mouse.y+6.-.194)<1.e-6);
 mouse.lookOnFoot(-562.5+3*2250);
 assert(std::abs(mouse.heading)<1.e-6);
 const auto a=go(30),b=go(60),c=go(144);
 assert(std::abs(a.x-b.x)<.16&&std::abs(a.x-c.x)<.16);
 Motion m;
 for(int i=0;i<1000;i++)m.Step(1./60.,{1,0},[](double x,double){return x<0;});
 assert(m.x<0&&m.x>-.05&&m.speed==0);
 m.walking=true;
 for(int i=0;i<60;i++)m.Step(1./60.,{1,0,false,true},pass);
 assert(std::abs(m.x-5.2)<.05);
 m.walking=false;
 for(int i=0;i<600;i++)m.Step(1./60.,{-1,0},pass);
 assert(m.speed==-6.2);
 std::cout<<"Motion, braking, collision stop, run, reverse passed. Ends at 30/60/144 Hz: "<<a.x<<" "<<b.x<<" "<<c.x<<std::endl;
}
