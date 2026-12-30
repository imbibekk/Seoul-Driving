// Offline, deterministic route-choice checks. Both planners use the same
// directional restrictions and clearance filters as the shipped game.
// Diagnostic alternatives are never exported to the runtime.
#include "LaneFixture.h"
#include "PilotDriver.h"
#include "MetroSamilNet.inl"
#include "MetroSinwolNet.inl"
#include "MetroSeoripulNet.inl"
#include "MetroNamsanNet.inl"
#include "MetroArrival.inl"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <algorithm>
#include <set>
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
using EdgesList=std::vector<int>;
// Prefer less distance for diagnosis, holding the lane, turn, suffix
// and vehicle-fit constraints fixed. Single labels can miss alternatives
// when feasibility depends on later road segments.
static void distancePlan(Destination& d, Fix goal){
 auto& net=d.net;auto& rules=d.rules;
 d.index();d.following.assign(net.links.size(),-2);d.seconds.assign(net.links.size(),1e19);d.end=goal;
 using Item=std::pair<double,int>;
 std::priority_queue<Item,std::vector<Item>,std::greater<Item>> pending;
 d.following[goal.id]=-1;d.seconds[goal.id]=goal.s;pending.emplace(goal.s,goal.id);
 while(!pending.empty()){
  auto [cost,b]=pending.top();pending.pop();if(cost>d.seconds[b])continue;
  const int node=net.links[b].a;
  for(int a=d.firstIn[node];a>=0;a=d.moreIn[a]){
   double amount=cost+net.links[a].len;
   if(amount>=d.seconds[a]||!rules.turn(net,a,b)||!d.fits(a,b))continue;
   if(!rules.legalSuffix(net,a,b,[&](int k){return d.following[k];}))continue;
   d.following[a]=b;d.seconds[a]=amount;pending.emplace(amount,a);
  }
 }
}
struct Score {double metres=0,cost=0,alleys=0,between=0;int cautious=0,signals=0;};
static Score measure(const Destination& base,Fix start,Fix finish,const EdgesList& ids){
 Score s;
 const auto& net=base.net;const auto& rules=base.rules;
 if(ids.empty()){s.metres=-1;return s;}
 LANE_CHECK(ids.front()==start.id&&ids.back()==finish.id);
 for(int j=0;j<int(ids.size());++j){
  int a=ids[j];const auto& link=net.links[a];
  LANE_CHECK(rules.accepts(net,a));
  auto len=(j+1==int(ids.size())?finish.s:link.len)-(j?0.:start.s);
  s.cost+=len*base.running(a);s.metres+=len;
  if(link.width<6.5)s.alleys+=len;
  if(j+1==int(ids.size()))continue;
  int b=ids[j+1];
  LANE_CHECK(rules.turn(net,a,b));
  auto after=[&](int id){
   for(int j2=j+1;j2+1<int(ids.size());++j2)if(ids[j2]==id)return ids[j2+1];
   return -1;
  };
  LANE_CHECK(rules.legalSuffix(net,a,b,after));
  if(net.nodes[link.b].signal>=0)++s.signals;
  if(rules.advisoryLeft.count(pairId(a,b)))++s.cautious;
  s.between+=base.turnCost(a,b)+rules.turnbackCost(net,a,b,after)+rules.channelCost(net,a,b,after);
 }
 s.cost+=s.between;
 return s;
}
static void record(std::ostream& out,const Score& s){
 out<<','<<s.metres<<','<<s.cost<<','<<s.alleys<<','<<s.cautious<<','<<s.signals;
}
int main(int argc, char** argv){
 LANE_CHECK(argc==2);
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
 LANE_CHECK(SeoulNamsan::connect(net,rules,levels));
 auto without=rules;without.advisoryLeft.clear();
 Destination live(net,rules),len(net,rules),alternative(net,without);
 Destination second(net,rules),secondLen(net,rules),secondAlt(net,without);
 std::ofstream out(argv[1]); LANE_CHECK(out.good());
 out<<"from_no,to_no,hash,game_m";
 for(auto mode:{"live","distance","no_advisory"})out<<','<<mode<<"_edge_m,"<<mode<<"_cost,"<<mode<<"_narrow_m,"<<mode<<"_advisories,"<<mode<<"_signals";
 out<<",first_edge,next_actual,next_distance,turn_x,turn_y,first_preference_from,first_preference_to,arrival_edge,approach_offset_m\n";
 out<<std::fixed<<std::setprecision(3);
 for(int t=0;t<11;++t){
  const Fix precise=cat.points.at(places[t].index).road;LANE_CHECK(precise.id==places[t].edge);
  LANE_CHECK(live.plan(precise)&&alternative.plan(precise));distancePlan(len,precise);
  const auto secondStop=SeoulArrival::otherSide(live,places[t].index);
  if(places[t].index==7866)LANE_CHECK(secondStop.id==291658);
  if(secondStop.id>=0){
   LANE_CHECK(second.plan(secondStop)&&secondAlt.plan(secondStop));distancePlan(secondLen,secondStop);
  }
  for(int i=0;i<26;++i){
   const auto start=cat.points.at(origins[i].index).road;LANE_CHECK(start.id==origins[i].edge);
   const bool across=secondStop.id>=0&&SeoulArrival::preferOther(live,second,start);
   const auto goal=across?secondStop:precise;
   auto path=(across?second:live).route(start),shorter=(across?secondLen:len).route(start),other=(across?secondAlt:alternative).route(start);
   LANE_CHECK(!path.empty());
   auto line=rules.trace(net,path,start.s,goal.s);
   out<<i<<','<<t+1<<','<<itineraryKey(path)<<','<<line.length();
   // Score every option against the shipped rules so cost is comparable.
   record(out,measure(live,start,goal,path));
   record(out,measure(live,start,goal,shorter));
   record(out,measure(live,start,goal,other));
   size_t q=0;
   while(q<std::min(path.size(),shorter.size())&&path[q]==shorter[q])++q;
   if(q&&q<std::min(path.size(),shorter.size())){
    auto v=net.nodes[net.links[path[q-1]].b].p;
    out<<','<<path[q-1]<<','<<path[q]<<','<<shorter[q]<<','<<v.x<<','<<v.y;
   }else out<<",-1,-1,-1,,";
   int a=-1,b=-1;
   for(size_t j=1;j<shorter.size();++j){
    if(rules.advisoryLeft.count(pairId(shorter[j-1],shorter[j]))){a=shorter[j-1];b=shorter[j];break;}
   }
   out<<','<<a<<','<<b<<','<<goal.id<<','<<(rules.position(net,goal.id,goal.s)-rules.position(net,precise.id,precise.s)).length()<<'\n';
  }
 }
 LANE_CHECK(out.good());
 std::cout<<"Planned 26 x 11 game routes and diagnostic alternatives\n";
}
