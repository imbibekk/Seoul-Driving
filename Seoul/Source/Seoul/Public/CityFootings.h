#pragma once
#include <algorithm>
#include <cmath>

// A planar wall crosses the two ground triangles in each 10 m square.
// Their only slope breaks are at grid lines or the NW-SE diagonal. Check
// those crossings exactly. This keeps a long sill from bridging a hollow.
namespace SeoulGrade {
template<class Level>
inline double embed(double ax,double ay,double bx,double by,double za,double zb,Level level){
 double low=0.;
 auto sample=[&](double t){
  double x=ax+(bx-ax)*t,y=ay+(by-ay)*t;
  double excess=za+(zb-za)*t+.081-level(x,y);
  low=std::max(low,excess);
 };
 sample(0.);sample(1.);
 auto cut=[&](double a,double b){
  if(std::abs(b-a)<1.e-7)return;
  int first=int(std::floor(std::min(a,b)*.1))+1;
  int last=int(std::ceil(std::max(a,b)*.1))-1;
  for(int i=first;i<=last;++i)sample((10.*i-a)/(b-a));
 };
 cut(ax,bx);cut(ay,by);cut(ax-ay,bx-by);
 return low;
}
}
