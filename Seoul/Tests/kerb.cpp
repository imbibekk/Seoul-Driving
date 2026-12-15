#include "Kerbside.h"
#include <cassert>
#include <cstdio>
using namespace Kerbside;
int main(){
 assert(contact(2.35,.9,.2)&&contact(0.,1.25,.26)&&!contact(2.8,1.4,.22));
 assert((Pose{0.,0.,0.}.fits()&&!Pose{0.,.48,0.}.fits()&&!Pose{0.,0.,.3}.fits()));
 for(int rate:{20,24,30,60,90,120,144}){
  for(int bearing=0;bearing<360;bearing+=5){
   Hongdae::Motion c;c.metropolitan=true;
   double a=bearing*3.141592653589793/180.,dx=cos(a),dy=sin(a);
   c.heading=a;c.x=11888+dx*start-dy*offset;c.y=-7751+dy*start+dx*offset;
   auto local=[&](double x,double y){return Pose{(x-11888)*dx+(y+7751)*dy,(y+7751)*dx-(x-11888)*dy,c.heading-a};};
   double debt=0;int frame=0;
   for(int j=0;j<rate*6;j++){
    debt+=1./rate;
    while(debt>=tick){
     c.Step(tick,lesson(frame++,c.speed),[&](double x,double y){
      auto p=local(x,y);
      for(double z:{-1.49,0.,1.49})for(double side:{-1.,1.})
       assert(!contact(p.x+z*cos(p.angle)-side*neighbour,p.y+z*sin(p.angle),.92));
      return true;
     });
     debt-=tick;
    }
   }
   auto q=local(c.x,c.y);assert(c.speed==0&&q.fits()&&q.marks()>=99);
  }
 }
 puts("504 parking runs at seven frame rates passed.");
}
