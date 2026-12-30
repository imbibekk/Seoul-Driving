// Read back the game's road data and project the same bus stops as the
// running city. This checks the original paths before the service bends
// installed by the runtime. The actual buses are tested again in Unreal.
#include "LaneFixture.h"
#include "StreetFlow.h"
#include "Crosswalk.h"
#include "../Source/Seoul/Private/MetroCrosswalkFitData.inl"
#include "PilotDriver.h"
#include <iostream>
#include <iomanip>
#include <cstdlib>

using namespace SeoulPilot;

int main(){
 {
  SeoulFlow::Intent turning{};
  SeoulFlow::Body following{{0.,0.},{1.,0.}},creep{{.08,0.},{1.,0.}};
  turning.set({{2.8,2.3},{1.,0.}},0.,.1,nullptr,0.);
  turning.hasProfile=true;
  LANE_CHECK(!SeoulFlow::tailSwing(following,creep,turning));
  turning.future[1]={4.35,2.55};
  turning.axis[1]={cos(.32),sin(.32)};
  LANE_CHECK(creep.gap(turning.shape)>.35);
  LANE_CHECK(SeoulFlow::tailSwing(following,creep,turning));
  LANE_CHECK(!SeoulFlow::tailSwing(creep,following,turning));
  turning.axis[1].y*=-1.;
  LANE_CHECK(!SeoulFlow::tailSwing(following,creep,turning));
  turning.axis[1].y*=-1.;turning.speed=8.;
  LANE_CHECK(!SeoulFlow::tailSwing(following,creep,turning));
  turning.speed=.1;turning.active=false;
  LANE_CHECK(!SeoulFlow::tailSwing(following,creep,turning));
 }
 Network net;
 base(net);
 auto overlay=file("Connections.bin");
 LANE_CHECK(net.loadConnections(overlay.data(),overlay.size()));
 feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);
 RoadLevels::Map levels;
 memorial(net);decks(net);passages(net,&levels);sections(net,&levels);bars(net);
 // Reject double load atomically. Also rebuild the lookup if the
 // primary stop table has been cleared between two levels.
 auto offsets=net.controlledApproaches;
 auto holds=file("PilotBars.bin");
 LANE_CHECK(!net.loadBars(holds.data(),holds.size())&&offsets==net.controlledApproaches);
 net.stopBars.clear();
 LANE_CHECK(net.loadBars(holds.data(),holds.size()));
 auto walks=file("PilotCrossbars.bin");
 // The one curved approach is valid only with the matching register row,
 // branch and surveyed location. A damaged record must fail atomically.
 {
  auto count=net.stopBars.size();
  bool checked=false;
  for(size_t i=16;i+32<=walks.size();i+=32){
   int edge;std::memcpy(&edge,walks.data()+i,4);if(edge!=436995)continue;
   for(int offset:{20,24,28}){
    auto bad=walks;
    if(offset==20){
     float shifted=32.f;std::memcpy(bad.data()+i+offset,&shifted,4);
    }else{
     int invalid=offset==24?17162:436995;
     std::memcpy(bad.data()+i+offset,&invalid,4);
    }
    LANE_CHECK(!net.loadCrossbars(bad.data(),bad.size())&&net.stopBars.size()==count);
   }
   checked=true;
  }
  LANE_CHECK(checked);
 }
 LANE_CHECK(net.loadCrossbars(walks.data(),walks.size())&&offsets==net.controlledApproaches);
 // Jamwon-ro. Stop the incoming car before the oblique A004_A
 // crossing, leaving room for the opposite right turn. Only the
 // side street uses the estimate. The main road keeps its own stripe.
 {
  const auto& line=net.stopBars.at(426544);
  LANE_CHECK(net.links[426544].way==418110858ULL&&line.upstream==426544);
  LANE_CHECK(line.mark==Network::firstCrossbar-25632&&std::abs(line.setback-19.686)<.002);
  LANE_CHECK(net.stopBars.at(426471).mark==161111&&!net.stopBars.count(426474));
  const auto approach=net.trace({426544,426473},0.,24.);
  LANE_CHECK(!approach.stops.empty());
  const auto& wait=approach.stops.front();
  LANE_CHECK(wait.group==3543&&wait.mark==line.mark);
  const double metres=net.links[426544].len-wait.s;
  LANE_CHECK(std::abs(metres-line.setback)<.02&&metres-16.686>=2.99);
  const auto at=approach.at(wait.s);
  LANE_CHECK((at.p-XY{2711.807,6653.368}).length()<.03);
  const auto turn=net.trace({426471,426474},0.,45.);
  SeoulFlow::Body parked{approach.at(wait.s-MotorStop).p,net.dir(426544)};
  for(double d=0.;d<=turn.length();d+=.10){
   const auto pt=turn.at(d);
   SeoulFlow::Body passing{pt.p,turn.heading(d),2.365,1.02};
   LANE_CHECK(parked.gap(passing)>.3);
  }
 }
 // A short segment splits the stop location and the junction.
 {
  XY site{-4471.71,-209.05},normal=XY{-.82,.58}.unit();
  auto clock=SeoulFlow::WalkClock::match(net,site,normal);
  LANE_CHECK(clock.group==1171&&clock.phase==0);
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,normal*-1.).group==1171);
  auto& bar=net.stopBars.at(165618);auto copy=bar;
  bar.upstream=163714;
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,normal).group<0);
  bar=copy;bar.setback=12.;
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,normal).group<0);
  bar=copy;
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,XY{0.,1.}).group<0);
 }
 // Compare all registered, signalized walks with the painted-only
 // rule, then inspect the full-width walks against T-Data lane ends.
 {
  auto bank=file("Footways/Banks.bin");
  Reader rawBanks{bank};
  LANE_CHECK(rawBanks.i()==0x46424b31);
  int n=rawBanks.i(),extra=rawBanks.i();
  LANE_CHECK(n>0&&extra>0&&bank.size()==12u+12u*n+40u*extra);
  rawBanks.cursor+=12u*n;
  auto audit=[&](int siteIndex,XY p,XY u,double half,double width,int record,
                 SeoulFlow::WalkClock full,int previousGroup,uint64_t fittedWay=0){
   if(std::getenv("SEOUL_WALK_AUDIT")&&full.group>=0){
    // Re-evaluate one candidate at a time to identify its exact approach.
    // Store only matches already proven unambiguous in the complete graph.
    decltype(net.stopBars) all;
    all.swap(net.stopBars);
    int witnesses=0;
    for(int k:net.controlledApproaches.at(full.group)){
     net.stopBars.emplace(k,all.at(k));
     auto one=SeoulFlow::WalkClock::match(net,p,u,half,width,record,fittedWay);
     net.stopBars.clear();
     if(one.group!=full.group||one.phase!=full.phase)continue;
     ++witnesses;
     std::cout<<"MATCHED "<<siteIndex<<" "<<std::setprecision(10)<<p.x<<" "<<p.y<<" "<<half<<" "<<width<<" "
              <<full.group<<" "<<full.phase<<" "<<previousGroup<<" "<<k<<" "<<all.at(k).mark<<"\n";
    }
    all.swap(net.stopBars);
    LANE_CHECK(witnesses>0);
   }
  };
  Reader pins{file("PilotWalkSites.bin")},original{file("crossings.bin")};
  LANE_CHECK(pins.i()==0x31575150&&original.i()==0x53435731&&original.i()==n);
  int sites=pins.i(),last=-1,active=0;
  LANE_CHECK(sites==1509&&pins.data.size()==8+32u*sites);
  for(int j=0;j<sites;j++){
   int site=pins.i(),record=pins.i();
   XY p{pins.f(),pins.f()},u{pins.f(),pins.f()};
   double half=pins.f(),width=pins.f();
   LANE_CHECK(site>last&&site<n&&record>=0&&record<Network::crossingRecordCount);
   last=site;
   original.cursor=8+36u*site;
   XY centre{original.f(),original.f()},normal{original.f(),original.f()};
   LANE_CHECK((p-centre).size2()<1.e-8&&(u-normal).size2()<1.e-8);
   LANE_CHECK(std::abs(half-original.f())<.001&&std::abs(width-3.12)<.001);
   original.cursor+=12;
   LANE_CHECK(original.f()>1.5);
   double depth=4.06;
   SeoulFlow::WalkClock::fitBanks(net,record,half,depth);
   // The runtime applies surveyed positions after decoding the source
   // record and before looking up the corresponding pedestrian phase.
   auto beforeFit=SeoulFlow::WalkClock::match(net,p,u,half,width,record);
   uint64_t fittedWay=0;
   for(const auto& q:SeoulCrossings::rows)if(q.id==site){
    LANE_CHECK(q.signal==1&&(p-XY{q.oldX,q.oldY}).length()<.002&&
               (u-XY{q.oldUx,q.oldUy}).length()<.0001&&std::abs(half-q.half)<.002);
    p={q.x,q.y};u={q.ux,q.uy};width=q.width;fittedWay=q.way;
   }
   auto full=SeoulFlow::WalkClock::match(net,p,u,half,width,record,fittedWay);
   if(beforeFit.group>=0){
    LANE_CHECK(full.group==beforeFit.group&&full.phase==beforeFit.phase);
   }
   if(fittedWay&&full.group>=0){
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width,record,fittedWay+10000000000ULL).group<0);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half+.21,width,record,fittedWay).group<0);
   }
   if(site==5817){
    LANE_CHECK(beforeFit.group<0&&full.group==1090&&full.phase==0&&fittedWay==218899412);
    LANE_CHECK((p-XY{13371.947,9360.008}).length()<.002&&std::abs(width-3.8016)<.002);
    auto& line=net.stopBars.at(360871);auto saved=line;
    LANE_CHECK(line.mark==192527);
    line.setback-=6.;
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width,record,fittedWay).group<0);
    line=saved;
   }
   if(site==6082||site==6083){
    const int k=site==6082?370549:370584;
    LANE_CHECK(std::abs(half-6.9)<.01&&full.group==3590&&full.phase==net.phase(3590,net.dir(k)));
    LANE_CHECK(net.stopBars.at(k).mark==Network::firstCrossbar-record);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width,-1).group<0);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width,record+1).group<0);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p+XY{1.,0.},u,half,width,record).group<0);
    if(site==6082){
      LANE_CHECK(std::abs(depth-8.18)<.01);
      LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,3.2,width,record).group<0);
    }
   }
   if(site==259||site==3444){
    // Each queue formerly missed every green. A controlled district
    // centre, a shared axis and the actual holding method are required.
    const bool shortLink=site==259;
    int k=shortLink?14912:238901;
    LANE_CHECK(record==(shortLink?1048:13248));
    LANE_CHECK(full.group==(shortLink?1308:2960)&&full.phase==(shortLink?1:0));
    auto& ink=net.stopBars.at(k);
    LANE_CHECK(ink.mark==(shortLink?230606:-23869));
    auto find=[&](){return SeoulFlow::WalkClock::match(net,p,u,half,width,record);};
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u*-1.,half,width,record).group==full.group);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width,-1).group<0);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p+XY{-u.y,u.x}*.32,u,half,width,record).group<0);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half-.31,width,record).group<0);
    auto originalInk=ink;
    ink.setback-=.38;
    LANE_CHECK(find().group<0);
    ink=originalInk;
    if(shortLink){
     auto& approach=net.links.at(ink.upstream);auto way=approach.way;
     approach.way++;
     LANE_CHECK(find().group<0);
     approach.way=way;
    }
    LANE_CHECK(find().group==full.group);
   }
   audit(site,p,u,half,width,record,full,-2,fittedWay);
   if(full.group>=0)++active;
   if(site==600){
    LANE_CHECK(record==2088&&full.group==766&&full.phase==1);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width).group<0);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half+1.,width,record).group<0);
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p+XY{0.,2.},u,half,width,record).group<0);
   }
  }
  LANE_CHECK(active==253);
  std::cout<<"Legacy pins with a matching phase "<<active<<"\n";
  auto& arm=net.stopBars.at(165618);
  Reader matches{file("PilotWalkLinks.bin")};
  LANE_CHECK(matches.i()==0x314c5750);
  int remaining=matches.i();
  SeoulFlow::WalkAssignment binding;
  LANE_CHECK(remaining==931&&matches.data.size()==8+40u*remaining&&binding.read(matches,0,n+extra));
  int older=0;
  while(remaining&&binding.site<n){
   int index=binding.site;
   original.cursor=8+36u*index;
   XY p{original.f(),original.f()},u{original.f(),original.f()};
   double half=original.f();original.cursor+=12;
   LANE_CHECK(original.f()>1.5);
   Reader enabled{bank};enabled.cursor=12+12u*index;
   LANE_CHECK(enabled.i()==1);
   auto clock=binding.bind(net,index,p,u,half,3.12);
   LANE_CHECK(clock.group>=0&&clock.phase==net.phase(clock.group,net.dir(binding.edge)));
   LANE_CHECK(binding.bind(net,index,p,u,half+.1,3.12).group<0);
   LANE_CHECK(binding.bind(net,index,p+XY{.1,0.},u,half,3.12).group<0);
   if(index==7117)LANE_CHECK(clock.group==1333&&clock.phase==0&&binding.source==26830&&binding.edge==449513);
   if(std::getenv("SEOUL_WALK_AUDIT"))
    std::cout<<"MATCHED "<<index<<" "<<std::setprecision(10)<<p.x<<" "<<p.y<<" "<<half<<" 3.12 "
             <<clock.group<<" "<<clock.phase<<" -3 "<<binding.edge<<" "<<net.stopBars.at(binding.edge).mark<<"\n";
   if(--remaining)LANE_CHECK(binding.read(matches,0,n+extra));
   ++older;
  }
  LANE_CHECK(older==55&&remaining==876);
  int before=0,after=0,delta=0,divided=0,extensions=0,straddling=0,through=0;
  for(int j=0;j<extra;j++){
   XY p{rawBanks.f(),rawBanks.f()},u{rawBanks.f(),rawBanks.f()};
   double half=rawBanks.f();rawBanks.cursor+=12;
   double light=rawBanks.f(),width=rawBanks.f();
   if(remaining&&j+n==binding.site){
    LANE_CHECK(light>1.5);
    auto clock=binding.bind(net,j+n,p,u,half,width);
    LANE_CHECK(clock.group>=0&&clock.phase==net.phase(clock.group,net.dir(binding.edge)));
    LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width).group<0);
    auto wrong=binding;wrong.source++;
    LANE_CHECK(wrong.bind(net,j+n,p,u,half,width).group<0);
    wrong=binding;wrong.group++;
    LANE_CHECK(wrong.bind(net,j+n,p,u,half,width).group<0);
    LANE_CHECK(binding.bind(net,j+n+1,p,u,half,width).group<0);
    LANE_CHECK(binding.bind(net,j+n,p,u*(-1.),half,width).group<0);
    LANE_CHECK(binding.bind(net,j+n,p+XY{.002,0.},u,half,width).group<0);
    LANE_CHECK(binding.bind(net,j+n,p,u,half,width+.2).group<0);
    if(j+n==16681)LANE_CHECK(binding.edge==375542&&binding.source==23403&&clock.group==3573&&clock.phase==0);
    if(std::getenv("SEOUL_WALK_AUDIT")){
     std::cout<<"MATCHED "<<j+n<<" "<<std::setprecision(10)<<p.x<<" "<<p.y<<" "<<half<<" "<<width<<" "
              <<clock.group<<" "<<clock.phase<<" -3 "<<binding.edge<<" "<<net.stopBars.at(binding.edge).mark<<"\n";
    }
    if(--remaining)LANE_CHECK(binding.read(matches,n,n+extra));
    continue;
   }
   if(light<=1.5)continue;
   auto current=SeoulFlow::WalkClock::match(net,p,u);
   auto full=SeoulFlow::WalkClock::match(net,p,u,half,width);
   if(full.group!=current.group||full.phase!=current.phase){
    LANE_CHECK(current.group<0&&full.group>=0);
    int witnesses=0;
    for(int id:net.controlledApproaches.at(full.group)){
     const auto& ink=net.stopBars.at(id);
     if(ink.mark<0||ink.upstream==id||net.phase(full.group,net.dir(id))!=full.phase)continue;
     auto saved=ink;
     net.stopBars.erase(id);
     auto without=SeoulFlow::WalkClock::match(net,p,u,half,width);
     net.stopBars[id]=saved;
     if(without.group<0)++witnesses;
    }
    LANE_CHECK(witnesses<=1);
    if(witnesses)++extensions;
    else if(j+n==10884||j+n==11191){
     const bool west=j+n==11191;
     int k=west?56604:618472;
     auto& line=net.stopBars.at(k);
     LANE_CHECK(full.group==(west?431:1588)&&full.phase==0);
     LANE_CHECK(line.upstream==k&&line.mark==(west?134230:193079));
     LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u*-1.,half,width).group==full.group);
     LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,3.12).group<0);
     LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,4.8,width).group<0);
     auto originalLine=line;line.setback=.05;
     LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,half,width).group<0);
     line=originalLine;
     ++straddling;
    }else{
     // Separate the new direct A058 matches from inferred lane ends.
     bool paint=false;
     for(int id:net.controlledApproaches.at(full.group)){
      auto& bar=net.stopBars.at(id);
      if(bar.mark<0||bar.upstream!=id)continue;
      auto saved=bar;bar.mark=-1;
      auto without=SeoulFlow::WalkClock::match(net,p,u,half,width);
      bar=saved;
      if(without.group<0)paint=true;
     }
     if(paint)++through;else ++divided;
    }
   }
   audit(j+n,p,u,half,width,-1,full,current.group);
   auto saved=arm;arm.mark=-1;
   auto prior=SeoulFlow::WalkClock::match(net,p,u);
   arm=saved;
   if(prior.group>=0)++before;
   if(current.group>=0)++after;
   if(current.group==prior.group&&current.phase==prior.phase)continue;
   ++delta;
   LANE_CHECK((p-XY{-4471.71,-209.05}).size2()<.05*.05&&current.group==1171&&prior.group<0);
  }
  LANE_CHECK(!remaining&&matches.cursor==matches.data.size());
  LANE_CHECK(delta==1&&before+1==after);
  // Seoul 06-0000005152, T-Data site 10. Its 11.19 m crossing
  // covers both eastbound traffic lanes and the measured bar precedes it.
  LANE_CHECK(divided==55&&extensions==181&&straddling==2&&through==34);
  // Wiryeseong-daero, 06-0000019685. A single 45 m crossing covers
  // both carriageways, with a split between the westbound hold and light.
  {
   const XY centre{13345.20215,6939.023438},normal{.893339,.4493834};
   const double half=22.706236,width=7.888673;
   auto clock=[&](){return SeoulFlow::WalkClock::match(net,centre,normal,half,width);};
   LANE_CHECK(clock().group==53&&clock().phase==1);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,centre,normal*-1.,half,width).group==53);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,centre,normal,19.,width).group<0);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,centre+normal*3.,normal,half,width).group<0);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,centre,normal,half,3.12).group<0);
   auto& ink=net.stopBars.at(356415);const auto saved=ink;
   LANE_CHECK(ink.mark==166304&&ink.upstream==356413);
   const XY opposite{13298.29980,6914.64453},back{.8994198,.4370859};
   auto east=SeoulFlow::WalkClock::match(net,opposite,back,23.13598,8.25780);
   LANE_CHECK(east.group==53&&east.phase==1);
   LANE_CHECK(net.stopBars.at(357798).mark==166302);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,opposite,back,17.,8.25780).group<0);
   ink.mark=-1;LANE_CHECK(clock().group<0);ink=saved;
   ink.upstream=356412;LANE_CHECK(clock().group<0);ink=saved;
   ink.setback-=2.;LANE_CHECK(clock().group<0);ink=saved;
  }
  // Olympic-ro: the measured stop is two upstream segments from the
  // pole. A different road, estimated width or mark across the far
  // side of the crossing must not produce this match.
  {
   const XY centre{12925.35254,3909.97815},normal{.36533878,-.93087463};
   auto paired=[&](){return SeoulFlow::WalkClock::match(net,centre,normal,11.944602,6.141458);};
   LANE_CHECK(paired().group==97&&paired().phase==0);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,centre,normal*-1.,11.944602,6.141458).group==97);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,centre,normal,11.944602,3.12).group<0);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,centre,normal,3.2,6.141458).group<0);
   auto& approach=net.links[341278];auto way=approach.way;
   approach.way++;
   LANE_CHECK(paired().group<0);
   approach.way=way;
   auto& bar=net.stopBars.at(342206);auto prior=bar;
   bar.setback=13.;
   LANE_CHECK(paired().group<0);
   bar=prior;
   LANE_CHECK(paired().group==97);
  }
  {
   const XY p{-5453.78369,10719.68164},u{.99058859,-.13687307};
   auto joined=SeoulFlow::WalkClock::match(net,p,u,5.59657,6.44986);
   LANE_CHECK(joined.group==1157&&joined.phase==1);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u*-1.,5.59657,6.44986).group==1157);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,5.3,6.44986).group<0);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,5.59657,3.12).group<0);
   LANE_CHECK(SeoulFlow::WalkClock::match(net,p+XY{0.,-2.},u,5.59657,6.44986).group<0);
   auto& control=net.stopBars.at(215695);auto saved=control;
   control.setback=10.;
   LANE_CHECK(SeoulFlow::WalkClock::match(net,p,u,5.59657,6.44986).group<0);
   control=saved;
  }
  XY site{1352.9907,392.938},axis{.99796289,-.06379668};
  const auto west=SeoulFlow::WalkClock::match(net,site,axis,9.28464,8.15958);
  LANE_CHECK(west.group==1078&&west.phase==1);
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,axis*-1.,9.28464,8.15958).group==1078);
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,axis,5.,8.15958).group<0);
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,axis,9.28464,3.12).group<0);
  // No promotion of an inferred hold into a surveyed lane.
  auto& actual=net.stopBars.at(389765);
  auto saved=actual;actual.mark=Network::firstCrossbar;
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,axis,9.28464,8.15958).group<0);
  actual=saved;
  auto north=net.stopBars.at(370553);
  LANE_CHECK(north.upstream==370555&&north.mark==Network::firstCrossbar-22878&&
             std::abs(north.setback-18.445)<.003&&north.setback>net.links[370553].len);
  LANE_CHECK(std::abs(net.barDistance(370549)-20.284)<.003&&std::abs(net.barDistance(370584)-24.942)<.003);
  auto dock=net.stopBars.at(242311);
  LANE_CHECK(dock.mark==Network::firstCrossbar-13598&&std::abs(dock.setback-15.656)<.002);
 }
 // At Banghwa, walkers enter across Geumnanghwa-ro. Their
 // request must not repeatedly erase the entire green interval.
 {
  const XY site{-14455.42,-504.25},normal=XY{-.31,.95}.unit();
  auto clock=SeoulFlow::WalkClock::match(net,site,normal);
  LANE_CHECK(clock.group==483&&clock.phase==0&&net.stopBars.at(54586).mark==55202);
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,normal*-1.).group==483);
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site+XY{8.,2.},normal).group<0);
  LANE_CHECK(SeoulFlow::WalkClock::match(net,site,XY{.95,.31}.unit()).group<0);
  SeoulFlow::SignalClocks rhythm;
  for(int cycle=0;cycle<5;cycle++){
   int starts=0;
   for(int j=0;j<400;j++){
    double t=cycle*30.+.075*j;
    if(clock.request(t,rhythm)){
     LANE_CHECK(SeoulRoads::lamp(t,483,0)==SeoulRoads::Lamp::Amber);
     ++starts;
    }
   }
   LANE_CHECK(starts>=10&&starts<=12);
  }
  LANE_CHECK(SeoulFlow::WalkClock{}.request(5.,rhythm));
  // The game caps its simulated signal-clock increment at .14 s.
  // Try irregular steps and a full queue during amber. The request
  // must be remembered until a clear crossing is available.
  LANE_CHECK(!clock.due(10.,12.,true,rhythm));
  LANE_CHECK(clock.due(10.,0.,true,rhythm)&&!clock.due(10.,0.,false,rhythm));
  SeoulWalk::Crossing walk;
  walk.controlled=true;
  double elapsed=0.;int visits=0;
  for(int i=0;elapsed<65.;i++){
   double dt=i%3?.14:.041;
   elapsed+=dt;
   const auto before=walk.phase;
   walk.step(dt,clock.due(elapsed,1.,false,rhythm),before==SeoulWalk::Phase::Clear&&walk.elapsed>1.,walk.elapsed>6.);
   if(before!=walk.phase&&walk.permit())++visits;
  }
  LANE_CHECK(visits==2);
 }
 // The old estimate on Tojeong-ro held a queue across the
 // other outbound lanes when the signal changed.
 LANE_CHECK(net.crossingEstimate(net.stopBars.at(153722).mark));
 LANE_CHECK(!net.crossingEstimate(-1)&&!net.crossingEstimate(-3830));
 LANE_CHECK(!net.crossingEstimate(257437));
 // Wide crossings use a corroborated skewed stripe or an independently
 // measured lane-end cluster, including on the far side of a tile seam.
 LANE_CHECK(net.stopBars.at(191683).mark==231125&&net.stopBars.at(191683).upstream==191681);
 LANE_CHECK(net.stopBars.at(191991).mark==113396&&net.stopBars.at(191991).upstream==192227);
 LANE_CHECK(net.stopBars.at(191820).mark==-3830&&std::abs(net.barDistance(191820)-37.673)<.01);
 LANE_CHECK(net.stopBars.at(637646).mark==-4067&&net.stopBars.at(637646).upstream==637644);
 LANE_CHECK(net.stopBars.at(637651).mark==-4067&&std::abs(net.barDistance(637651)-29.614)<.01);
 double prior=net.links[191646].len+net.links[191820].len;
 LANE_CHECK(SeoulFlow::entersPastStop(net,{191646,191820,191540},prior-42.));
 LANE_CHECK(!SeoulFlow::entersPastStop(net,{191646,191820,191540},prior-44.));
 // First and last observed approaches cannot spawn inside a signal.
 LANE_CHECK(SeoulFlow::entersPastStop(net,{390334,389767},7.));
 LANE_CHECK(!SeoulFlow::entersPastStop(net,{536992},1.));
 LANE_CHECK(net.stopBars.at(562152).upstream==562151&&net.stopBars.at(562152).mark==-2351);
 LANE_CHECK(std::abs(net.barDistance(562152)-28.156)<.003);
 // East of Bongeunsa Station, three Yeongdong-daero lanes face
 // six lanes of opposing cross traffic. Keep the whole queue out of
 // the two-way crossing, including a car on the left carriageway edge.
 {
  auto bb=net.acrossStreet(616100);
  LANE_CHECK(!net.stopBars.count(616100)&&bb.right==616102&&bb.left==616103);
  LANE_CHECK(std::abs(net.queueBar(616100)-14.214)<.002);
  LANE_CHECK(bb.stop>bb.limit+2.5&&bb.stop>net.basicBar(616100)+5.);
  const auto& approach=net.links[616100];
  for(unsigned lane=0;lane<=6;lane++){
   auto p=net.laneAt(616100,approach.len-bb.stop,lane);
   for(int k:{bb.right,bb.left}){
    auto d=p-net.nodes[approach.b].p;
    LANE_CHECK(std::abs(d.det(net.dir(k)))>net.links[k].width*.5+2.3);
   }
  }
  auto flags=net.links[616102].flags;
  net.links[616102].flags|=Network::gradedFlag;
  LANE_CHECK(net.acrossStreet(616100).right<0);
  net.links[616102].flags=flags;
 }
 // Count all one-way approaches under this geometric rule, including
 // those where an actual line takes precedence over the fallback.
 {
  unsigned candidates=0,fallbacks=0;
  uint64_t sum=0,squares=0;
  for(int k=0;k<int(net.links.size());++k){
   const auto& leg=net.links[k];
   if(!(leg.flags&8))continue;
   auto section=net.acrossStreet(k);
   if(section.right<0)continue;
   ++candidates;
   if(net.stopBars.count(k)){
    LANE_CHECK(net.queueBar(k)==net.basicBar(k));
    continue;
   }
   LANE_CHECK(net.queueBar(k)==section.stop);
   sum+=k;squares+=uint64_t(k)*k;
   ++fallbacks;
   auto dir=net.dir(k);
   double minimum=100.;
   for(unsigned lane=0;lane<=6;++lane){
    // Test the vehicle centre at the actual driver stop. Ambient
    // vehicles wait a further 2.46 metres upstream.
    auto p=net.laneAt(k,leg.len-section.stop-SeoulRoads::DriverStop,lane)-net.nodes[leg.b].p;
    for(int crossId:{section.right,section.left}){
     auto axis=net.dir(crossId);
     const double half=net.links[crossId].width*.5;
     const SeoulFlow::Body sedan{};
     const double reach=std::abs(dir.det(axis))*sedan.length+std::abs(dir.dot(axis))*sedan.width;
     minimum=std::min(minimum,std::abs(p.det(axis))-half-reach);
    }
   }
   LANE_CHECK(minimum>1.8);
  }
  // Snapshot of affected approaches for this revision of Seoul.
  LANE_CHECK(candidates==245&&fallbacks==154);
  LANE_CHECK(sum==59710134ULL&&squares==28940570719006ULL);
 }
 // At Gukhoe-daero the second half of the eight-lane street is
 // split at x=-5000. A tile boundary must not become a dead end.
 {
  auto section=net.acrossStreet(191532);
  LANE_CHECK(section.right==191536&&section.left==191535);
  LANE_CHECK(net.links[191535].len<4.&&std::abs(net.queueBar(191532)-16.10)<.03);
  auto id=net.links[191698].way;
  net.links[191698].way=0;
  LANE_CHECK(net.acrossStreet(191532).right<0);
  net.links[191698].way=id;
  auto width=net.links[191698].width;
  net.links[191698].width=width-1.;
  LANE_CHECK(net.acrossStreet(191532).right<0);
  net.links[191698].width=width;
 }
 auto cross=net.acrossStreet(1156);
 LANE_CHECK(cross.right==1154&&cross.left==1155);
 LANE_CHECK(std::abs(net.barDistance(1156)-13.713)<.002&&cross.limit+2.49<=cross.stop);
 auto other=net.acrossStreet(371931);
 LANE_CHECK(other.right>=0&&net.barDistance(371931)>other.stop+9.);
 LANE_CHECK(net.queueBar(537985)>14.9&&net.queueBar(537985)<15.5);
 LANE_CHECK(net.queueBar(661414)>9.3&&net.queueBar(661414)<9.8);
 LANE_CHECK(net.barDistance(389765)>23.6&&net.barDistance(389765)<24.);
 // A connected junction must yield across phases only, with a viable stop.
 SeoulFlow::Intent firstIn,otherIn;
 firstIn.set({{0.,-10.},{0.,1.}},0.,3.,nullptr,0.);
 otherIn.set({{-3.,0.},{1.,0.}},0.,4.,nullptr,0.);
 SeoulFlow::JunctionPass approach{1078,1,6.,false},inside{1078,0,0.,true};
 LANE_CHECK(SeoulFlow::holdForCrossTraffic(firstIn,approach,otherIn,inside));
 // The second node of a split junction is still the same box.
 SeoulRoads::Path split;
 auto centre=net.lights[1078].p;
 split.add(centre-SeoulRoads::XY{20.,0.},0.,0);
 split.add(centre+SeoulRoads::XY{20.,0.},0.,1);
 split.stops.push_back({10.,1078,0});
 split.stops.push_back({29.,1078,0});
 SeoulFlow::Intent westbound;
 westbound.set({centre,{1.,0.}},0.,1.,&split,20.);
 SeoulFlow::JunctionWindow box;
 box.observe(net,split,20.,westbound);
 LANE_CHECK(box.occupied.group==1078&&box.entry.group<0);
 split.stops[1].group=1079;
 SeoulFlow::JunctionWindow adjacent;
 adjacent.observe(net,split,20.,westbound);
 LANE_CHECK(adjacent.occupied.group==1078&&adjacent.entry.group==1079);
 LANE_CHECK(SeoulFlow::insideByPosition(net,1078,westbound).inside);
 westbound.shape.p=centre+SeoulRoads::XY{0.,19.};
 LANE_CHECK(!SeoulFlow::insideByPosition(net,1078,westbound).inside);
 // Identify only the central part of the box for drivers without a route.
 auto manual=[&](double x,double y){
  westbound.shape.p=centre+SeoulRoads::XY{x,y};
  return SeoulFlow::insideByPosition(net,1078,westbound).inside;
 };
 LANE_CHECK(!manual(-7.6,0.)&&manual(-7.4,0.));
 LANE_CHECK(!manual(westbound.shape.length+6.1,0.)&&manual(0.,7.9)&&!manual(0.,8.1));
 SeoulFlow::JunctionWindow before;
 before.observe(net,split,5.02,westbound,false,4.98);
 LANE_CHECK(before.entry.group==1078&&std::abs(before.entry.toLine)<.001);
 SeoulFlow::JunctionWindow driver;
 driver.observe(net,split,7.48,westbound,false,2.52);
 LANE_CHECK(driver.entry.group==1078&&std::abs(driver.entry.toLine)<.001);
 // A signal reference can precede the last split by a complete block
 // of short links. One car clearing the later carriageway retains priority.
 {
  auto old=net.lights[422].p;
  const auto& link=net.links[79466];
  LANE_CHECK(net.nodes[link.a].signal==422&&net.nodes[link.b].signal==422);
  net.lights[422].p=net.nodes[link.a].p;
  SeoulRoads::Path two;
  two.add(net.nodes[link.a].p,0.,79466);
  two.add(net.nodes[link.b].p,0.,79466);
  two.stops.push_back({.1,422,0,-1});
  SeoulFlow::Intent exiting;
  exiting.set({two.track.back().p,two.heading(two.length())},0.,7.,&two,two.length());
  LANE_CHECK(two.length()>exiting.shape.length+8.);
  LANE_CHECK(SeoulFlow::occupiesBox(net,two,two.length(),exiting,422));
  SeoulFlow::JunctionWindow late;
  late.observe(net,two,two.length(),exiting,false,2.52);
  LANE_CHECK(late.occupied.group==422);
  exiting.shape.p=exiting.shape.p+exiting.shape.u*13.;
  LANE_CHECK(!SeoulFlow::occupiesBox(net,two,two.length(),exiting,422));
  exiting.shape.p=two.track.back().p;
  two.track.back().id=-1;
  LANE_CHECK(!SeoulFlow::occupiesBox(net,two,two.length(),exiting,422));
  net.lights[422].p=old;
 }
 // A pedestrian waiting interval overlapping the vehicle red phase
 // formerly stranded traffic just beyond the stop line at Jongno 3-ga.
 LANE_CHECK(!SeoulFlow::waitAtStripe(1.,6.,10.));
 LANE_CHECK(SeoulFlow::waitAtStripe(15.,21.,10.));
 LANE_CHECK(!SeoulFlow::waitAtStripe(14.,21.,10.));
 // Once there is room to brake, the stop remains in force across
 // successive frames. A different approach cannot inherit it.
 for(double offset:{2.52,4.98,5.38}){
  SeoulRoads::Stop pole{32.+offset,1078,1,90};
  const auto bar=SeoulFlow::StripeHold{}.next(pole,15.,21.,10.);
  LANE_CHECK(bar.held()&&bar.next(pole,14.,20.,10.).held());
  LANE_CHECK(bar.next(pole,.01,6.01,.45).held());
  LANE_CHECK(!bar.next(pole,-.1,5.9,.45).held());
  // Jongno 3-ga. A brief green let the front car creep about 0.8 m
  // into its extra buffer. Its nose is still safely behind the line.
  LANE_CHECK(bar.motor(pole,4.2,4.6,0.).held());
  LANE_CHECK(bar.motor(pole,2.52,4.6,.07).held());
  LANE_CHECK(!bar.motor(pole,2.51,4.6,.07).held());
  LANE_CHECK(!bar.motor(pole,4.2,4.6,2.).held());
  LANE_CHECK(!bar.motor(pole,4.2,1.e6,0.).held());
  // A late pedestrian stop at Jongno 3-ga must not release on red.
  SeoulFlow::StripeHold after{pole.group,pole.phase,pole.mark,pole.s};
  using SeoulRoads::Lamp;
  const SeoulFlow::StripeHold empty{};
  const SeoulFlow::WalkClock crossing{pole.group,pole.phase};
  // Westbound at Jongno 3-ga. The crossing is busy on a late green.
  // Retain only that bar through amber and red until the next green.
  LANE_CHECK(empty.afterLine(pole,-.4,.15,0.,22.,crossing,Lamp::Green)==-2);
  LANE_CHECK(after.afterLine(pole,-.4,.15,0.,22.,crossing,Lamp::Red)==-2);
  LANE_CHECK(after.afterLine(pole,-.4,1.e6,0.,22.,{},Lamp::Amber)==-3);
  LANE_CHECK(after.afterLine(pole,-.4,1.e6,0.,22.,{},Lamp::Red)==-3);
  LANE_CHECK(after.afterLine(pole,-.4,1.e6,0.,22.,{},Lamp::Green)==0);
  LANE_CHECK(!empty.afterLine(pole,-.4,.15,0.,22.,{1079,1},Lamp::Red));
  LANE_CHECK(!empty.afterLine(pole,-.4,.15,0.,22.,{1078,0},Lamp::Red));
  LANE_CHECK(!empty.afterLine(pole,-.4,.15,0.,22.,{},Lamp::Red));
  SeoulFlow::StripeHold::Limit closest;
  auto consider=[&](double d,SeoulFlow::WalkClock clock){
   closest.consider(d,clock,true,-5.6,2.,1.,0.,6.2,3.12);
  };
  consider(.61,{});LANE_CHECK(!closest.unbound);
  consider(.59,{});LANE_CHECK(closest.unbound);
  consider(.60,crossing);LANE_CHECK(closest.unbound&&closest.clock.group<0);
  consider(.59,crossing);LANE_CHECK(!closest.unbound&&closest.clock.group<0);
  consider(.55,crossing);LANE_CHECK(!closest.unbound&&closest.clock.group==pole.group);
  consider(.54,{});LANE_CHECK(closest.unbound&&closest.clock.group<0);
  consider(.54,{});LANE_CHECK(!closest.unbound&&closest.gap==.54);
  const bool controlled=empty.atUnboundStripe({},true,-5.6,2.,1.,0.,6.2,3.12);
  LANE_CHECK(controlled&&empty.atUnboundStripe({},true,5.6,-2.,-1.,0.,6.2,3.12));
  LANE_CHECK(empty.afterLine(pole,-.4,.15,0.,22.,{},Lamp::Red,controlled)==-2);
  LANE_CHECK(!empty.afterLine(pole,-.4,.15,0.,22.,{1079,1},Lamp::Red,true));
  LANE_CHECK(!empty.atUnboundStripe(crossing,true,-5.6,2.,1.,0.,6.2,3.12));
  LANE_CHECK(!empty.atUnboundStripe({},false,-5.6,2.,1.,0.,6.2,3.12));
  LANE_CHECK(!empty.atUnboundStripe({},true,-5.6,6.9,1.,0.,6.2,3.12));
  LANE_CHECK(!empty.atUnboundStripe({},true,-2.,2.,1.,0.,6.2,3.12));
  LANE_CHECK(!empty.atUnboundStripe({},true,-1.8,2.,.3,.954,6.2,3.12));
  LANE_CHECK(!empty.atUnboundStripe({},true,5.6,2.,1.,0.,6.2,3.12));
  LANE_CHECK(!empty.afterLine(pole,-.4,1.e6,0.,22.,crossing,Lamp::Red));
  LANE_CHECK(!after.afterLine(pole,-.4,.15,.8,22.,crossing,Lamp::Red));
  LANE_CHECK(!after.afterLine(pole,-.4,.15,0.,7.,crossing,Lamp::Red));
  LANE_CHECK(!after.afterLine(pole,-2.1,.15,0.,22.,crossing,Lamp::Red));
  auto farLine=pole;farLine.s+=5.;
  LANE_CHECK(!after.afterLine(farLine,-.4,.15,0.,22.,crossing,Lamp::Red));
  LANE_CHECK(!after.afterLine(farLine,-.4,1.e6,0.,22.,{},Lamp::Red));
  auto clear=bar.next(pole,12.,1.e6,9.5);
  LANE_CHECK(!clear.held()&&!clear.next(pole,12.,18.,9.5).held());
  auto other=pole;other.s+=7.;
  LANE_CHECK(!bar.next(other,14.,20.,10.).held());
  other=pole;other.group++;
  LANE_CHECK(!bar.next(other,14.,20.,10.).held());
  Sensors waiting;
  waiting.limit(6.,Sensors::Person);
  if(bar.next(pole,0.,6.,.45).held())waiting.limit(0.,Sensors::Signal);
  waiting.limit(0.,Sensors::Vehicle);
  LANE_CHECK(waiting.cause==Sensors::Signal&&waiting.gap==0.);
 }
 for(double distance:{-1.,0.,2.3}){
  Sensors sensed;
  sensed.limit(distance,Sensors::Person);
  sensed.limit(distance,Sensors::Signal);
  sensed.limit(distance,Sensors::Vehicle);
  LANE_CHECK(sensed.cause==Sensors::Signal);
  double limit=std::max(0.,distance);
  int who=-2;
  SeoulFlow::limitCoach(distance,-4,limit,who);
  SeoulFlow::limitCoach(distance,-2,limit,who);
  LANE_CHECK(who==-4);
  if(distance>0.){
   sensed.limit(1.,Sensors::Person);
   SeoulFlow::limitCoach(1.,-2,limit,who);
   LANE_CHECK(sensed.cause==Sensors::Person&&who==-2);
  }
 }
 LANE_CHECK(SeoulFlow::waitAtStripe(6.02,11.4,0.));
 LANE_CHECK(SeoulFlow::waitAtStripe(.01,5.39,0.));
 LANE_CHECK(!SeoulFlow::waitAtStripe(-2.,3.38,0.));
 LANE_CHECK(!SeoulFlow::waitAtStripe(2.,1.,0.));
 LANE_CHECK(!SeoulFlow::waitAtStripe(2.,12.,0.));
 auto former=inside;former.group++;
 LANE_CHECK(!SeoulFlow::holdForCrossTraffic(firstIn,approach,otherIn,former));
 inside.phase=1;
 LANE_CHECK(!SeoulFlow::holdForCrossTraffic(firstIn,approach,otherIn,inside));
 inside.phase=0;firstIn.speed=10.;
 LANE_CHECK(!SeoulFlow::holdForCrossTraffic(firstIn,approach,otherIn,inside));
 firstIn.speed=0.;otherIn.z=4.;
 LANE_CHECK(!SeoulFlow::holdForCrossTraffic(firstIn,approach,otherIn,inside));
 {
  SeoulFlow::Body merging{{6426.7,530.24},XY{-.94,.35}.unit()};
  SeoulFlow::Body driving{{6425.99,534.32},XY{-.73,-.68}.unit()};
  LANE_CHECK(SeoulFlow::approachGap(merging,driving,true,true)>.61);
  LANE_CHECK(SeoulFlow::approachGap(merging,driving,true,false)==.045);
  LANE_CHECK(SeoulFlow::approachGap(merging,driving,false,true)==.045);
  merging.p=driving.p+merging.u*6.;
  LANE_CHECK(SeoulFlow::approachGap(merging,driving,true,true)==.045);
 }
 // A vehicle waiting beyond the opposing lanes for a pedestrian on
 // Deongneung-ro used to block several complete green cycles.
 {
  SeoulFlow::Intent car,leaving;
  SeoulRoads::Path path;
  path.add({-26.,7.},0.,0);path.add({-5.,3.},0.,1);path.add({25.,1.},0.,2);
  car.set({{-26.,7.},{1.,0.}},0.,0.,&path,0.);
  leaving.set({{1.,-9.},{0.,-1.}},0.,0.,nullptr,0.);
  auto cleared=[&](const auto& route,int why=-2,double still=7.){
   return SeoulFlow::rearBeyondRoute(car,route,0.,leaving,why,still);
  };
  LANE_CHECK(cleared(path));
  LANE_CHECK(!cleared(path,-9)&&!cleared(path,-3)&&!cleared(path,-2,3.));
  leaving.speed=.18;LANE_CHECK(!cleared(path));leaving.speed=0.;
  leaving.shape.p.y=-3.;LANE_CHECK(!cleared(path));leaving.shape.p.y=-9.;
  leaving.shape.u={0.,1.};LANE_CHECK(!cleared(path));leaving.shape.u={0.,-1.};
  auto cut=path;cut.track.pop_back();LANE_CHECK(!cleared(cut));
  SeoulRoads::Path swept;
  swept.add({-26.,7.},0.,0);swept.add({0.,-4.},0.,1);swept.add({25.,1.},0.,2);
  LANE_CHECK(!cleared(swept));
  car.hasProfile=false;LANE_CHECK(!cleared(path));
 }
 SeoulRoads::Path west,south;
 west.add({-12.,0.},0.,0);west.add({19.,0.},0.,1);
 south.add({0.,-5.},0.,0);south.add({0.,19.},0.,1);
 {
  SeoulFlow::Intent back,lead;
  back.set({{-12.,0.},{1.,0.}},0.,0.,&west,0.);
  lead.set({{-5.6,0.},{1.,0.}},0.,0.,&west,6.4);
  LANE_CHECK(SeoulFlow::stackedBehind(back,lead)&&!SeoulFlow::stackedBehind(lead,back));
  lead.z=5.;LANE_CHECK(!SeoulFlow::stackedBehind(back,lead));
  lead.z=0.;lead.speed=1.;LANE_CHECK(!SeoulFlow::stackedBehind(back,lead));
  lead.speed=0.;lead.shape.p.y=3.;LANE_CHECK(!SeoulFlow::stackedBehind(back,lead));
  SeoulFlow::JunctionPass passage{1078,1,0.,true};
  const auto origin=net.lights[1078].p;
  lead.shape.p=origin+lead.shape.u*7.;
  LANE_CHECK(SeoulFlow::preservePassage(net,passage,lead,-2,14.));
  LANE_CHECK(SeoulFlow::preservePassage(net,passage,lead,-9,4.));
  LANE_CHECK(!SeoulFlow::preservePassage(net,passage,lead,-3,4.));
  lead.shape.p=origin-lead.shape.u*11.;
  LANE_CHECK(!SeoulFlow::preservePassage(net,passage,lead,-2,4.));
  lead.shape.p=origin+lead.shape.u*18.;
  LANE_CHECK(!SeoulFlow::preservePassage(net,passage,lead,-2,4.));
 }
 double gap=0.;
 otherIn.set({{-12.,0.},{1.,0.}},0.,2.,&west,0.);
 firstIn.set({{0.,-5.},{0.,1.}},0.,0.,&south,0.);
 LANE_CHECK(SeoulFlow::leaveGap(firstIn,otherIn,gap)&&gap>=1.);
 // The invited driver should see a single stable stop position as
 // telemetry updates, even as the occupied body crosses sample bins.
 const double stop=gap;
 for(int i=1;i<=42;++i){
  const double distance=.10*i;
  otherIn.set({{-12.+distance,0.},{1.,0.}},0.,1.90,&west,distance);
  LANE_CHECK(SeoulFlow::leaveGap(firstIn,otherIn,gap));
  LANE_CHECK(std::abs(stop-(gap+distance))<=.08);
 }
 otherIn.set({{-5.2,0.},{1.,0.}},0.,6.30,&west,6.8);
 LANE_CHECK(!SeoulFlow::leaveGap(firstIn,otherIn,gap)); // already braking too late
 otherIn.set({{-12.,0.},{1.,0.}},6.,1.90,&west,0.);
 LANE_CHECK(!SeoulFlow::leaveGap(firstIn,otherIn,gap)); // different deck
 otherIn.set({{-1.,0.},{1.,0.}},0.,0.,&west,11.);
 LANE_CHECK(!SeoulFlow::leaveGap(firstIn,otherIn,gap));
 auto data=file("PilotRules.bin");
 Rules rules;
 LANE_CHECK(rules.load(net,data.data(),data.size()));
 LANE_CHECK(!rules.channels.empty()&&!rules.channelLinks.empty());
 LANE_CHECK(!rules.load(net,data.data(),data.size()-1));
 auto bad=data;
 auto invalid=uint32_t(net.links.size());
 std::memcpy(bad.data()+bad.size()-4,&invalid,4);
 LANE_CHECK(!rules.load(net,bad.data(),bad.size()));
 LANE_CHECK(rules.channels.count(341278));
 LANE_CHECK(!rules.advisoryLeft.count(pairId(30971,30445))); // Feb 2026 opening
 LANE_CHECK(rules.advisoryLeft.count(pairId(71795,71743)));
 Destination city(net,rules);
 double left=city.turnCost(71795,71743);
 LANE_CHECK(rules.turn(net,71795,71743));
 rules.advisoryLeft.erase(pairId(71795,71743));
 LANE_CHECK(std::abs(left-city.turnCost(71795,71743)-105.)<.001);
 rules.advisoryLeft.insert(pairId(71795,71743));
 auto goal=city.snap(campus,25.);
 LANE_CHECK(goal.id>=0&&city.plan(goal)&&city.following[342059]==341276);
 LANE_CHECK(city.following[341316]==341159);
 for(auto& [start,c]:rules.channels){
  LANE_CHECK(c.via.front()==start);
  for(int k:c.direct)LANE_CHECK(rules.channelLinks.count(k)&&rules.accepts(net,k));
  for(int k:c.via)LANE_CHECK(rules.accepts(net,k));
  LANE_CHECK(net.links[c.direct.back()].b==net.links[c.via.back()].b);
 }
 auto& bypass=rules.channels.at(341278);
 LANE_CHECK(bypass.direct.front()==341276&&net.links[341276].way==86099106);
 auto next=[&](int k){
  auto it=std::find(bypass.via.begin(),bypass.via.end(),k);
  return it!=bypass.via.end()&&++it!=bypass.via.end()?*it:341159;
 };
 LANE_CHECK(rules.channelCost(net,342059,341278,next)>0.);
 LANE_CHECK(!rules.channelCost(net,342059,341278,[&](int k){return k==bypass.via.back()?-1:next(k);}));
 LANE_CHECK(!rules.channelCost(net,342059,341278,[](int){return -1;}));
 rules.banned.insert(pairId(342059,341276));
 LANE_CHECK(!rules.channelCost(net,342059,341278,next)&&!rules.turn(net,342059,341276));
 LANE_CHECK(net.stopBars.at(271044).mark==-3933&&std::abs(net.barDistance(271044)-18.238)<.01);
 LANE_CHECK(net.stopBars.at(366591).mark==257437);
 Reader world{file("world.bin")};
 auto jump=[&](size_t stride){
  int count=world.i();
  LANE_CHECK(count>=0&&size_t(count)*stride<=world.data.size()-world.cursor);
  world.cursor+=size_t(count)*stride;
 };
 jump(20);jump(24);jump(8);
 int x0=world.i(),y0=world.i(),step=world.i(),nx=world.i(),ny=world.i();
 LANE_CHECK(nx==841&&ny==721&&step==50&&world.data.size()-world.cursor>=size_t(nx*ny*4));
 std::vector<float> dem(nx*ny);
 for(auto& q:dem)q=float(world.f());
 auto terrain=[&](XY p){
  double x=std::clamp((p.x-x0)/step,0.,nx-1.00001),y=std::clamp((p.y-y0)/step,0.,ny-1.00001);
  int k=int(y)*nx+int(x);x-=int(x);y-=int(y);
  return levels.joinTerrain(p,(1-y)*((1-x)*dem[k]+x*dem[k+1])+y*((1-x)*dem[k+nx]+x*dem[k+nx+1]));
 };
 int fits=0,matched=0;
 Reader packed{file("transit.bin")};
 uLongf n=packed.i();
 LANE_CHECK(n>0&&n<32000000);
 Reader raw{Bytes(n)};
 LANE_CHECK(uncompress(raw.data.data(),&n,packed.data.data()+4,packed.data.size()-4)==Z_OK&&n==raw.data.size());
 LANE_CHECK(raw.i()==0x53425431);
 auto count=raw.i();
 LANE_CHECK(count>1500&&count<100000);
 int observed=0,estimated=0,mapped=0,groups=0,matchedExample=0;
 for(int leg=0;leg<count;leg++){
  const int points=raw.i(),signals=raw.i();double a=raw.f(),b=raw.f();
  LANE_CHECK(points>=3&&points<=5000&&signals>=0&&signals<=256);
  Path path;
  for(int j=0;j<points;++j)path.add({raw.f(),raw.f()},0.,0);
  for(int j=0;j<signals;++j)path.stops.push_back({raw.f(),raw.i(),raw.i()});
  auto initial=path.stops;
  net.matchCoachBars(path,a,b);
  auto plan=levels.fitService(path,a,b,terrain);
  fits+=int(plan.size());
  for(auto& stretch:plan){
   auto& q=path.track;
   LANE_CHECK(stretch.span>=17.&&stretch.depth>.22);
   LANE_CHECK(std::abs(q[stretch.begin].z)<1.e-6&&std::abs(q[stretch.end].z)<1.e-6);
   for(int j=stretch.begin+1;j<=stretch.end;j++){
    double dh=terrain(q[j].p)+q[j].z-terrain(q[j-1].p)-q[j-1].z;
    LANE_CHECK(std::abs(dh)<.246*(q[j].s-q[j-1].s)+.04);
   }
  }
  // Same two public stops on the 461, 641 and 350 underneath
  // the Hyoryeong-ro crossing. Verify the middle of the bus too.
  if(leg==1824||leg==2449||leg==3464){
   auto& q=path.track.at(254);
   auto hit=levels.servicePavement(q.p,path.heading(q.s));
   LANE_CHECK(q.z< -1.&&hit.road&&hit.road->way==218870947ULL&&
              std::abs(hit.level-terrain(q.p)-q.z)<.02);
   LANE_CHECK(!levels.servicePavement(q.p,path.heading(q.s).right()).road);
   ++matched;
  }
  LANE_CHECK(path.stops.size()==initial.size());
  int local=0;
  for(size_t j=0;j<path.stops.size();j++){
   auto& r=path.stops[j];auto& s=initial[j];++groups;
   LANE_CHECK(r.group==s.group&&r.phase==s.phase);
   if(r.mark==-1){LANE_CHECK(s.s==r.s);continue;}
   ++local;
   LANE_CHECK(r.s>a+6.&&r.s<=b&&r.s<s.s&&r.s>=s.s-45.);
   LANE_CHECK(!j||r.s>path.stops[j-1].s+6.49);
   LANE_CHECK(net.coachFront(r)>5.38);
   if(r.mark>=0)observed++;else estimated++;
   if(leg==1538&&r.group==212&&r.mark==257437){
    auto q=path.at(r.s).p;
    LANE_CHECK(std::abs(q.x-14466.867)<1.5&&std::abs(q.y-4471.38)<4.);
    matchedExample++;
   }
  }
  mapped+=local>0;
 }
 LANE_CHECK(raw.cursor==raw.data.size()&&matchedExample==1&&observed>0&&estimated>0);
 LANE_CHECK(matched==3&&fits>=3);
 std::fprintf(stderr,"service grades %d, matches %d\n",fits,matched);
 std::cout<<rules.channels.size()<<" right turn options, "<<net.stopBars.size()<<" mapped or estimated holds. "
          <<observed<<" painted and "<<estimated<<" estimated of "<<groups<<" signal visits on "
          <<mapped<<" bus legs.\n";
}

