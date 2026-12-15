#pragma once
#include <cmath>
#include <algorithm>
// Project the west elevation onto metres along the frontage and into the atrium.
namespace SejongWalk {
constexpr double ax=.00634259441488183,ay=.9999798855457698;
constexpr double start=9.76729646383788,width=45.85978244449595,bay=width/5.;
constexpr double pi=3.141592653589793;
struct At {double u,d;};
inline At local(double x,double y){
 x-=63.3;y-=291.11;return {ax*x+ay*y-start,ay*x-ax*y-1.24};
}
inline At world(double u,double d){return {63.3+ax*(u+start)+ay*(d+1.24),291.11+ay*(u+start)-ax*(d+1.24)};}
inline double centre(int slot){return (slot?3.5:1.5)*bay;}
inline bool blocked(At a,double r){
 double u=a.u,d=a.d;
 if(d< -3.1-r||u< -1.-r||u>width+1.+r)return false;
 if(d<0.){
  return std::abs(d+2.31)<.47+r&&std::abs(u-bay*std::round(u/bay))<.38+r;
 }
 if(u<.12+r||u>width-.12-r||d>14.-r||d<.08+r)return true;
 if(std::abs(d-11.4)<.66+r&&std::abs(u-width*.48)<3.38+r)return true;
 for(int i=0;i<5;i++){
  double along=u-bay*(i+.5);
  if(std::hypot(along,d-6.65)<.44+r)return true;
  if(i%2){if(std::hypot(along,d-1.47)<1.36+r)return true;}
  else{
   double x=(u-bay*(i?i==2?2.5:4.48:.48))/((i==2?3.4:i?3.2:3.1)+r);
   double y=(d-(i?i==2?4.5:4.15:4.2))/((i==2?1.72:1.6)+r);
   if(x*x+y*y<1.)return true;
  }
 }
 return false;
}
inline int nearDoor(At a){
 if(a.d>5.65||a.d< -2.8||(a.d>=0.&&a.d<2.9))return -1;
 for(int i=0;i<2;i++)if(std::abs(a.u-centre(i))<1.5)return i;
 return -1;
}
inline double ease(double t){t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);}
struct Passage{
 int slot=-1,sign=1; double elapsed=0,angle=0;At from{};
 bool begin(At a){
  if(slot>=0||nearDoor(a)<0)return false;
  slot=nearDoor(a);from=a;sign=a.d<0?1:-1;elapsed=angle=0;return true;
 }
 At advance(double dt){
  elapsed+=dt;
  double destination=centre(slot);
  double align=std::abs(from.u-destination)*.58;
  if(elapsed<align)return {from.u+(destination-from.u)*ease(elapsed/align),from.d};
  double t=elapsed-align,lead=std::max(1.15,std::abs(from.d-(1.47-sign*.87))*.58);
  if(t<lead)return {destination,from.d+(1.47-sign*.87-from.d)*ease(t/lead)};
  angle=pi*ease((t-lead)/2.25);
  if(t<lead+2.25)return {destination+.87*sign*std::sin(angle),1.47-.87*sign*std::cos(angle)};
  double leave=ease((t-lead-2.25)/1.36);
  if(leave>=1.)slot=-1;
  return {destination,1.47+sign*(.87+1.78*leave)};
 }
};
inline At terrace(double x,double y){
 constexpr double c=.999239596388,s=-.03899011425;
 double dx=x+16.321,dy=y+210.406;
 return {dx*c-s*dy,dx*s+c*dy};
}
inline double rise(At p){
 if(p.d<0||p.d>=48.7||std::abs(p.u)>14.85)return 0.;
 return .175*std::min(4.,std::ceil((48.7-p.d)/.45))+(std::abs(p.u)<3.5&&p.d<47.35?.07:0.);
}
}
