#include "StreetTraffic.h"
#include <iostream>
#include <fstream>
#include <cassert>
#include <string>
#include <vector>
using namespace Hongdae;
int main(){
 std::vector<Vehicle> cars;
 std::string key;std::ifstream f("Content/StreetData/traffic.csv");
 while(std::getline(f,key,',')){
  double x,y,v,door;char sep;
  assert(f>>x>>sep>>y>>sep>>v>>sep>>door);
  f.ignore(100,'\n');cars.emplace_back(x,y,v,door);
 }
 assert(cars.size()==20);
 for(int direction:{1,-1}){
  Vehicle edge(direction*292.,-6.,direction*9.1,0.);
  for(int n=0;n<300;n++)edge.advance(.05,edge.gap(direction*-311.,-6.,2.35,1.03));
  assert(edge.braking&&edge.velocity==0.&&std::abs(edge.x*direction-309.48)<.01);
  for(int n=0;n<80;n++)edge.advance(.05,1.e6);
  assert(edge.x*direction< -280.&&edge.velocity>9.);
 }
 for(int hz:{10,24,30,60,144}){
  double dt=1./hz;
  SignalClock t;auto fleet=cars;
  int red[2]={},passed[2]={};
  int behind=0;
  for(int frame=0;frame<hz*215;frame++){
   for(auto& v:fleet){
    double gap=v.signalGap(t);
    for(auto& other:fleet)if(&v!=&other)
     gap=std::min(gap,v.gap(other.x,other.y,other.halfLength(),other.halfWidth()));
    double before=v.x;
    v.advance(dt,gap);
    for(int j=0;j<2;j++){
     double pos=t.line(j,v.sign())-v.halfLength()*v.sign();
     if(std::abs(before-v.x)<2.&&(before-pos)*v.sign()<0.&&(v.x-pos)*v.sign()>=0.){
      assert(t.state(j)!=SignalClock::Colour::Red);
      passed[j]++;
     }
     if(t.state(j)==SignalClock::Colour::Red&&std::abs(v.x-pos)<1.&&v.velocity<.001)red[j]++;
    }
    for(const auto& other:fleet)if(&v!=&other&&std::abs(v.y-other.y)<v.halfWidth()+other.halfWidth()){
     double dx=std::abs(v.x-other.x);
     double d=std::min(dx,626.-dx)-v.halfLength()-other.halfLength();
     if(d<-.005){std::cerr<<"Overlap "<<hz<<" "<<frame*dt<<" "<<v.x<<","<<v.y<<" "<<other.x<<","<<other.y<<"\n";return 1;}
     if(v.velocity==0&&other.velocity==0&&d<1.)behind++;
    }
   }
   t.advance(dt);
  }
  assert(red[0]>hz&&red[1]>hz&&passed[0]>5&&passed[1]>5&&behind>hz);
  std::cout<<hz<<" Hz, "<<passed[0]+passed[1]<<" stop lines crossed without entering on red, queues released\n";
 }
}
