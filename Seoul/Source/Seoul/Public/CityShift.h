#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <cstdint>

namespace NightShift {
constexpr int count=75;
struct Ledger {
 std::array<int32_t,count> best{};
 int finished()const{int n=0;for(auto t:best)if(t>0)n++;return n;}
 int district(int n)const{
  return (best[n*3]>0)+(best[n*3+1]>0)+(best[n*3+2]>0);
 }
 bool record(int id,double elapsed){
  if(id<0||id>=count||!std::isfinite(elapsed)||elapsed<=0.||elapsed>1000000.)return false;
  int t=std::max(1,int(std::round(elapsed*100.)));
  if(best[id]!=0&&t>=best[id])return false;
  best[id]=t;return true;
 }
};
enum class Step { Off, Pickup, Loading, Moving, Unloading, Done };
struct Work {
 int id=-1;
 Step step=Step::Off;
 double clock=0,action=0;
 bool fastest=false;
 bool live()const{return step!=Step::Off;}
 int door()const{return step==Step::Pickup||step==Step::Loading?0:1;}
 bool hand()const{return step==Step::Loading||step==Step::Unloading;}
 bool parcel()const{return step==Step::Pickup||(step==Step::Loading&&action<.58)||(step==Step::Unloading&&action>=.58)||step==Step::Done;}
 void start(int n){*this=Work{};id=n;step=Step::Pickup;}
 bool use(double gap,bool stationary){
  if(!stationary||gap>2.35)return false;
  if(step==Step::Pickup)step=Step::Loading;
  else if(step==Step::Moving)step=Step::Unloading;
  else return false;
  action=0;return true;
 }
 bool tick(double dt,Ledger& ledger){
  if(step==Step::Moving)clock+=dt;
  if(!hand())return false;
  action+=dt;
  if(action<1.12)return false;
  if(step==Step::Loading)step=Step::Moving;
  else{step=Step::Done;fastest=ledger.record(id,clock);}
  action=0;return true;
 }
 static double par(double length,int signals){return std::ceil(length/3.65+6.+13.*signals);}
};
// Match the torso rotation baked by shift_reach.py.
inline void tiltPack(double amount,double& x,double& z,double& nx,double& nz){
 double a=-.32*amount,c=std::cos(a),s=std::sin(a);
 double u=x,v=z-.87,f=nx;
 x=u*c-v*s;z=.87+v*c+u*s;
 nx=f*c-nz*s;nz=nz*c+f*s;
}
}
