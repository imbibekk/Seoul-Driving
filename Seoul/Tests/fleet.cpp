#include "CityFleet.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <array>
#include <filesystem>
using namespace CityFleet;
int main(){
 int counts[4]{},traffic[4]{},files=0;
 for(int i=0;i<36;i++)traffic[road(i)]++;
 assert(traffic[0]==18&&traffic[1]==9&&traffic[2]==6&&traffic[3]==3);
 for(int i=1;i<4;i++){
  auto d=chassis[i];Rotation r;
  r.advance(i,6.283185307179586*d.radius,0.);
  for(double p:r.phase)assert(std::abs(p)<1.e-7);
  for(int j=-160;j<=160;j++){
   const double k=j*.001;
   r.advance(i,.28,k);
   assert(std::abs(r.steering[0])<.6&&std::abs(r.steering[1])<.6);
   assert(!r.steering[2]&&!r.steering[3]);
   if(j)assert(r.steering[1]>r.steering[0]);
   assert(std::abs((r.phase[2]+r.phase[3])*d.radius+.56)<1.e-8);
   r.advance(i,-.28,k);
   for(double p:r.phase)assert(std::abs(p)<1.e-7);
  }
 }
 for(int rate:{20,24,30,60,90,120,144}){
  double speeds[4]{};
  for(int i=0;i<4;i++){
   Hongdae::Motion m;m.metropolitan=true;
   for(int k=0;k<rate*3;k++){
    Hongdae::Input u{1,0};tune(i,m,u);m.Step(1./rate,u,[](double,double){return true;});
   }
   speeds[i]=m.speed;
   for(int k=0;k<rate*2;k++)m.Step(1./rate,{0,0,true},[](double,double){return true;});
   assert(m.speed==0);
  }
  assert(speeds[0]>speeds[2]&&speeds[2]>speeds[1]&&speeds[1]>speeds[3]);
  if(rate==60)printf("Three second speeds in km/h %.2f %.2f %.2f %.2f\n",3.6*speeds[0],3.6*speeds[1],3.6*speeds[2],3.6*speeds[3]);
 }
 for(auto const& it:std::filesystem::directory_iterator("Content/Metro/Kerb")){
  if(it.path().extension()!=".bin")continue;
  std::ifstream f(it.path(),std::ios::binary);
  int32_t tag,n;f.read((char*)&tag,4);f.read((char*)&n,4);
  assert(f&&tag==0x4b524231);files++;
  for(int j=0;j<n;j++){
   float p[4];int32_t style[3];
   f.read((char*)p,16);f.read((char*)style,12);
   int a=parked(p[0],p[1]);assert(f&&a>=0&&a<=3);
   counts[a]++;
  }
 }
 assert(files==762&&counts[0]+counts[1]+counts[2]+counts[3]==44437);
 for(int i=0;i<4;i++)printf("Body %d parked %d traffic slots %d\n",i,counts[i],traffic[i]);
}
