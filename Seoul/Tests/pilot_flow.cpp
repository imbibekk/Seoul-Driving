// Standalone geometry, right-of-way and directed continuation checks.
#include "LaneFixture.h"
#include <iostream>
#include "StreetFlow.h"
#include "StreetBend.h"
#include "PilotDriver.h"
#include "TrailClearance.h"
static void trailClearance(){
 // Isolated six-metre two-way street. Test the full footprint including
 // parallel grazing and identical plan views on different levels.
 Bytes raw;
 auto add=[&](auto value){
  auto b=reinterpret_cast<const uint8_t*>(&value);
  raw.insert(raw.end(),b,b+sizeof(value));
 };
 add(0x52544531);add(2);add(2);add(1);
 for(float x:{-50.f,50.f}){add(x);add(0.f);add(0.f);add(1);add(-1);}
 for(int i:{1,0}){add(i);add(6.f);add(8.f);add(0);add(2);add(uint64_t(1));}
 add(0.f);add(0.f);add(0.f);add(0);
 Network road;
 LANE_CHECK(road.load(raw.data(),raw.size()));
 auto overlaps=[&](XY a,XY b){return SeoulTrail::overlapsSurface(road,a,b,1.,[](XY){return 0.;});};
 LANE_CHECK(overlaps({0,-20},{0,20}));
 LANE_CHECK(overlaps({-30,4.1},{30,4.1}));
 LANE_CHECK(!overlaps({-30,4.4},{30,4.4}));
 LANE_CHECK(!overlaps({52.,-9},{52.,10}));
 for(auto& e:road.links)e.flags=2;
 for(auto& n:road.nodes)n.z=6.;
 LANE_CHECK(!overlaps({30,-20},{20,20}));
 for(auto& n:road.nodes)n.z=-5.;
 LANE_CHECK(!overlaps({0,-20},{0,20}));
 road.nodes[1].z=5.;
 LANE_CHECK(overlaps({0,-20},{0,20}));
}

static void pathSamples(){
 SeoulRoads::Path path;
 size_t cursor=0;
 LANE_CHECK(path.scan(5.,cursor).s==0.);
 auto check=[&](double s){
  auto a=path.at(s),b=path.scan(s,cursor);
  LANE_CHECK(a.id==b.id&&a.s==b.s&&a.z==b.z&&(a.p-b.p).size2()==0.);
  LANE_CHECK((path.bearing(s,cursor)-path.heading(s)).size2()==0.);
 };
 for(int j=0;j<140;++j){
  path.add({j*.67,std::sin(j*.7)},j*.031,j);
  if(j<2)for(double s:{-2.,0.,1.,3.})check(s);
 }
 for(int i=0;i<2;++i)for(double s=-2.;s<=path.length()+5.;s+=.55)check(s);
 for(int j=139;j>=0;--j){
  double s=path.track[j].s;
  check(s+.00001);check(s);check(s-.00001);
  LANE_CHECK(path.scan(s,cursor).id==std::min(j+1,139));
 }
}

