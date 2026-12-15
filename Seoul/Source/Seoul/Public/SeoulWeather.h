#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace SeoulWeather {
constexpr int count=8784;
inline int hour(int n){return ((n%count)+count)%count;}
struct Reading {
 float temperature,total,rain,snow,cloud,speed,bearing,altitude,azimuth;
 bool valid() const{
  return temperature>=-60&&temperature<=55&&total>=0&&total<=300&&rain>=0&&rain<=300&&snow>=0&&snow<80&&cloud>=0&&cloud<=100&&speed>=0&&speed<90&&bearing>=0&&bearing<=360&&altitude>=-90&&altitude<=90&&azimuth>=0&&azimuth<=360;
 }
 bool flurries() const{return snow>.0f&&snow*1.43>=rain;}
 bool wet() const{return total>.0f||rain>0||snow>0;}
 double strength() const{return wet()?std::min(1.,.14+.86*std::sqrt(flurries()?double(snow):double(total)/12.)):0.;}
 double dusk()const{return std::clamp((12.-altitude)/18.,0.,1.);}
 double east() const{return -speed*std::sin(bearing*.017453292519943295);}
 double south() const{return speed*std::cos(bearing*.017453292519943295);}
};
static_assert(sizeof(Reading)==36);
inline uint32_t hash(uint32_t n){
 n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
inline double sample(uint32_t n){return double(hash(n)&0xffffff)/16777216.;}
inline double wrap(double n,double span){return n-span*std::floor(n/span);}
struct Drop {
 double x,y,z,fall;
 static Drop at(int i,const Reading& r,double t,double east,double south,double height){
  uint32_t seed=5*i+189;
  const bool snow=r.flurries();
  double v=(snow?1.28:11.8)*(.79+sample(seed+3)*.43);
  double a=sample(seed+4)*6.2831853;
  double wind=snow?.34:.56;
  double x=sample(seed)*48.+r.east()*wind*t+(snow?.45*std::sin(1.54*t+a):0.);
  double y=sample(seed+1)*48.+r.south()*wind*t+(snow?.38*std::cos(1.28*t+a):0.);
  return {east+wrap(x-east+24.,48.)-24.,south+wrap(y-south+24.,48.)-24.,height+wrap(sample(seed+2)*17.-v*t-height+5.,17.)-5.,v};
 }
};
struct Sound {
 uint32_t seed=95327;
 double low=0,air=0,click=0,envelope=0,tone=0,phase=0,force=0;
 double rand01(){seed=1664525u*seed+1013904223u;return double(seed>>8)/16777216.;}
 void mix(int16_t* pcm,int n,const Reading* r,bool sheltered){
  if(!r&&force<.001)return;
  double energy=r?r->strength():0.,wind=r?std::min(1.,r->speed/8.):0.;
  bool rain=r&&r->wet()&&!r->flurries();
  for(int i=0;i<n;++i){
   force+=((r?1.:0.)-force)*.0015;
   double noise=2*rand01()-1;
   low+=.029*(noise-low);air+=(sheltered?.13:.48)*(noise-air);
   if(rain&&rand01()<(.0006+.0061*energy)){
    envelope=rand01()*rand01();tone=(sheltered?.064:.17)+rand01()*.29;phase=0.;
   }
   phase=std::fmod(phase+tone,6.283185307);envelope*=.976;
   click=std::sin(phase)*envelope;
   double swish=low*wind*2050+(rain?(air*2030+click*1510)*energy:0.);
   pcm[i]=int16_t(std::clamp(double(pcm[i])+swish*force*(sheltered?.63:1.),-32760.,32760.));
  }
 }
};
}
