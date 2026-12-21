#pragma once
#include "CityRoutes.h"
#include <array>

// Seoul OA-15536 direction markings. Coordinates are longitudinal metres
// from the tail, and metres to the driver's right. Sample each bend with
// shared station edges so the stencil also follows non-planar road faces.
namespace SeoulMark {
using SeoulRoads::XY;
using Quad=std::array<XY,4>;
inline bool valid(int m){
 switch(m){
  case 1:case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 10:
  case -1:case -2:case -3:case -4:case -5:case -6:case -8:case -9:case -10:return true;
  default:return false;
 }
}
template<class Add> void symbol(int code,double extent,Add add){
 if(!valid(code)||!(extent>=4.&&extent<=5.))return;
 const int kind=std::abs(code);
 const bool straight=(kind&1)!=0,uturn=(kind&8)!=0;
 const int side=(kind&6)==2?-1:(kind&6)==4?1:0;
 // Annex 6, 510–514 and 537–539. 15 cm stem and 60 cm long-arrow head.
 auto panel=[&](XY a,XY b,XY c,XY d){
  Quad shape={a,b,c,d};
  if((b-a).det(c-a)+(c-a).det(d-a)<0.)std::swap(shape[1],shape[3]);
  for(auto& q:shape)q.x=(q.x-2.5)*(extent/5.);
  add(shape);
 };
 auto line=[&](XY a,XY b,double radius=.075){
  XY v=(b-a).right()*(radius/(b-a).length());
  panel(a-v,b-v,b+v,a+v);
 };
 auto head=[&](double y,double tip,double base){
  panel({base,y-.30},{tip,y},{tip,y},{base,y+.30});
 };
 auto bend=[&](double x,double y,double r,int direction,int sections){
  auto at=[&](int k,double width){
   double t=k*.314159265358979323846;
   return XY{x+(r+width)*std::sin(t),y+direction*(r-(r+width)*std::cos(t))};
  };
  for(int k=0;k<sections;k++)panel(at(k,-.075),at(k+1,-.075),at(k+1,.075),at(k,.075));
 };
 double stem=uturn?.42:side?(straight?-.26:-.42)*side:0.;
 double top=uturn?(straight?2.24:kind==10?3.19:4.46):(straight?2.8:2.89);
 if(code<0){
  // A separate X, not a merge with the straight-ahead symbol.
  line({0.,stem},{.90,stem});
  line({.87,stem-.34},{1.83,stem+.34},.072);
  line({.87,stem+.34},{1.83,stem-.34},.072);
  line({1.8,stem},{top,stem});
 }else line({0.,stem},{top,stem});
 if(straight){
  if(top<2.8)line({top,stem},{2.8,stem});
  head(stem,5.,2.8);
 }
 for(int d:{-1,1})if(kind&(d<0?2:4)){
  double x=straight?(code<0?2.58:1.48):3.9;
  double r=side?.71:.31;
  double initial=x-r;
  if(!straight&&!uturn&&initial>top)line({top,stem},{initial,stem});
  bend(initial,stem,r,d,5);
  double y=stem+r*d;
  double h=straight?.71:1.08;
  double tip=(side?.76:.79)*d;
  panel({x-h,y},{x,tip},{x,tip},{x+h,y});
 }
 if(uturn){
  double x=top;
  if(kind==10){
   // A left arrow above a smaller turnaround, with separate heads.
   x=1.94;

  }
  bend(x,stem,.42,-1,10);
  double tail=stem-.84;
  double base=straight?1.46:kind==10?1.45:2.41;
  line({x,tail},{base,tail});
  head(tail,.16,base);
 }
}
}