static void tightExit(){
 using namespace SeoulFlow;
 auto check=[](XY position,XY dir,double height,double speed,double degrees,double from,double width){
  Intent car;car.set({position,dir},height,speed,nullptr,0.);
  double gap=1.e6;
  return sweptExit(car,{0.,0.},{1.,0.},0.,width,degrees*.017453292519943,from,2.365,gap)?gap:-1.;
 };
 const XY west{-1.,0.},road{12.,-3.2};
 // Two skew branches of Wangsan-ro. Keep the converging bumper out
 // of the through vehicle's swept rear corner, not vice versa.
 const Body through{{5995.71,-681.21},XY{-1.,.01}.unit()};
 const Body branch{{5995.20,-684.68},XY{-.45,.89}.unit()};
 LANE_CHECK(mergeGap(branch,through,0.)>.35);
 LANE_CHECK(mergeGap(through,branch,0.)==.045);
 LANE_CHECK(mergeGap(branch,through,6.)==.045);
 LANE_CHECK(mergeGap(branch,Body{through.p,branch.u},0.)==.045);
 const Body turning{{5993.12,-681.14},XY{-1.,-.04}.unit()};
 const Body following{{5994.89,-684.42},XY{-.70,.72}.unit()};
 LANE_CHECK(mergeGap(following,turning,0.)>.35);
 LANE_CHECK(mergeGap(turning,following,0.)==.045);
 LANE_CHECK(mergeGap(following,turning,5.)==.045);
 const Body aheadAtBend{{5992.04,-681.17},XY{-1.,-.02}.unit()};
 LANE_CHECK(mergeGap(following,aheadAtBend,0.)>.35);
 LANE_CHECK(mergeGap(aheadAtBend,following,0.)==.045);
 // Symmetric lanes on a narrow undivided street. The waiting vehicle
 // must stay out of the bumper arc but keep the road behind it moving.
 const auto clearance=check(road,west,0.,4.,120.,8.,6.4);
 LANE_CHECK(clearance>3.8&&clearance<4.);
 LANE_CHECK(check({8.1,-3.2},west,0.,0.,120.,-3.,6.4)==0.);
 LANE_CHECK(check({5.,-3.2},west,0.,2.,120.,4.,6.4)<0.);
 LANE_CHECK(check(road,west,0.,11.,120.,8.,6.4)<0.);
 LANE_CHECK(check(road,west,4.,0.,120.,8.,6.4)<0.);
 LANE_CHECK(check(road,west,0.,0.,-120.,8.,6.4)<0.);
 LANE_CHECK(check(road,west,0.,0.,120.,-6.1,6.4)<0.);
 LANE_CHECK(check(road,west,0.,0.,90.,8.,6.4)<0.);
 LANE_CHECK(check(road,west,0.,0.,120.,8.,10.)<0.);
 LANE_CHECK(check(road,{1.,0.},0.,0.,120.,8.,6.4)<0.);
 LANE_CHECK(check({12.,3.2},west,0.,0.,120.,8.,6.4)<0.);
}
int main(int argc,char** argv){
 tightExit();
 pathSamples();
 trailClearance();
 using namespace SeoulFlow;
 {
  // A rear coach keeps room for a turn at Dongil-ro, allowing a
  // parallel vehicle on the next lane and a different deck to pass.
  Body coach{{0.,0.},{1.,0.},5.38,1.33};
  Intent car;
  car.set({{13.,-3.},{1.,0.},2.3,.97},1.,.2,nullptr,0.);
  car.hasProfile=true;
  LANE_CHECK(coachTurnGap(coach,1.,car)>1.e5);
  car.future[6]={21.,-.8};car.axis[6]={.6,.8};
  LANE_CHECK(coachTurnGap(coach,1.,car)>4.&&coachTurnGap(coach,1.,car)<4.4);
  LANE_CHECK(coachTurnGap(coach,8.,car)>1.e5);
  car.hasProfile=false;
  LANE_CHECK(coachTurnGap(coach,1.,car)>1.e5);
 }
 auto crossing=[](double z,double offset,double speed){
  Intent a,b;Hold ah,bh;
  a.set({{-12.,0.},{1.,0.}},0.,7.,nullptr,0.);
  b.set({{0.,-offset},{0.,1.}},z,speed,nullptr,0.);
  reserve(0,a,ah,1,b,bh);
  return std::make_pair(ah.by,bh.by);
 };
 LANE_CHECK(crossing(0.,12.,7.)==std::make_pair(-1,0));
 LANE_CHECK(crossing(0.,2.,7.)==std::make_pair(1,-1));
 LANE_CHECK(crossing(2.47,12.,7.)==std::make_pair(-1,-1));
 LANE_CHECK(sameSurface(2.47,0.,true)&&sameSurface(-21.,-20.2));
 LANE_CHECK(crossing(4.,12.,7.)==std::make_pair(-1,-1));
 Hold near;near.set(3.,2);near.consume(1.2);
 LANE_CHECK(near.by==2&&std::abs(near.gap-1.8)<1.e-6);
 near.consume(-1.);LANE_CHECK(std::abs(near.gap-1.8)<1.e-6);
 near.consume(2.);LANE_CHECK(near.gap==0.);
 Intent a,b;Hold ah,bh;
 a.set({{0.,0.},{1.,0.}},0.,12.,nullptr,0.);
 b.set({{1.,3.2},{1.,0.}},0.,9.,nullptr,0.);
 reserve(0,a,ah,1,b,bh);
 LANE_CHECK(ah.by<0&&bh.by<0);
 // An on-ramp joins after descending to the through road. The same
 // plan view must not reserve a space for a deck that stays overhead.
 auto diverging=[](bool staysHigh){
  Intent through,ramp;Hold stay,give;
  through.set({{0.,0.},{1.,0.}},0.,9.,nullptr,0.);
  ramp.set({{-4.,4.},{1.,0.}},3.1,8.,nullptr,0.);
  through.hasProfile=ramp.hasProfile=true;
  for(int i=0;i<Intent::N;i++){
   ramp.future[i].y=std::max(0.,4.-.32*i);
   ramp.level[i]=staysHigh?3.1:std::max(0.,3.1-.16*i);
  }
  ramp.orient();reserve(0,through,stay,1,ramp,give);
  return std::make_pair(stay.by,give.by);
 };
 LANE_CHECK(diverging(true)==std::make_pair(-1,-1));
 LANE_CHECK(diverging(false)==std::make_pair(-1,0));
 Body sedan{{0.,0.},{1.,0.}},bus{{0.,3.},{1.,0.},5.38,1.33};
 LANE_CHECK(sedan.gap(bus)>.6&&bus.gap(sedan)>.6);
 Body waiting{{5752.65,122.64},XY{-.74,-.68}.unit()};
 Body own{{5755.09,120.98},XY{-.85,-.52}.unit()};
 LANE_CHECK(queuedAtSignal(own,waiting,-3)&&!queuedAtSignal(own,waiting,-5));
 waiting.u=waiting.u*(-1.);LANE_CHECK(!queuedAtSignal(own,waiting,-3));
 waiting.u=own.u;waiting.p=own.p+own.u*14.;LANE_CHECK(!queuedAtSignal(own,waiting,-3));
 bus.u={0.,1.};LANE_CHECK(sedan.gap(bus)<0&&bus.gap(sedan)<0);
 {
  // Stopped drivers may not pivot into a neighbour. While rolling,
  // heading catches up at a rate limited by the distance travelled.
  XY straight{1.,0.},left{0.,-1.},right{0.,1.};
  LANE_CHECK(rollingHeading(straight,left,0.).dot(straight)==1.);
  LANE_CHECK(rollingHeading(straight,left,-.01).dot(straight)==1.);
  LANE_CHECK(rollingHeading(straight,right,8.).dot(right)==1.);
  for(auto turn:{left,right}){
   auto actual=rollingHeading(straight,turn,.465);
   LANE_CHECK(std::abs(actual.dot(turn)-std::sin(.1))<1.e-10);
   LANE_CHECK(std::abs(actual.dot(straight)-std::cos(.1))<1.e-10);
  }
  // Even a brief bumper sweep between the longer prediction intervals
  // must block forward motion. Ignore receding, distant or opposing cars.
  Body prior{{0.,0.},straight},next{{.31,0.},straight},lead{{4.84,2.2},straight};
  auto turn=[&](double seconds){
   Body sample=lead;
   if(seconds>=.31&&seconds<=.39)sample.u={std::cos(.22),std::sin(.22)};
   return sample;
  };
  LANE_CHECK(closingCorner(prior,next,lead,2.,turn));
  LANE_CHECK(!closingCorner(next,prior,lead,2.,turn));
  LANE_CHECK(!closingCorner(prior,next,lead,5.,turn));
  LANE_CHECK(!closingCorner(prior,next,lead,2.,[&](double){return lead;}));
  auto away=lead;away.p.x=7.;
  LANE_CHECK(!closingCorner(prior,next,away,2.,turn));
  away=lead;away.u={-1.,0.};
  LANE_CHECK(!closingCorner(prior,next,away,2.,turn));
 }
 // A yield must clear the future body at a perpendicular meeting, including
 // the turning vehicle's rear, before the waiting vehicle moves again.
 {
  // Sajik-ro. Two cars had halted on parallel tracks 2.63 m apart.
  Intent west,other;
  west.set({{0.,0.},{-1.,0.}},0.,0.,nullptr,0.);
  other.set({{-.53,2.63},{-1.,0.}},0.,0.,nullptr,0.);
  LANE_CHECK(parallelWait(west,other,11.,9.));
  LANE_CHECK(!parallelWait(west,other,9.,9.));
  LANE_CHECK(!parallelWait(west,other,11.,7.));
  other.speed=.12;
  LANE_CHECK(!parallelWait(west,other,11.,9.));
  other.speed=-.12;
  LANE_CHECK(!parallelWait(west,other,11.,9.));
  other.speed=0.;other.z=5.;
  LANE_CHECK(!parallelWait(west,other,11.,9.));
  other.z=0.;other.end=0.;
  LANE_CHECK(agreedExit(west,other));
  west.speed=-.01;
  LANE_CHECK(!agreedExit(west,other));
  west.speed=-2.;
  LANE_CHECK(!agreedExit(west,other));
  west.speed=0.;other.speed=-.5;
  LANE_CHECK(!agreedExit(west,other));
  other.speed=0.;
  LANE_CHECK(!blocksExit(.145,.161,true));
  LANE_CHECK(blocksExit(.145,.161,false));
  LANE_CHECK(blocksExit(.123,.161,true));
  LANE_CHECK(blocksExit(.14,.42,true));
  other.speed=1.;
  LANE_CHECK(!agreedExit(west,other));
  other.speed=0.;other.end=1.;
  LANE_CHECK(!agreedExit(west,other));
  other.end=0.;west.speed=2.;
  LANE_CHECK(!agreedExit(west,other));
  west.speed=0.;
  // Staying clear at rest is insufficient if the exit swings into the lane.
  west.future[2].y=1.8;
  LANE_CHECK(!agreedExit(west,other));
  LANE_CHECK(!parallelWait(west,other,11.,9.));
  west.set({{0.,0.},{-1.,0.}},0.,0.,nullptr,0.);
  other.set({{-5.,.2},{-1.,0.}},0.,0.,nullptr,0.);
  LANE_CHECK(!parallelWait(west,other,11.,9.));
  other.set({{-.53,2.63},{1.,0.}},0.,0.,nullptr,0.);
  LANE_CHECK(!parallelWait(west,other,11.,9.));
 }
 Intent car;
 car.set({{0.,-3.4},{0.,1.}},0.,0.,nullptr,0.);
 Body close{{-3.,0.},{1.,0.}};
 LANE_CHECK(!canPass(close,car,.2));
 close.p.x=-3.8;
 LANE_CHECK(canPass(close,car,.2));
 car.end=0.;LANE_CHECK(canPass(close,car,.2));
 car.active=false;LANE_CHECK(!canPass(close,car,.2));
 car.active=true;for(auto& v:car.future)v=car.future[0];
 LANE_CHECK(!canPass(close,car,.2));
 // A bumper held before a red light does not consume that stop. Once it
 // passes on green, a phase change must leave the car free to clear it.
 Path signals;signals.stops.resize(2);signals.stops[0].s=12.;signals.stops[1].s=20.;
 SeoulPilot::Controller driver;
 auto red=[](const auto&){return true;};
 auto green=[](const auto&){return false;};
 driver.recordEntry(signals,11.99,green);LANE_CHECK(driver.enteredStops==0);
 driver.recordEntry(signals,12.01,red);LANE_CHECK(driver.enteredStops==0);
 driver.recordEntry(signals,12.01,green);LANE_CHECK(driver.enteredStops==1);
 driver.recordEntry(signals,20.02,red);LANE_CHECK(driver.enteredStops==1);
 driver.recordEntry(signals,20.02,green);LANE_CHECK(driver.enteredStops==2);
 Network net;base(net);
 // Jongno's westbound bus can pass behind the northbound car. A
 // future reservation alone must not let them block one another forever.
 // A bus turning across two oncoming approaches needs room for
 // its entire front overhang. A separate level or lane stays open.
 {
  Intent arriving,shuttle;
  shuttle.set({{0.,0.},{0.,1.},5.38,1.33},0.,5.,nullptr,0.);
  arriving.set({{0.,18.},{0.,-1.}},0.,3.,nullptr,0.);
  arriving.hasProfile=true;
  // Already in the sweep. Physical collision guards keep control.
  LANE_CHECK(oncomingCoach(shuttle,arriving)>1.e5);
  arriving.set({{0.,22.4},{0.,-1.}},0.,3.,nullptr,0.);
  arriving.hasProfile=true;
  LANE_CHECK(oncomingCoach(shuttle,arriving)==0.);
  arriving.set({{3.5,24.},{0.,-1.}},0.,3.,nullptr,0.);
  arriving.hasProfile=true;
  LANE_CHECK(oncomingCoach(shuttle,arriving)>1.e5);
  for(int j=2;j<shuttle.N;++j)shuttle.future[j].x=std::min(3.5,.42*(j-1));
  shuttle.orient();
  const double gap=oncomingCoach(shuttle,arriving);
  LANE_CHECK(gap<5.);
  shuttle.z=8.;
  LANE_CHECK(oncomingCoach(shuttle,arriving)>1.e5);
  shuttle.z=0.;shuttle.end=0.;
  LANE_CHECK(oncomingCoach(shuttle,arriving)>1.e5);
 }
 // Left turn from the side street on Bogungmun-ro. Hold only if the
 // coach is waiting, and only while its swept path is currently clear.
 {
  Intent arriving,shuttle;
  shuttle.set({{0.,0.},{1.,0.},5.38,1.33},0.,0.,nullptr,0.);
  arriving.set({{11.,7.},{0.,-1.}},0.,1.5,nullptr,0.);
  arriving.hasProfile=true;
  for(int j=4;j<arriving.N;j++)
   arriving.future[j]={11.-(j-4)*arriving.step,std::max(-3.2,7.-j*arriving.step)};
  arriving.orient();
  LANE_CHECK(oncomingCoach(shuttle,arriving)>1.e5);
  LANE_CHECK(oncomingCoach(shuttle,arriving,true)<4.);
  arriving.z=7.;
  LANE_CHECK(oncomingCoach(shuttle,arriving,true)>1.e5);
  arriving.z=0.;arriving.axis[7]={1.,0.};
  LANE_CHECK(oncomingCoach(shuttle,arriving,true)>1.e5);
 }
 Intent coach,north;
 coach.set({{959.52,410.64},{-1.,.03},5.38,1.33},0.,0.,nullptr,0.);
 north.set({{954.31,416.22},{-.16,-.99}},0.,0.,nullptr,0.);
 LANE_CHECK(coachCrossesFirst(coach,north));
 // Jongno 2-ga. A turning car also clears the parked coach, but
 // the two moving vehicles must still go one at a time.
 north.set({{954.31,416.2},{-.16,-.99}},0.,0.,nullptr,0.);
 for(int i=1;i<north.N;++i)north.future[i]={954.31-i*.8,416.2-i*.1};
 north.orient();
 LANE_CHECK(canPass(coach.shape,north,.22)&&coachCrossesFirst(coach,north));
 north.shape.p.y=413.3;
 LANE_CHECK(!coachCrossesFirst(coach,north));
 north.shape.p.y=416.22;north.z=5.;
 LANE_CHECK(!coachCrossesFirst(coach,north));
 // Wangsan-ro. The bus's rear corner needs space beside a stopped
 // car, but the car can first pull ahead on its own straight lane.
 Intent citybus,right;
 citybus.set({{0.,0.},{1.,0.},5.38,1.33},0.,0.,nullptr,0.);
 right.set({{1.,2.85},{1.,0.}},0.,0.,nullptr,0.);
 LANE_CHECK(!carClearsTail(citybus,right));
 for(int i=2;i<citybus.N;i++)citybus.future[i].y=(i-1)*.78;
 citybus.orient();LANE_CHECK(carClearsTail(citybus,right));
 right.z=5.;LANE_CHECK(!carClearsTail(citybus,right));right.z=0.;
 right.speed=.6;LANE_CHECK(!carClearsTail(citybus,right));right.speed=0.;
 right.set({{1.,2.31},{1.,0.}},0.,0.,nullptr,0.);
 LANE_CHECK(!carClearsTail(citybus,right));
 // A failed reservation must not keep getting the next turn in a ring.
 ClearTurn choice;
 choice.consider(1,2.7,90.);choice.consider(4,8.4,2.);
 LANE_CHECK(choice.slot<0);
 choice.consider(30,8.4,5.1);choice.consider(9,5.7,30.);
 choice.consider(30,8.4,10.);LANE_CHECK(choice.slot==9);
 choice.consider(15,7.5,24.);LANE_CHECK(choice.slot==15);
 // Skew queue. Steering immediately would put the leading car
 // inside the 45 mm hard margin. A straight roll increases it.
 {
  Body front{{0.,0.},{1.,0.}},rear{{-4.546,0.},{.98,-std::sqrt(1.-.98*.98)}};
  rear.p.y=-(rear.width+front.width*rear.u.x-front.length*rear.u.y+.0452+4.546*rear.u.y)/rear.u.x;
  Body turn{{.0065,0.},XY{1.,.00139}.unit()};
  LANE_CHECK(front.gap(rear)>.045&&turn.gap(rear)<.045);
  LANE_CHECK(leaveStraight(front,turn,rear));
  turn.p.x=-.0065;LANE_CHECK(!leaveStraight(front,turn,rear));
  turn.p.x=.0065;turn.p.y=-.002;LANE_CHECK(!leaveStraight(front,turn,rear));
  turn.p.y=0.;rear.p.y-=.2;LANE_CHECK(!leaveStraight(front,turn,rear));
 }
 // Two lanes of 356408 curve at different points. The rear car
 // still follows the approach heading as the front looks ahead.
 {
  Body front{{0.,0.},XY{.0034,1.}.unit()},rear{{.914,-4.63},XY{.4498,.8931}.unit()};
  const auto side=XY{-rear.u.y,rear.u.x};
  rear.p=rear.p+side*(rear.gap(front)-.04637);
  const XY motion=XY{.4501,.8930}.unit();
  Body next{motion*.02,rollingHeading(front.u,XY{-.012,1.}.unit(),.02)};
  LANE_CHECK(front.gap(rear)>.045&&next.gap(rear)<.045);
  const auto stuck=next;
  LANE_CHECK(followApproach(front,next,rear,.02));
  LANE_CHECK(next.gap(rear)>front.gap(rear)&&next.u.dot(front.u)>.99998);
  next=stuck;LANE_CHECK(!followApproach(front,next,rear,-.02));
  next.p=XY{0.,.02};LANE_CHECK(!followApproach(front,next,rear,.02));
  next=stuck;rear.p=rear.p+side*.003;
  LANE_CHECK(!followApproach(front,next,rear,.02));
 }
 ClearTurn alternation;
 alternation.consider(16,8.4,29.);alternation.consider(17,8.4,299.);
 LANE_CHECK(alternation.slot==17);
 alternation.consider(16,8.4,301.);LANE_CHECK(alternation.slot==17);
 Intent head,tail;
 head.set({{4.,0.},{1.,0.}},0.,4.,nullptr,0.);
 tail.set({{0.,3.2},{1.,0.}},0.,3.,nullptr,0.);
 head.hasProfile=tail.hasProfile=true;
 double stop=99.;
 LANE_CHECK(!staggerTurn(head,tail,stop));
 // Eastbound through Donggyo. A shallow curve may be just as tight
 // as a corner if the adjacent car is travelling straight.
 for(int i=3;i<head.N;i++)head.future[i].y=(i-2)*.356;
 head.orient();
 LANE_CHECK(staggerTurn(head,tail,stop)&&stop==0.);
 for(int i=3;i<head.N;i++)head.future[i].y=-(i-2)*.356;
 head.orient();LANE_CHECK(!staggerTurn(head,tail,stop));
 for(int i=3;i<head.N;i++)head.future[i]={7.2,(i-2)*head.step};
 head.orient();
 LANE_CHECK(staggerTurn(head,tail,stop)&&stop==0.);
 tail.z=8.;
 LANE_CHECK(!staggerTurn(head,tail,stop));
 // Repeat a route on the same controller. No permission to cross a
 // signal from the prior trip can carry into this one.
 auto start=net.nodes[net.links[0].a];
 signals.add(start.p,start.z,0);signals.add(start.p+net.dir(0)*30.,start.z,0);
 driver.begin(net,signals);LANE_CHECK(driver.enteredStops==0&&!driver.offPath);
 driver.recordEntry(signals,25.,green);LANE_CHECK(driver.enteredStops==2);
 driver.begin(net,signals);driver.recordEntry(signals,14.,red);
 LANE_CHECK(driver.enteredStops==0);
 // Wangsimni-ro. The queued car lies across the inside of a right
 // turn. An adjacent parallel road or different deck must remain free.
 Path corner;
 corner.add({0.,-9.},0.,2);corner.add({0.,-1.},0.,2);
 corner.add({-.8,-.2},0.,2);corner.add({-1.5,0.},0.,2);corner.add({-20.,0.},0.,2);
 Intent turning,parked;
 turning.set({{0.,-9.},{0.,1.}},0.,4.1,&corner,0.);
 parked.set({{3.2,0.},{-1.,0.}},0.,0.,nullptr,0.);
 LANE_CHECK(waitOutsideBend(turning,parked,corner,0.,stop)&&stop>=0.&&stop<5.);
 parked.z=4.;LANE_CHECK(!waitOutsideBend(turning,parked,corner,0.,stop));
 parked.z=0.;parked.shape.p.x=7.;
 LANE_CHECK(!waitOutsideBend(turning,parked,corner,0.,stop));
 parked.shape.p.x=6.;parked.shape.length=5.38;parked.shape.width=1.33;
 LANE_CHECK(waitOutsideBend(turning,parked,corner,0.,stop));
 parked.shape.p.x=10.;LANE_CHECK(!waitOutsideBend(turning,parked,corner,0.,stop));
 auto patch=file("Connections.bin");
 LANE_CHECK(net.loadConnections(patch.data(),patch.size()));
 feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);memorial(net);decks(net);RoadLevels::Map levels;passages(net,&levels);sections(net,&levels);bars(net);
 // Godeok-ro has opposing side streets only two metres apart, represented
 // by different signal groups. A straight movement needs the same fallback
 // phase at both. Mapo-daero has a turn between two distinct controls.
 DeckExits exits;
 exits.build(net);
 // Susaek-ro, eastbound above the riverside cut. The next route ID
 // has already appeared at x=-5263.14, but five metres of deck remain.
 Sample transition{{-5263.14,672.80},-23.72,0.,213414};
 LANE_CHECK(exits.support(net,transition)==213413);
 auto unrelated=transition;unrelated.z-=4.;
 LANE_CHECK(exits.support(net,unrelated)==213414);
 unrelated=transition;unrelated.p.y+=10.;
 LANE_CHECK(exits.support(net,unrelated)==213414);
 transition.p=net.nodes[net.links[213414].a].p+net.dir(213414)*.2;
 LANE_CHECK(exits.support(net,transition)==213414);
 SignalClocks clocks;
 clocks.build(net,[](int id){return id==5672;});
 for(int group=0;group<int(net.lights.size());++group){
  if(clocks.forGroup(group)==group)continue;
  std::cout<<"Clock at "<<group<<" follows "<<clocks.forGroup(group)<<"\n";
  LANE_CHECK(clocks.forGroup(clocks.forGroup(group))==clocks.forGroup(group));
 }
 LANE_CHECK(clocks.forGroup(5673)==5672);
 LANE_CHECK(clocks.forGroup(953)!=clocks.forGroup(6727));
 for(int phase:{0,1})for(int tick=0;tick<300;tick++)
  LANE_CHECK(lamp(tick*.1,clocks.forGroup(5672),phase)==lamp(tick*.1,clocks.forGroup(5673),phase));
 clocks.build(net,[](int){return true;});
 for(int group=0;group<int(net.lights.size());++group)LANE_CHECK(clocks.forGroup(group)==group);
 std::cout<<"Superseded "<<net.hiddenTraces()<<" duplicate deck segments.\n";
 for(int id:{687559,687606})LANE_CHECK(!net.activeLink(id));
 for(auto location:{XY{-1401.83,166.18},XY{-1587.38,283.00}}){
  auto fix=net.snap(location,{},12.,location.x>-1500.?17.332:21.271,true);
  LANE_CHECK(fix.id>=0&&(net.links[fix.id].flags&Network::gradedFlag)&&net.activeLink(fix.id));
  LANE_CHECK(net.links[fix.id].way==(location.x>-1500.?99364603ULL:825346355ULL));
 }
 auto speed=file("PilotSpeeds.bin");
 LANE_CHECK(speed.size()>28&&!net.loadSpeeds(speed.data(),speed.size()-1));
 auto bad=speed;int32_t over=300;
 std::memcpy(bad.data()+bad.size()-4,&over,4);
 LANE_CHECK(!net.loadSpeeds(bad.data(),bad.size()));
 bad=speed;std::memcpy(bad.data()+20,bad.data()+12,4);
 LANE_CHECK(!net.loadSpeeds(bad.data(),bad.size()));
 LANE_CHECK(net.loadSpeeds(speed.data(),speed.size()));
 auto bytes=file("PilotRules.bin");
 SeoulPilot::Rules rules;
 LANE_CHECK(rules.load(net,bytes.data(),bytes.size()));
 LANE_CHECK(!rules.load(net,bytes.data(),bytes.size()-1));
 LANE_CHECK(!rules.guidance.empty());
 // In the current layout the last record ends in a pair of float coordinates.
 auto corrupt=bytes;
 float nan=std::numeric_limits<float>::quiet_NaN();
 std::memcpy(corrupt.data()+corrupt.size()-4,&nan,4);
 LANE_CHECK(!rules.load(net,corrupt.data(),corrupt.size()));
 LANE_CHECK(!rules.guidance.empty());
 auto hazards=file("PilotTraffic.bin");
 LANE_CHECK(hazards.size()==net.links.size());
 rules.trafficMasks.assign(hazards.begin(),hazards.end());
 // The signal-free 6-to-4 transition at Sinnae 1 Bridge used to trap
 // the outer car at the mouth. Exercise all six ambient lane selectors.
 for(auto seq:{std::vector<int>{329651,329718},std::vector<int>{329720,329719}}){
  auto first=seq[0],last=seq[1];
  auto u=net.dir(first),p=net.nodes[net.links[first].b].p;
  for(unsigned lane=0;lane<=6;lane++){
   auto path=rules.trace(net,seq,0.,net.links[last].len,lane);
   LANE_CHECK(path.length()>89.);
   for(double s=1.;s<path.length()-1.;s+=.1){
    auto q=path.at(s);
    double along=(q.p-p).dot(u);
    if(std::abs(along)>28.)continue;
    auto contact=levels.find(q.p,q.z,1.12,.86,.98);
    LANE_CHECK(contact.road&&contact.inside(.98));
    LANE_CHECK(u.det(q.p-p)>1.32&&path.heading(s).dot(u)>.945);
    if(std::abs(along)<2.8)LANE_CHECK(u.det(q.p-p)<5.4);
   }
  }
 }
 // Guldari entrance, Sinchon Station Road to Seongsan Road.
 // Seoul junction 2500 connects both inbound lanes to different
 // outgoing lanes. Preserve both turns, pacing the faster approach.
 {
  std::vector<int> seq{146019,144198,146020,144422,144424,144425};
  auto outer=rules.trace(net,seq,0.,net.links[seq.back()].len,0);
  auto inner=rules.trace(net,seq,0.,net.links[seq.back()].len,1);
  int checks=0;
  for(double s=0.;s+24.<outer.length()&&s+30.<inner.length();s+=.5){
   auto p=outer.at(s),q=inner.at(s+6.);
   Intent ahead,behind;
   ahead.set({q.p,inner.heading(s+6.)},q.z,7.7,&inner,s+6.);
   behind.set({p.p,outer.heading(s)},p.z,13.2,&outer,s);
   double cap=turningPace(ahead,behind);
   if(cap>100.)continue;
   ++checks;
   LANE_CHECK(cap>5.&&cap<11.);
   LANE_CHECK(turningPace(behind,ahead)>100.);
   ahead.z+=6.;
   LANE_CHECK(turningPace(ahead,behind)>100.);
   ahead.z-=6.;behind.speed=7.;
   LANE_CHECK(turningPace(ahead,behind)>100.);
  }
  LANE_CHECK(checks>1);
 }
 // The narrow turn from Gwangnaru-ro into Gunja-ro used to clip the
 // utility pole at the inside corner on both outer-lane variants.
 LANE_CHECK(net.links[647240].way==967697622&&net.links[645684].way==175357606);
 for(unsigned lane:{2u,5u}){
  auto path=rules.trace(net,{647240,645684,645687},0.,net.links[645687].len,lane);
  auto near=path.nearest({8253.60,2879.56},0.,path.length());
  LANE_CHECK(near.id>=0&&near.score>1.48*1.48);
 }
 // The far lane of Yangnyeong-ro only becomes accessible after the
 // retaining wall ends. Do not cut across the shoulder at the mouth.
 LANE_CHECK(net.links[688006].way==468220712&&net.links[160998].way==521260804);
 {
  auto path=rules.trace(net,{688006,160998,161082},0.,net.links[161082].len,0);
  LANE_CHECK(path.nearest(net.nodes[net.links[688006].b].p,0.,path.length()).score<2.5*2.5);
 }
 // Samyang-ro changes from a long corrected section to two short ones
 // by the shopfront. Rebuilding a cruise at a boundary must not put a
 // nominal outside lane back through the surveyed building footprint.
 {
  constexpr int splice=442273;
  LANE_CHECK(net.links[splice].way==519304016&&rules.bands.count(splice));
  const auto& link=net.links[splice];const double sectionEnd=link.len;
  const auto target=rules.position(net,splice,sectionEnd);
  LANE_CHECK((net.laneAt(splice,sectionEnd,1)-target).length()>3.4);
  for(unsigned lane=1;lane<=6;++lane){
   const auto incoming=rules.trace(net,{442647,446119,442857,splice},0.,sectionEnd,lane);
   const auto outgoing=rules.trace(net,{splice,442189},sectionEnd,net.links[442189].len,lane);
   LANE_CHECK((incoming.track.back().p-target).length()<.01);
   LANE_CHECK((outgoing.track.front().p-target).length()<.01);
   for(double s=1.;s<=7.;s+=.10){
    const auto q=outgoing.at(s).p-net.nodes[link.b].p;
    LANE_CHECK(net.dir(442189).det(q)<3.43);
    LANE_CHECK(outgoing.heading(s).dot(net.dir(442189))>.91);
   }
  }
 }
 int merges=0;
 for(int i=0;i<int(net.links.size());i++){
  LANE_CHECK(hazards[i]<64&&!rules.mergeRequired(i,0)&&!rules.mergeRequired(i,7));
  for(unsigned lane=1;lane<=6;lane++)if(rules.mergeRequired(i,lane)){
   ++merges;
   LANE_CHECK(std::abs(net.lateral(i,lane)-net.lateral(i))>.01);
  }
 }
 LANE_CHECK(merges>100);
 LANE_CHECK(opposingMask(net,rules,388696)!=0);
 for(int i=0;i<int(net.links.size());++i)
  LANE_CHECK((opposingMask(net,rules,i)&~hazards[i])==0);
 ThroughRoads roads;roads.build(net,rules);
 int inspected=0,declinedChoices=0;
 for(const auto& entry:SeoulBend::reviewed){
  int a=entry.entry,b=entry.exit;
  LANE_CHECK(SeoulBend::profile(net,a,b)==&entry&&net.links[a].b==net.links[b].a);
  LANE_CHECK(rules.turn(net,a,b)&&roads.has(a)&&roads.has(b));
  LANE_CHECK(SeoulBend::permits(net,a,b,0));
  for(int variant=1;variant<=6;++variant){
   bool allowed=SeoulBend::permits(net,a,b,variant);
   LANE_CHECK(allowed==!(entry.avoid&(1u<<(variant-1))));
   if(entry.inspect&(1u<<(variant-1)))++inspected;
   if(!allowed)++declinedChoices;
  }
 }
 LANE_CHECK(inspected==3284&&declinedChoices==348);
 LANE_CHECK(!SeoulBend::profile(net,-1,0)&&!SeoulBend::profile(net,0,int(net.links.size())));
 int count=0,restored=0;
 for(int id=0;id<int(net.links.size());id++)if(roads.has(id)){
  LANE_CHECK(rules.accepts(net,id));
  bool through=false;
  net.outgoing(net.links[id].b,[&](int k){through=through||(roads.has(k)&&rules.turn(net,id,k));});
  LANE_CHECK(through);
  ++count;if(net.links[id].width<5.25)++restored;
 }
 LANE_CHECK(count>170000&&restored>100);
 for(int start:{427875,190753,560532,285566}){
  if(!roads.has(start))continue;
  for(unsigned seed=1;seed<105;seed++){
   auto plan=net.cruise(start,seed*97u,950.,[&](int x,int y){return roads.has(y)&&rules.turn(net,x,y);});
   LANE_CHECK(plan.size()>1);
   double length=0.;
   for(size_t i=1;i<plan.size();i++)length+=net.links[plan[i]].len;
   LANE_CHECK(length>949.99||plan.size()==551);
  }
 }
 // At Sinchon railway station a short horizon could strand a convoy
 // on the far side of the roundabout. Keep the previous arc out of the
 // candidate list and verify an exit before committing to the short leg.
 {
  int prevented=0;
  for(unsigned seed=0;seed<96;++seed){
   std::unordered_set<int> history{71778,71779,71780,71781};
   auto allowed=[&](int a,int b){return roads.has(b)&&!history.count(net.links[b].b)&&rules.turn(net,a,b);};
   double target=-.1;
   for(int k:{145970,145972,145974,145977,145980,145982,145985,145987,145989})target+=net.links[k].len;
   auto shortPlan=net.cruise(145968,seed,target,allowed,true);
   if(shortPlan.back()!=145989)continue;
   auto plan=throughPlan(net,145968,seed,target,allowed);
   LANE_CHECK(plan.size()>1&&plan.back()!=145989);
   for(int k:plan)history.insert(net.links[k].a);
   auto extension=net.cruise(plan.back(),seed,165.,allowed,true);
   LANE_CHECK(extension.size()>1);
   prevented++;
  }
  LANE_CHECK(prevented>0);
 }
 // Through traffic needs an exit from rings before spawning. Compare
 // identical seeds with the old cruise policy on request, without traffic
 // state, turn exceptions, timeouts or any post-spawn retirement.
 bool full=argc==2&&std::string(argv[1])=="--city";
 // A cruise that runs short must decline the assignment instead of
 // sending a car into the final junction without a verified way out.
 int declined=0;
 int tested=0,shortened=0,previous=0;
 for(int k=0;k<int(net.links.size());k++)if(roads.has(k)&&net.links[k].width>=5.5&&net.links[k].len>5.){
  if(!full&&k%773)continue;
  for(unsigned run=0;run<2;run++){
   ++tested;
   const unsigned variant=1+(k*7u+131u*run)%6u;
   auto allow=[&](int a,int b){return roads.has(b)&&rules.turn(net,a,b)&&SeoulBend::permits(net,a,b,variant);};
   auto seed=k*1297u+1328u*run;
   auto prior=net.cruise(k,seed,1060.,allow);
   if(std::unordered_set<int>(prior.begin(),prior.end()).size()!=prior.size())++previous;
   auto path=throughPlan(net,k,seed,1060.,allow);
   LANE_CHECK(!path.empty()&&path[0]==k);
   if(path.size()==1)++declined;
   else{
    double planned=0.;
    for(size_t i=1;i<path.size();++i)planned+=net.links[path[i]].len;
    LANE_CHECK(planned>=1060.);
   }
   std::unordered_set<int> visited{net.links[k].a};
   double length=0.;
   for(size_t i=0;i<path.size();++i){
    auto& segment=net.links[path[i]];
    if(i)LANE_CHECK(segment.a==net.links[path[i-1]].b&&allow(path[i-1],path[i]));
    LANE_CHECK(visited.emplace(segment.b).second);
    length+=segment.len;
   }
   if(length<710.)++shortened;
  }
 }
 LANE_CHECK(tested>100&&shortened<tested/10);
 std::cout<<declined<<" candidates declined without a through path.\n";
 std::printf("%d ambient routes checked, %d repeated a segment under the old policy, zero repeated nodes now, %d under 710 m.\n",tested,previous,shortened);
 std::printf("Through traffic has a permitted continuation on %d links, %d narrow links.\n",count,restored);
}
