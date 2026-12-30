// Forward and return menu regression tests. Start from the public graph
// through Seoripul, add the lower crossings and test the actual legal turns.
#include "LaneFixture.h"
#include "PilotDriver.h"
#include "MetroSamilNet.inl"
#include "MetroSinwolNet.inl"
#include "MetroSeoripulNet.inl"
#include "MetroNamsanNet.inl"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <algorithm>
#include <set>
#include <array>
using namespace SeoulPilot;
using namespace SeoulRoads;

#define TEXT(x) x
struct Origin {int index,edge;double x,y,ax,ay;const char* label;};
constexpr Origin origins[]={
#include "MetroVisitorOrigins.inl"
};
struct Place {int index,edge;double x,y;const char* label,*area,*subarea;int rank;double change;};
constexpr Place places[]={
#include "MetroVisitorData.inl"
};
#undef TEXT
#include "MetroArrival.inl"
int main(int argc, char** argv){

 Network net; Rules rules;
 base(net);
 auto overlay=file("Connections.bin");
 LANE_CHECK(net.loadConnections(overlay.data(),overlay.size()));
 feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);memorial(net);decks(net);RoadLevels::Map levels;passages(net,&levels);sections(net);bars(net);
 auto speeds=file("PilotSpeeds.bin");
 LANE_CHECK(net.loadSpeeds(speeds.data(),speeds.size()));
 auto limits=file("PilotRules.bin");
 LANE_CHECK(rules.load(net,limits.data(),limits.size()));
 auto masks=file("PilotTraffic.bin"); rules.trafficMasks=masks;
 Catalog cat;auto anchors=file("PilotStarts.bin");LANE_CHECK(cat.load(net,rules,anchors.data(),anchors.size()));
 LANE_CHECK(SeoulSamil::connect(net,rules));
 LANE_CHECK(levels.augment(SeoulSamil::surfaceData,sizeof(SeoulSamil::surfaceData),true));
 LANE_CHECK(levels.augment(SeoulSamil::parkData,sizeof(SeoulSamil::parkData),true));
 LANE_CHECK(SeoulSinwol::connect(net,rules,levels));
 LANE_CHECK(SeoulSeoripul::connect(net,rules,levels));
 // Compare the two tunnel networks on the same street cross sections.
 // Otherwise a new bus-platform taper appears as a changed tunnel route.
 std::vector<std::pair<int,Link>> priorJongro,priorUpper;
 for(int i:{585042,586123,586124,586125}){
  LANE_CHECK(net.links.at(i).way==927484774&&net.links.at(i).lanes==4);
  priorUpper.emplace_back(i,net.links.at(i));
 }
 for(int i=0;i<int(net.links.size());++i)if(Network::jongro(net.links[i].way))
  priorJongro.emplace_back(i,net.links[i]);
 auto originalBands=rules.bands;
 auto originalShift=rules.cornerShift.at(pairId(517897,517590));
 LANE_CHECK(priorJongro.size()==37&&SeoulLocalRoads::apply(net,rules));
 LANE_CHECK(net.links[388802].lanes==2&&net.profileFor(388802));
 for(auto [id,original]:priorJongro)if(id!=388802){
  auto& road=net.links[id];auto& a=net.nodes[road.a];auto& b=net.nodes[road.b];
  LANE_CHECK(road.lanes==SeoulLocalRoads::countLanes(road.way,(a.p.x+b.p.x)*.5));
  LANE_CHECK(road.width==SeoulLocalRoads::span(road.lanes));
  for(int lane=0;lane<7;lane++){
   double side=net.dir(id).det(net.laneAt(id,0.,lane)-a.p);
   LANE_CHECK(side>3.2-road.width*.5&&side<road.width*.5-1.);
  }
 }
 // Both tunnel scenarios use the same one-way street cross sections,
 // including the clearance fit. Restore them before loading the full graph.
 std::vector<std::pair<int,Link>> priorAlleys;
 for(int i=0;i<int(net.links.size());++i){
  const auto& e=net.links[i];
  if(SeoulAlleys::candidate(e.flags,e.lanes,e.width))priorAlleys.emplace_back(i,e);
 }
 const auto beforeAlleys=rules.bands;
 LANE_CHECK(SeoulAlleys::apply(net,rules));
 Destination initial(net,rules);
 std::array<std::vector<double>,11> before;
 for(int t=0;t<11;++t){
  Fix goal=cat.points.at(places[t].index).road;LANE_CHECK(initial.plan(goal));
  for(int i=0;i<26;i++){
   auto start=cat.points.at(origins[i].index).road;
   auto path=initial.route(start);
   LANE_CHECK(!path.empty());
   before[t].push_back(rules.trace(net,path,start.s,goal.s).length());
  }
 }
 rules.bands=beforeAlleys;
 for(const auto& [id,original]:priorAlleys)net.links[id]=original;
 for(const auto& [id,original]:priorJongro)net.links[id]=original;
 for(const auto& [id,original]:priorUpper){
  LANE_CHECK(net.links[id].lanes==2&&std::abs(net.links[id].width-6.4)<.01);
  net.links[id]=original;
 }
 LANE_CHECK(!rules.bands.count(586123)&&!rules.bands.count(586125));
 for(const auto& fit:SeoulLocalRoads::laneFits){
  LANE_CHECK(net.links[fit.id].way==fit.way);
  const auto band=rules.bands.find(fit.id);
  if(!fit.delta){LANE_CHECK(band==rules.bands.end());continue;}
  LANE_CHECK(band!=rules.bands.end()&&band->second.size()==1);
  for(double distance:{fit.lo,fit.hi}){
   auto line=rules.position(net,fit.id,distance)-net.laneAt(fit.id,distance);
   LANE_CHECK(std::abs(net.dir(fit.id).det(line)-fit.delta)<.0001);
  }
 }
 rules.bands=std::move(originalBands);
 LANE_CHECK(!rules.cornerShift.count(pairId(517897,517590)));
 LANE_CHECK(rules.cornerFit.erase(pairId(517897,517590))==1);
 LANE_CHECK(rules.cornerShift.emplace(pairId(517897,517590),originalShift).second);
 LANE_CHECK(rules.cornerFit.erase(pairId(197279,196101))==1);
 LANE_CHECK(rules.cornerFit.erase(pairId(294486,294228))==1);
 LANE_CHECK(rules.cornerFit.erase(pairId(643935,643701))==1);
 LANE_CHECK(rules.cornerFit.erase(pairId(179414,179417))==1);
 LANE_CHECK(SeoulNamsan::connect(net,rules,levels));
 for(int id=126429;id<=126439;id++){
  const auto& link=net.links[id];
  LANE_CHECK(link.way==525856592&&link.lanes==4&&std::abs(link.width-12.8)<.016);
  LANE_CHECK(std::abs(net.centreShift(id,.5))<5.2);
 }
 LANE_CHECK(net.links[126440].lanes==2&&net.links[126441].lanes==2);
 LANE_CHECK(net.links[126440].a==net.links[126441].a&&net.links[126440].a==net.links[126439].b);
 LANE_CHECK(net.centreShift(126441,0.)==-6.4&&net.centreShift(126441,1.)==0.);
 Destination updated(net,rules);
 for(int t=0;t<11;t++){
  Fix goal=cat.points.at(places[t].index).road;LANE_CHECK(updated.plan(goal));
  for(int i=0;i<26;i++){
   auto start=cat.points.at(origins[i].index).road;auto route=updated.route(start);
   LANE_CHECK(!route.empty()); auto line=rules.trace(net,route,start.s,goal.s);
   std::set<uint64_t> ways;for(auto id:route)ways.insert(net.links[id].way);
   const bool north=ways.count(SeoulNamsan::north),south=ways.count(SeoulNamsan::south),low=ways.count(SeoulNamsan::ita);
   const bool fromSouth=i==3||i==18;
   const bool usesTube=fromSouth&&(t==0||t==2||t==8);
   const bool branch=(i==4||i==19)?(t>=4&&t<=6):
                     i==9?(t==3||t==6):
                     (i==23||i==24)?((t>=3&&t<=6)||t==9):false;
   const bool throughOlympic=(i==8||i==10)&&((t>=3&&t<=6)||t==9);
   const bool changes=usesTube||(fromSouth&&t==7)||branch||throughOlympic;
   if(throughOlympic){
    LANE_CHECK(ways.count(525856592)&&line.length()-before[t][i]>2.1&&line.length()-before[t][i]<2.45);
   }
   if(i==19&&t==5){
    LANE_CHECK(ways.count(783692390)&&ways.count(37399710)&&ways.count(516174751));
    LANE_CHECK(line.length()>15698.&&line.length()<15715.);
   }
   if(i==23&&t==6){
    LANE_CHECK(ways.count(359930758)&&ways.count(525856592)&&ways.count(467054119));
    LANE_CHECK(line.length()>18994.&&line.length()<19018.);
   }
   LANE_CHECK(!south&&north==usesTube&&low==usesTube);
   LANE_CHECK((std::abs(before[t][i]-line.length())>.2)==changes);
   if(t==0&&i==3)LANE_CHECK(line.length()>12310.&&line.length()<12340.&&before[t][i]>13800.);
   if(t==0&&i==18)LANE_CHECK(line.length()>10030.&&line.length()<10070.&&before[t][i]>11600.);
  }
 }
 LANE_CHECK(!rules.turn(net,275619,275620));
 LANE_CHECK(rules.turn(net,276139,275619));
 const char* columns="district,place,origin,goal,first,last,offset,metres,origin_gap,approach_gap,east,south,hash,links,north,southbound,itaewon\n";
 LANE_CHECK(argc==2);
 std::ofstream out(argv[1]);out<<columns<<std::fixed<<std::setprecision(5);

 Destination plan(net,rules);
 int oldMissing=0,verified=0;
 for(int i=0;i<26;i++){
  const int goal=origins[i].index;
  auto prior=cat.points.at(goal).road;
  LANE_CHECK(plan.plan(prior));
  for(int j=0;j<11;j++)if(plan.route(cat.points.at(places[j].index).road).empty())++oldMissing;
  auto dest=SeoulArrival::inbound(plan,cat,goal);
  if(dest.id<0){std::cerr<<"Invalid arrival "<<i<<"\n";return 3;}
  LANE_CHECK(plan.plan(dest));
  for(int j=0;j<11;j++){
   auto from=cat.points.at(places[j].index).road;
   auto route=plan.route(from);LANE_CHECK(!route.empty());
   auto travel=rules.trace(net,route,from.s,dest.s);
   double firstGap=(travel.track.front().p-rules.position(net,from.id,from.s)).length();
   double stopGap=(travel.track.back().p-rules.position(net,prior.id,prior.s)).length();
   LANE_CHECK(firstGap<.001&&stopGap<=(i==0?74.:i==20?43.5:i==25?16.12:3.21));
   LANE_CHECK(route.front()==from.id&&route.back()==dest.id);
   for(size_t a=1;a<route.size();a++)LANE_CHECK(rules.turn(net,route[a-1],route[a]));
   auto end=rules.position(net,dest.id,dest.s);
   LANE_CHECK((travel.track.back().p-end).length()<.002);
   std::set<uint64_t> ways;
   for(int id:route)ways.insert(net.links[id].way);
   const bool reverseTube=(i==3||i==18)&&j==0;
   LANE_CHECK(!ways.count(SeoulNamsan::north)&&bool(ways.count(SeoulNamsan::south))==reverseTube);
   LANE_CHECK(bool(ways.count(SeoulNamsan::ita))==reverseTube);
   if(i==18&&j==0)LANE_CHECK(std::abs(travel.length()-8960.476)<.015);
   auto point=travel.track.back().p;
   out<<i<<','<<j+1<<','<<places[j].index<<','<<goal<<','<<from.id<<','<<dest.id<<','<<dest.s<<','
      <<travel.length()<<','<<firstGap<<','<<stopGap<<','<<point.x<<','<<point.y<<','<<itineraryKey(route)<<','<<route.size()<<','
      <<ways.count(SeoulNamsan::north)<<','<<ways.count(SeoulNamsan::south)<<','<<ways.count(SeoulNamsan::ita)<<'\n';
   ++verified;
  }
 }
 LANE_CHECK(out.good()&&verified==286&&oldMissing==77);
 std::cout<<"Directional checks "<<verified<<" missing before "<<oldMissing<<"\n";
}
