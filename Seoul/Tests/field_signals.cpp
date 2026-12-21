#include "../Source/Seoul/Public/CityField.h"
#include "../Source/Seoul/Public/Crosswalk.h"
#include <cassert>
#include <iostream>

int main(){
 using namespace SeoulField;
 Packet p;
 p.sent=100000;
 p.data[0]={2,85};p.data[2]={0,250};
 int axes[2]={0,2};
 assert(p.indicated(0,104000)==2);
 assert(p.indicated(0,108500)==-1);
 assert(p.indicated(2,112001)==-1);
 assert(p.indicated(2,98000)==-1);
 assert(p.indicated(-1,101000)==-1);
 auto v=Pair::offline(20.,0);
 assert(p.apply(v,axes,101000)==2&&v[0]==Lamp::Green&&v[1]==Lamp::Red);
 p.data[2]={2,20};
 assert(p.apply(v,axes,101000)==0);
 p.data[2]={0,2401};
 assert(p.indicated(2,101000)==-1);
 p.walk[0]={2,250};
 p.walk[4]={0,250};
 assert(p.walking(0,102000,22.)==2);
 assert(p.walking(0,102000,24.)==0);
 assert(p.walking(4,103000,2.)==0);
 assert(p.walking(8,102000)==-1&&p.walking(0,112001)==-1);
 p.data[2]={2,70};
 assert(p.walking(0,105000)==0);
 p.data[2]={0,210};
 assert(p.walking(0,105000)==2);
 p.walk[6]={1,120};
 assert(p.walking(6,103000)==0);
 SeoulWalk::Crossing zebra;
 zebra.controlled=true;
 using Phase=SeoulWalk::Phase;
 auto step=[&](bool observed,bool empty=true,bool done=false){
  zebra.step(.02,true,empty,done,observed);
 };
 for(int i=0;i<500;i++)step(false);
 assert(!zebra.hold());
 step(true);assert(zebra.phase==Phase::Slow);
 step(false);assert(zebra.phase==Phase::Release);
 for(int i=0;i<400;i++)step(true,false);
 assert(zebra.phase==Phase::Clear);
 step(false);assert(!zebra.permit()&&zebra.phase==Phase::Release);
 for(int i=0;i<450;i++)step(true);
 assert(zebra.permit());
 for(int i=0;i<100;i++)step(false,false);
 assert(zebra.permit());
 for(int i=0;i<200;i++)step(false,true,true);
 assert(!zebra.hold());
 Transition q;
 q.begin(Pair::offline(1.,0));
 double clear=0.;int previous=0;int changes=0;
 for(int k=0;k<90000;k++){
  double t=k*.04;
  auto base=Pair::offline(t,0);
  if((k/275)%3==1)base={{Lamp::Red,Lamp::Green}};
  if((k/275)%3==2)base={{Lamp::Green,Lamp::Red}};
  q.advance(base,.04);
  int i=q.shown.active();
  if(i<0)clear+=.04;
  else {
   assert(q.shown[1-i]==Lamp::Red);
   if(i!=previous){assert(clear>=.94);++changes;}
   clear=0.;previous=i;
  }
 }
 assert(changes>140);
 std::cout<<"Verified stale readings, missing axes, conflicts and "<<changes<<" changes\n";
}

#include "../Source/Seoul/Public/RoadStencil.h"
#include "../Source/Seoul/Public/ElevatedRail.h"
namespace {
struct CheckFieldMath {
 CheckFieldMath(){
  using namespace SeoulPaint;
  // Drape a 4 x 4 m marking across both halves of a sloping 2 x 3 m road.
  const Vertex quad[]={{{-1.,-.5},{0,0}},{{3.,-.5},{1,0}},{{3.,3.5},{1,1}},{{-1.,3.5},{0,1}}};
  const Corner tile[]={{{0,0},13},{{2,0},14},{{2,3},17},{{0,3},16}};
  double area=0.;
  auto render=[&](const Vertex* face,const double* z){
   for(int i=0;i<3;i++){
    XY p=face[i].p;
    assert(std::abs(z[i]-(13+p.x*.5+p.y))<1.e-8);
    assert(std::abs(face[i].uv.x-(p.x+1)*.25)<1.e-7);
    assert(std::abs(face[i].uv.y-(p.y+.5)*.25)<1.e-7);
   }
   area+=.5*std::abs((face[2].p-face[0].p).det(face[1].p-face[0].p));
  };
  clip(quad,tile[0],tile[1],tile[2],render);
  clip(quad,tile[3],tile[2],tile[0],render);
  assert(std::abs(area-6.)<1.e-6);
  // The published duration constrains the cruise speed, never the stop position.
  for(double length:{821.,1123.,1205.,1795.})for(double goal:{60.,90.,120.,240.}){
   ElevatedRail::Run motion(length,goal);
   assert(std::abs(motion.duration-std::max(goal,ElevatedRail::Run(length).duration))<.0001);
   assert(motion.cruise<=ElevatedRail::limit);
   auto end=motion.at(motion.duration);
   assert(end.distance==length&&end.velocity==0.);
   double last=0.;
   for(double s=0.;s<motion.duration;s+=.03125){
    auto frame=motion.at(s);assert(frame.distance>=last&&frame.velocity<=20.0001);last=frame.distance;
   }
  }
 }
} validateRoadMath;
}
