#pragma once
#include <cmath>
#include <algorithm>
namespace UrbanSpan {
struct Solution {
 double offsets[2]{0.,0.};
 int count=0;
};
inline bool clear(const unsigned char* raster,double x,double y){
 // One metre ground cells plus twelve metres of neighbouring tile overlap.
 // Each channel stores 24 units per metre. Reserve a buffer around the full plinth.
 int i=int(std::floor(x))+12,j=int(std::floor(y))+12;
 if(i<2||j<2||i>=1022||j>=1022)return false;
 auto site=raster+4*(j*1024+i);
 if(site[1]||site[0]<58||site[3]<58)return false;
 for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++){
  auto n=site+4*(a*1024+b);
  if(n[1]||n[0]<21||n[3]<21)return false;
 }
 return true;
}
template<class Allow> Solution place(double width,double height,Allow allow){
 Solution out;
 if(height<3.65)return out;
 if(allow(0.)){out.count=1;return out;}
 if(height<5.05)return out;
 // Crossheads span over occupied ground. Never force a footing into a road.
 const double reach=std::min(17.,width*.5+10.);
 for(int sign:{-1,1}){
  for(double stepM=2.;stepM<reach;stepM+=.5){
   double offset=stepM*sign;
   if(allow(offset)){out.offsets[out.count++]=offset;break;}
  }
 }
 if(out.count==1&&std::abs(out.offsets[0])>std::min(12.,width*.5+6.))out.count=0;
 return out;
}
}
