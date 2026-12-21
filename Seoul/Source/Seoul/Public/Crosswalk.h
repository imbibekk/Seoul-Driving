#pragma once
#include <cmath>
#include <algorithm>
namespace SeoulWalk {
// Metres and seconds. Opposing walkers enter on different halves of the stripes.
enum class Phase { Drive, Slow, Clear, Walk, Release };
struct Crossing {
 Phase phase=Phase::Drive;
 double elapsed=0,quiet=0;
 bool controlled=false;
 bool hold()const{return phase!=Phase::Drive;}
 bool permit()const{return phase==Phase::Walk;}
 void step(double dt,bool pending,bool vacant,bool finished,bool allowEntry=true){
  elapsed+=dt;
  auto go=[&](Phase p){phase=p;elapsed=quiet=0.;};
  switch(phase){
   case Phase::Drive:
    if(pending&&allowEntry&&elapsed>2.4)go(Phase::Slow);
    break;
   case Phase::Slow:
    if(!allowEntry){go(Phase::Release);break;}
    if(elapsed>(controlled?2.85:1.28))go(Phase::Clear);
    break;
   case Phase::Clear:
    if(!allowEntry){go(Phase::Release);break;}
    quiet=vacant?quiet+dt:0.;
    if(quiet>.68)go(Phase::Walk);
    break;
   case Phase::Walk:
    if(finished&&elapsed>.7)go(Phase::Release);
    break;
   case Phase::Release:
    if(elapsed>.85)go(Phase::Drive);
    break;
  }
 }
 // Project a trajectory against the complete crossing, including angled approaches.
 static double gap(double x,double y,double dx,double dy,double reach,double speed,bool walking,double extra=0.){
  if(std::abs(dx)<.26)return 1e6;
  double d=-x/dx;
  if(d<0||d>65.||std::abs(y+dy*d)>reach+.77)return 1e6;
  // If a bumper already covers the stop line, finish clearing the crossing.
  if(!walking&&d<std::max(3.89+extra,speed*speed/13.6+1.05+extra))return 1e6;
  return std::max(0.,d-5.48-extra);
 }
};
enum class Stage { Approach, Wait, Traverse, Depart, Rest };
struct Commuter {
 Stage state=Stage::Approach;
 double x=0,y=0,ux=1,uy=0,rate=1.4,pause=0,metres=0;
 int side=-1;
 double edge()const{return -.72*side;}
 void start(int bank,double depth,double a,double pace,double distance){
  side=bank;state=Stage::Approach;rate=pace;pause=metres=0;
  y=side*depth;
  x=edge()+std::copysign(std::min(std::abs(a-edge()),distance),a);
  ux=std::copysign(1.,-a);uy=0.;
 }
 bool waiting()const{return state==Stage::Wait;}
 bool clear()const{return state==Stage::Depart||state==Stage::Rest;}
 void step(double dt,double depth,double a,double b,bool permit){
  metres=0;
  if(state==Stage::Rest){
   pause-=dt;
   if(pause<=0&&!permit)state=Stage::Approach;
   return;
  }
  if(state==Stage::Wait){
   ux=0;uy=-side;
   if(permit)state=Stage::Traverse;
   else return;
  }
  bool across=state==Stage::Traverse,leaving=state==Stage::Depart;
  double dx=(leaving?(side<0?a:b):edge())-x;
  double dy=(across?-side:side)*depth-y;
  double remaining=std::hypot(dx,dy);
  if(remaining>1.e-8){ux=dx/remaining;uy=dy/remaining;}
  metres=std::min(remaining,dt*rate);
  x+=ux*metres;y+=uy*metres;
  if(remaining<=metres+.00001){
   if(across){side=-side;state=Stage::Depart;}
   else if(leaving){pause=2.35+std::abs(a-b)*.07;state=Stage::Rest;}
   else state=Stage::Wait;
  }
 }
};
}
