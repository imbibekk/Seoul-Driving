#pragma once
#include "DriverInstruments.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace SeoulAudio {
// Stateful 24 kHz mono source. The game supplies velocity, throttle, brake,
// distance-weighted traffic motion and the walk state for every new block.
struct Interior {
 static constexpr int Rate=24000;
 double speed=0,load=0,road=0,freq=24,phase=0,step=0,feet=0,inside=1;
 double low=0,mid=0,floor=0,air=0,pass=0,parking=0,brake=0;
 // Two unequal reflection paths for the tall stone lobby. The dry city mix is unchanged outside.
 double echo[3079]{},indoor=0,door=0,servo=0;
 int cursor=0;
 uint32_t noise=1871824;
 double random(){
  noise=noise*1664525u+1013904223u;
  return (noise>>8)/8388608.-1.;
 }
 void render(int16_t* samples,int n,double velocity,double throttle,bool braking,bool walking,double nearby,bool paused,double room=0.,double rotor=0.,double pitchRatio=1.){
  double v=std::abs(velocity);
  double wheel=walking?0:v;
  double hz=MotorSeat::engineHz(velocity,throttle,pitchRatio);
  for(int i=0;i<n;i++){
   speed+=(wheel-speed)*.0011;
   load+=((!walking?std::abs(throttle):0.)-load)*.00048;
   freq+=(hz-freq)*.00045;
   inside+=((walking?.19:1.)-inside)*.00057;
   pass+=(nearby-pass)*.00092;
   brake+=((braking?1.:0.)-brake)*.00077;
   parking+=((paused?1.:0.)-parking)*.001;
   double a=random();
   low+=.021*(a-low);mid+=.108*(a-mid);air+=.49*(a-air);
   floor+=.0045*(a-floor);
   phase+=(freq+.56*low)*6.283185307179586/Rate;
   if(phase>12.566370614359172)phase-=12.566370614359172;
   double motor=std::sin(phase)*.31+std::sin(phase*2.+.18)*.37+std::sin(phase*3.+.65)*.175+
    std::sin(phase*4.+.3)*.063+std::sin(phase*.5)*.085+std::sin(phase*6.)*.032;
   motor=(motor+low*.27+mid*.096)*(.029+.061*load+speed*.0018)*inside;
   road+=.001*(std::sqrt(speed*.047)-road);
   double tyre=(.22*low+.056*(mid-low)+.018*(air-mid))*road;
   double brakingSound=brake*road*(.067*(air-mid)+.09*mid);
   double outside=(.054+.13*pass)*low+(.009+.036*pass)*(mid-low)+.088*floor;
   if(walking&&v>.12){
    step+=(v>3?3.01:1.81)*std::min(1.,v*.7)/Rate;
    if(step>=1.){step-=1.;feet=1.;}
   }
   feet*=.9977;
   double scuff=feet*(.25*mid+.15*air+.28*low);
   indoor+=.00083*(room-indoor);door+=.003*(rotor-door);
   servo+=6.28318530718*(96.+21.*door)/Rate;
   if(servo>6.28318530718)servo-=6.28318530718;
   double sweep=door*(.008*std::sin(servo)+.003*std::sin(servo*3.)+.097*low+.018*mid);
   double live=scuff*(1.+indoor*.33)+sweep;
   double early=echo[(cursor+3079-1207)%3079],late=echo[(cursor+3079-2011)%3079];
   echo[cursor]=live*indoor+.25*early+.34*late;cursor=(cursor+1)%3079;
   double roomSound=(motor+tyre+brakingSound+outside)*(1.-.78*indoor)+live+indoor*(early*.46+late*.30+.006*floor);
   double sample=roomSound*(1.-parking*.91);
   samples[i]=int16_t(std::clamp(sample,-.8,.8)*32767.);
  }
 }
};
}
