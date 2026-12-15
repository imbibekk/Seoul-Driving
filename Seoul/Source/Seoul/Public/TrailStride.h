#pragma once
#include "Courier.h"
namespace SeoulTrail {
// Evaluate body first. The pack uses the same vertical shift as the shoes.
struct HillStride{
 Hongdae::CourierSet uphill,downhill;
 std::vector<std::array<double,6>> mix;
 double footShift=0.;
 bool compatible(const Hongdae::CourierSet& flat)const{
  for(auto* set:{&uphill,&downhill})for(int k=0;k<4;k++){
   const auto& a=set->clips[k];const auto& b=flat.clips[k];
   if(a.count!=b.count||a.frames!=b.frames||a.uv!=b.uv||a.triangles!=b.triangles)return false;
  }
  return true;
 }
 template<class Writer>
 void pose(const Hongdae::CourierSet& flat,int section,double phase,double amount,double running,double grade,double bank,Writer write){
  if(std::abs(grade)+std::abs(bank)<.00001){footShift=0.;flat.pose(section,phase,amount,running,write);return;}
  const auto& clip=flat.clips[section*2];
  mix.resize(clip.count);
  const double w=std::min(1.,std::abs(grade)/.39);
  const auto& set=grade<0.?downhill:uphill;
  set.pose(section,phase,amount,running,[&](uint32_t i,double x,double y,double z,double nx,double ny,double nz){
   mix[i]={x,y,z,nx,ny,nz};
  });
  flat.pose(section,phase,amount,running,[&](uint32_t i,double x,double y,double z,double nx,double ny,double nz){
   auto& v=mix[i];const double base[]={x,y,z,nx,ny,nz};
   for(int j=0;j<6;j++)v[j]=base[j]+w*(v[j]-base[j]);
   if(!section){
    const double rest=clip.xyz[3*((clip.frames-1)*clip.count+i)+2]/12000.;
    const double factor=std::clamp((.8-rest)/.61,0.,1.);
    const double excess=grade-std::clamp(grade,-.39,.39);
    v[2]+=factor*(v[0]*excess+v[1]*bank);
    v[3]-=factor*excess*v[5];v[4]-=factor*bank*v[5];
   }
  });
  if(!section){
   double low=1.e9;
   for(auto k:flat.soles){
    const auto& v=mix[k/3];
    low=std::min(low,v[2]-v[0]*grade-v[1]*bank);
   }
   const double ph=std::fmod(phase-std::floor(phase),.5);
   const double air=ph>.29?std::sin(3.141592653589793*(ph-.29)/.21):0.;
   footShift=.033*air*air*running*amount-low;
  }
  for(uint32_t i=0;i<clip.count;i++){
   const auto& v=mix[i];write(i,v[0],v[1],v[2]+footShift,v[3],v[4],v[5]);
  }
 }
};
}
