#pragma once
#include "StreetMotion.h"
namespace Kerbside {
constexpr double start=7.62655,offset=-3.4248,tick=1./60.,neighbour=8.65;
struct Pose {
 double x,y,angle;
 double side()const{return 1.37-std::abs(y)-.99*std::abs(std::cos(angle))-2.37*std::abs(std::sin(angle));}
 double end()const{return 3.52-std::abs(x)-2.37*std::abs(std::cos(angle))-.99*std::abs(std::sin(angle));}
 double degrees()const{return std::abs(std::remainder(angle,6.283185307179586))*57.295779513;}
 bool fits()const{return degrees()<=7.&&side()>=0.&&end()>=0.;}
 int marks()const{return std::clamp(int(100.5-std::abs(x)*17.-std::abs(y)*79.-degrees()*3.2),0,100);}
};
inline Hongdae::Input lesson(int frame,double speed){
 Hongdae::Input k;
 k.brake=frame<25||frame>=285;
 k.turn=frame<155?1.:frame<285?-1.:0.;
 k.drive=!k.brake&&speed> -2.03?-1.:0.;
 return k;
}
inline bool contact(double x,double y,double r){
 return std::hypot(std::max(0.,std::abs(x)-2.365),std::max(0.,std::abs(y)-1.02))<r;
}
}
