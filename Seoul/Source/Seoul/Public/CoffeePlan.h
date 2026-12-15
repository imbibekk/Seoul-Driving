#pragma once
#include <cmath>
#include <algorithm>
namespace SeoulCoffee {
// Local x points right from the street. Positive y is the direction of entry.
constexpr double halfWidth=3.59,depth=6.47,door=.89;
inline bool solid(double x,double y,double radius,int id=0){
 const double u=std::abs(x);
 if(y<.07-radius)return false;
 if(y>depth-radius||u>halfWidth-radius)return true;
 if(y<.17+radius&&u>door-radius)return true;
 if(std::hypot(u-3.246,y-(id%2?.436:4.078))<radius+.221)return true;
 if(y>4.34-radius&&u<2.48+radius)return true;
 // Service aisle stays behind a swinging side gate.
 if(y>4.50-radius)return true;
 for(double row:{1.43,3.39}){
  if(id%2?std::hypot(u-2.24,y-row)<radius+.385:
    std::hypot(std::max(0.,std::abs(u-2.24)-.353),std::max(0.,std::abs(y-row)-.353))<radius)return true;
  if(std::abs(y-row)<.234+radius&&std::abs(std::abs(u-2.24)-.674)<.253+radius)return true;
 }
 return false;
}
inline bool counter(double x,double y){return std::abs(x)<1.16&&y>=3.23&&y<4.35;}
}
