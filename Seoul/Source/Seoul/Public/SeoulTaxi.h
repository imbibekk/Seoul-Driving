#pragma once
#include <algorithm>
#include <cmath>
namespace SeoulTaxi {
enum Phase {Free,Board,Pickup,Boarding,Trip,Leaving,Receipt};
struct Meter {
 Phase state=Free;
 int band=0,shocks=0,completed=0,earnings=0;
 double duration=0,furthest=0,slow=0,animation=0,cool=0;
 bool served[75]{};
 int base()const{return 4800+band*1000-(band==2?100:0);}
 int amount()const{
  double units=std::max(0.,furthest-1600.)/131.+slow/30.;
  return base()+(100+band*20)*int(units+1e-8);
 }
 int rating()const{return std::max(1,5-shocks);}
 void begin(){state=Pickup;duration=furthest=slow=animation=cool=0;shocks=0;}
 bool accept(double gap,double speed,double alignment,double left){
  if((state!=Pickup&&state!=Trip)||gap>6||std::abs(speed)>.32||alignment<.6||left>9.)return false;
  state=state==Pickup?Boarding:Leaving;animation=0;return true;
 }
 void tick(double dt,double progress,double before,double after,bool onRoute){
  if(state!=Trip)return;
  cool-=dt;duration+=dt;
  if(before>4.5&&before-after>dt*8.&&cool<=0.){shocks++;cool=3.;}
  if(!onRoute)return;
  furthest=std::max(furthest,progress);
  if(std::abs(after)*3.6<15.72)slow=std::min(slow+dt,30.+furthest*.09);
 }
 void step(double dt,int id){
  if(state!=Boarding&&state!=Leaving)return;
  animation=std::min(1.,animation+dt/1.85);
  if(animation<1.)return;
  if(state==Boarding){state=Trip;return;}
  state=Receipt;completed++;earnings+=amount();served[id]=true;
 }
};
}
