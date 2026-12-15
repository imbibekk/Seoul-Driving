#pragma once
#include <algorithm>
#include <cmath>
namespace SeoulTrail {
// Deck cross-sections follow the higher verge. A continuous ramp returns both
// ends to the original path so unmodified roads remain usable at intersections.
struct Section{
 double left,right,blend;
};
inline Section deck(double d,double length,double lowSide,double highSide,double middle,double half){
 const double k=std::clamp(std::min(d,length-d)/std::min(5.5,length*.36),0.,1.);
 const double blend=k*k*(3.-2.*k);
 const double crossFall=std::clamp((highSide-lowSide)/(2.*half),-.015,.015);
 const double top=std::max({lowSide+crossFall*half,highSide-crossFall*half,middle})+.202;
 auto lerp=[blend](double x,double y){return x+blend*(y-x);};
 return {lerp(lowSide+.115,top-crossFall*half),lerp(highSide+.115,top+crossFall*half),blend};
}
inline double contact(double u,double v,double a,double b,double c,double d){
 // Same two triangles as Builder::face (the diagonal runs from a to c).
 return u>=v?a*(1.-u)+b*(u-v)+c*v:a*(1.-v)+c*u+d*(v-u);
}
inline bool use(double length,double width,double slope){
 return length>=13.&&width>=1.56&&width<=3.25&&std::abs(slope)>=.125;
}
}
