#pragma once
#include "CityRoutes.h"

// C-ITS through indications. These modify the two simulated phases only while the
// selected intersection, approach geometry, packet age and residual time agree.
namespace SeoulField {
using Lamp=SeoulRoads::Lamp;
struct Reading {
 int value=-1,tenths=0;
 int at(int64_t stamp,int64_t now)const{
  if(stamp<=0||now<stamp-1000||now>stamp+12000||tenths<=0||tenths>2400||now>=stamp+100LL*tenths)return -1;
  return value>=0&&value<=2?value:-1;
 }
};
struct Pair {
 Lamp state[2]={Lamp::Red,Lamp::Red};
 Lamp& operator[](int i){return state[i];}
 Lamp operator[](int i)const{return state[i];}
 static Pair offline(double t,int group){
  return {{SeoulRoads::lamp(t,group,0),SeoulRoads::lamp(t,group,1)}};
 }
 int active()const{return state[0]!=Lamp::Red?0:state[1]!=Lamp::Red?1:-1;}
 bool operator==(const Pair& other)const{return state[0]==other[0]&&state[1]==other[1];}
};
struct Packet {
 int64_t sent=0;
 Reading data[4],walk[8];
 // A negative value leaves the local cycle in charge. Otherwise the
 // observed light can hold back new walkers until there is enough time.
 int walking(int direction,int64_t now,double seconds=0.)const{
  if(direction<0||direction>=8)return -1;
  const auto& entry=walk[direction];
  const int state=entry.at(sent,now);
  if(state<0)return -1;
  if(state!=2||indicated((direction+2)%4,now)>0)return 0;
  return double(sent-now)+100.*entry.tenths>=1000.*seconds?2:0;
 }
 int indicated(int axis,int64_t now)const{
  return axis<0||axis>3?-1:data[axis].at(sent,now);
 }
 int apply(Pair& target,const int axes[2],int64_t now)const{
  int observed[2]={indicated(axes[0],now),indicated(axes[1],now)};
  if(observed[0]>0&&observed[1]>0)return 0;
  int n=0;
  for(int i=0;i<2;i++){
   if(observed[i]<0)continue;
   ++n;
   if(!observed[i])target[i]=Lamp::Red;
   else {
    target[1-i]=Lamp::Red;
    target[i]=observed[i]==2?Lamp::Green:Lamp::Amber;
   }
  }
  return n;
 }
};
// A fresh packet can disagree with the game cycle. Never switch right from a
// green into a crossing green, including after loss of connectivity or expiry.
struct Transition {
 Pair shown;
 double amber=0.,clear=0.;
 void begin(Pair current){shown=current;amber=clear=0.;}
 void advance(Pair target,double dt){
  dt=std::clamp(dt,0.,.14);
  const int was=shown.active();
  if(was>=0){
   if(shown[was]==Lamp::Green&&target[was]==Lamp::Green)return;
   if(shown[was]==Lamp::Green){shown[was]=Lamp::Amber;amber=1.65;}
   if(amber>0.){amber-=dt;return;}
   if(target[was]==Lamp::Amber)return;
   shown[was]=Lamp::Red;clear=.95;return;
  }
  if(clear>0.){clear-=dt;return;}
  if(target.active()>=0&&target[target.active()]==Lamp::Green)shown=target;
 }
};
}
