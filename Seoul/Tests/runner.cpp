#include "Courier.h"
#include "StreetMotion.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <iterator>
using namespace Hongdae;
static auto pass=[](double,double){return true;};
int main(int argc,char** argv){
 std::ifstream file("Content/StreetData/courier.bin",std::ios::binary);
 std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(file),{});
 CourierSet avatar;
 assert(avatar.load(bytes.data(),bytes.size()));
 assert(!avatar.load(bytes.data(),bytes.size()-1)&&avatar.loaded);
 for(int part=0;part<2;part++){
  for(double run:{0.,.5,1.}){
   for(int k=0;k<32;k++){
    double lo=2,hi=-2;
    avatar.pose(part,k/32.,1.,run,[&](uint32_t,double x,double y,double z,double a,double b,double c){
     assert(std::isfinite(x+y+z+a+b+c)&&std::abs(x)<1.25&&std::abs(y)<.5);
     lo=std::min(lo,z);hi=std::max(hi,z);
    });
    if(part==0){
     assert(lo>-.001&&lo<.08&&hi>1.59&&hi<1.86);
     if(run==0||(run==1&&k%16<5))assert(lo<.001);
     if(run==.5&&k%16<5)assert(std::abs(lo)<1.e-6);
    }else assert(lo>.73&&lo<1.1&&hi>1.3&&hi<1.62);
   }
  }
 }
 for(int j=0;j<165;j++){
  double phase=j/165.,amount=(j%13)/12.,run=(j%7)/6.;
  double low=1.e4;
  avatar.pose(0,phase,amount,run,[&](uint32_t,double,double,double z,double,double,double){low=std::min(low,z);});
  double t=std::fmod(phase,.5);
  double expect=t>.29?.033*amount*run*std::pow(std::sin((t-.29)*3.141592653589793/.21),2):0.;
  assert(std::abs(low-expect)<1.e-6);
 }
 for(double angle:{0.,.47,1.570796327,2.69,-1.}){
  const double u=std::cos(angle),v=std::sin(angle);
  VehicleVolume parked{-.4,5.8,0.,angle,2.32,1.,1.54};
  double x=parked.x-1.73*v,y=parked.y+1.73*u;
  assert(parked.outside(x,y,.26)&&!parked.outside(x+.5*v,y-.5*u,.26));
  FollowEye end{x+4*v,y-4*u,1.72,0,0,70};
  double arm=parked.clearArm(x,y,1.29,end);
  assert(std::abs(arm-.125)<1.e-7);
  assert(parked.clearArm(x,y,1.29,{x+4*u,y+4*v,1.29,0,0,70})==1.);
  end.z=3.;
  assert(parked.clearArm(x,y,2.5,end)==1.);
  parked.height=3.35;
  assert(parked.clearArm(x,y,2.5,end)<.13);
 }
 for(int hz:{24,30,60,144}){
  FollowCamera boom;
  const FollowEye free=FollowCamera::desired(0.,0.,.15,0.,0.,0.);
  auto near=boom.place(1./hz,free,0.,0.,.15,.18);
  assert(!boom.visible&&near.x>-.75);
  auto mid=boom.place(1./hz,free,0.,0.,.15,.29);
  assert(!boom.visible&&mid.x>free.x);
  for(int k=0;k<hz;k++)boom.place(1./hz,free,0.,0.,.15,1.);
  assert(boom.visible&&boom.arm>.999);
  for(int run=0;run<2;run++){
   Motion m;m.walking=true;Stride walk;walk.running=run;
   for(int k=0;k<hz;k++){
    double old=m.x;
    m.Step(1./hz,{1.,0.,false,bool(run)},pass);
    walk.advance(1./hz,m.x-old,run);
   }
   double expected=(m.x+51.)/(run?2.94:1.47);
   assert(std::abs(walk.phase-std::fmod(expected,1.))<1.e-8);
   double phase=walk.phase;
   for(int k=0;k<hz;k++)walk.advance(1./hz,0.,false);
   assert(walk.amount==0&&walk.phase==phase);
   walk.advance(1./hz,-.01,false);assert(walk.phase<phase);
  }
 }
 std::cout<<"Courier topology, feet, stride, stopping, reverse and camera obstruction passed\n";
 if(argc<=1)return 0;
 std::ifstream grade("Content/StreetData/grade.bin",std::ios::binary);
 std::vector<float> grid(501*601);grade.read(reinterpret_cast<char*>(grid.data()),grid.size()*4);assert(grade.good());
 auto floor=[&](double x,double y){
  x=.5*x+300;y=.5*y+250;int col=int(x),row=int(y);x-=col;y-=row;
  auto sample=[&](int j){return (1.-x)*grid[j*601+col]+x*grid[j*601+col+1];};
  return sample(row)*(1-y)+sample(row+1)*y+.154;
 };
 Motion m;m.x=-7.69;m.y=14.28;m.heading=1.57079632679;m.walking=true;
 Stride stride;FollowCamera camera;
 std::ofstream dest(argv[1]);dest<<std::setprecision(10);
 for(int f=0;f<240;f++){
  double z=floor(m.x,m.y);
  auto look=camera.desired(m.x,m.y,z,m.heading,0.,stride.running);
  auto eye=camera.place(1./24.,look,m.x,m.y,z,1.);
  dest<<m.x<<' '<<m.y<<' '<<z<<' '<<m.heading<<' '<<stride.phase<<' '<<stride.amount<<' '<<stride.running<<' '
      <<eye.x<<' '<<eye.y<<' '<<eye.z<<' '<<eye.yaw<<' '<<eye.pitch<<' '<<eye.fov<<'\n';
  const bool run=f>=52&&f<145;
  const double dir=f>=4&&f<187?1.:0.;
  double prev=m.y;
  m.Step(1./24.,{dir,0.,false,run},pass);
  stride.advance(1./24.,m.y-prev,run);
 }
}
