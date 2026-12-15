#pragma once
#include <cmath>
#include <algorithm>
namespace Han {
inline double surface(double x){
 constexpr double p[]={-16000,-13000,-9900,1600,4750,9000,18000},h[]={-40.1,-40.,-39.2,-38.95,-37.,-35.3,-35.};
 for(int i=1;i<7;i++)if(x<p[i])return h[i-1]+(h[i]-h[i-1])*std::max(0.,x-p[i-1])/(p[i]-p[i-1]);
 return h[6];
}
inline double turn(double a,double b){return std::remainder(b-a,6.283185307179586);}
struct Helm{
 double yaw=0,v=0,spin=0,heel=0,pitch=0,bob=0,t=0,impact=0,odometer=0;
 void step(double dt,double thrust,double wheel,double limit){
  t+=dt;impact=std::max(0.,impact-dt);
  double resist=.024*v*std::abs(v)+.06*v;
  double motor=thrust*(thrust*v<0.?6.4:thrust<0.?1.94:5.45);
  if(limit>=0)motor=std::clamp((limit-v)*1.45+resist,-4.,5.45);
  v=std::clamp(v+dt*(motor-resist),-4.,14.);
  spin+=(wheel*(v<-.25?-1.:1.)*(.27+.365*std::min(1.,std::abs(v)*.21)) -spin)*(1.-std::exp(-dt*3.5));
  yaw+=dt*spin;
  heel+=(-1.55*spin*v+1.32*std::sin(1.93*t)-heel)*(1.-std::exp(-dt*4.));
  pitch+=(std::abs(v)*.122+.36*motor+.65*std::sin(2.7*t)+.29*std::sin(7.3*t)-pitch)*(1.-std::exp(-dt*5.));
  bob=.028*std::sin(2.7*t)+(.012+.001*std::abs(v))*std::sin(6.7*t)+.006*std::abs(v);
 }
 template<class Allowed>
 bool move(double& x,double& y,double dx,double dy,Allowed allowed){
  if(!allowed(x+dx,y+dy)){v=0.;impact=1.6;return false;}
  x+=dx;y+=dy;odometer+=std::hypot(dx,dy);return true;
 }
};
}
