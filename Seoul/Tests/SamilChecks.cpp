// Compare all original origins with the grade-separated Namsan links enabled.
// Inputs use the game's local lane IDs. No online data or speed estimates.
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
using namespace SeoulPilot;
using namespace SeoulRoads;
int main(int argc, char** argv){
 LANE_CHECK(argc>=2&&argc<=4);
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
 Destination old(net,rules);LANE_CHECK(old.plan(cat.goal));
 std::vector<uint64_t> prior; for(auto& a:cat.points)prior.push_back(itineraryKey(old.route(a.road)));
 std::cout<<std::unitbuf;
 const auto unchanged=net.links.size();
 LANE_CHECK(levels.augment(SeoulSamil::surfaceData,sizeof(SeoulSamil::surfaceData),true));
 LANE_CHECK(levels.augment(SeoulSamil::parkData,sizeof(SeoulSamil::parkData),true));

 // Reject stale geometry before editing even one height. A stacked
 // overpass may pass through this tile without being part of its ramp.
 const auto& stale=SeoulDeckJoin::heights[4];
 const auto oldZ=net.nodes[stale.node].z;
 net.nodes[stale.node].z+=2.;
 LANE_CHECK(!SeoulDeckJoin::prepare(net));
 net.nodes[stale.node].z=oldZ;
 LANE_CHECK(!SeoulDeckJoin::find(-10,0,30));
 LANE_CHECK(SeoulSamil::connect(net,rules));
 LANE_CHECK(SeoulSinwol::connect(net,rules,levels));
 LANE_CHECK(SeoulSeoripul::connect(net,rules,levels));
 std::vector<int> priorLanes;
 for(const auto& e:net.links)priorLanes.push_back(e.lanes);
 LANE_CHECK(SeoulNamsan::connect(net,rules,levels));
 // Every traffic seed on a converted section must now follow the same
 // carriageway. Keep the sampled point on the original paved surface.
 std::vector<bool> single(net.links.size());
 int converted=0;
 for(int i=0;i<int(priorLanes.size());++i){
  const auto& e=net.links[i];
  if(!SeoulAlleys::candidate(e.flags,priorLanes[i],e.width)||
     !std::binary_search(std::begin(SeoulAlleys::ways),std::end(SeoulAlleys::ways),e.way))continue;
  LANE_CHECK(e.lanes==1);
  single[i]=true;++converted;
  if(!rules.accepts(net,i))continue;
  for(double s:{0.,e.len*.5,e.len}){
   const auto p=rules.position(net,i,s);
   for(int lane=0;lane<6;++lane)
    LANE_CHECK((rules.cruisePosition(net,i,s,lane)-p).length()<.0001);
   LANE_CHECK((p-net.laneAt(i,s)).length()+.92<=e.width*.5);
  }
 }
 for(const auto& fit:SeoulAlleys::fits){
  LANE_CHECK(single.at(fit.id));
  for(double s:{fit.lo,fit.hi}){
   const auto p=rules.position(net,fit.id,s)-net.laneAt(fit.id,s);
   LANE_CHECK(std::abs(net.dir(fit.id).det(p)-fit.delta)<.0001);
  }
 }
 LANE_CHECK(converted>7000);
 int rampCount=0,portions=0;
 double gapLength=0.;
 for(const auto& road:SeoulDeckJoin::boundaries){
  LANE_CHECK(SeoulDeckJoin::find(road.x,road.y,road.mesh)==&road);
  LANE_CHECK(road.n>=2&&road.width>=3.19);
  if(road.ramp())rampCount++;
  else gapLength+=road.rightTo-road.rightFrom;
  for(double side:{-1.,1.}){
   double end=std::max(road.leftTo,road.rightTo)+19.;
   for(double base=0.;base<end;base+=7.31){
    // A trim in the middle of a ribbon must leave each end intact.
    double sum=0.;
    SeoulDeckJoin::solid(&road,side,base,0.,7.31,[&](double a,double b){
     LANE_CHECK(a>=0.&&b>a&&b<=7.31);
     LANE_CHECK(!road.contains(side,base+.5*(a+b)));
     sum+=b-a;portions++;
    });
    const double lo=side<0.?road.leftFrom:road.rightFrom,hi=side<0.?road.leftTo:road.rightTo;
    const double hidden=std::max(0.,std::min(hi,base+7.31)-std::max(lo,base));
    LANE_CHECK(std::abs(sum+hidden-7.31)<.0003);
   }
  }
 }
 int fitted=0;
 for(const auto& v:SeoulDeckJoin::heights){
  const auto* road=SeoulDeckJoin::find(v.x,v.y,v.mesh);
  LANE_CHECK(road&&road->ramp());
  double z=v.before;
  LANE_CHECK(!SeoulDeckJoin::elevatedPoint(*road,v.j,v.px+.1,v.py,z));
  LANE_CHECK(SeoulDeckJoin::elevatedPoint(*road,v.j,v.px,v.py,z));
  LANE_CHECK(z==net.nodes[v.node].z&&std::abs(v.after-v.before)<1.25);
  ++fitted;
 }
 LANE_CHECK(fitted==47&&rampCount==3&&std::abs(gapLength-164.59)<.02);
 std::cout<<"Open ramp edges "<<gapLength<<" m, corrected heights "<<fitted<<", clipped strips "<<portions<<"\n";
 for(int z=SeoulSamil::first;z<SeoulSamil::first+SeoulSamil::count;z++){
    auto& e=net.links[z];if(!(e.flags&Network::gradedFlag))continue;
    for(int a=0;a<10;a++){
      double at=e.len*(a+.5)*.1;auto p=net.laneAt(z,at);double h=net.zAt(z,at);
      auto hit=levels.find(p,h,.15,.48);LANE_CHECK(hit.road&&hit.inside(1.0)&&hit.road->way==e.way&&hit.road->covered()==bool(e.flags&Network::coveredFlag));
    }
 }
 
 LANE_CHECK(!SeoulSamil::connect(net,rules));
 LANE_CHECK(!levels.augment(SeoulSamil::surfaceData,sizeof(SeoulSamil::surfaceData),true));
 LANE_CHECK(rules.trafficMasks.size()==net.links.size()&&rules.properties.size()==net.links.size());
 LANE_CHECK(!rules.turn(net,391754,SeoulSamil::routes[0].first));
 LANE_CHECK(!rules.turn(net,390723,SeoulSamil::routes[1].first));
 LANE_CHECK(!rules.turn(net,391133,SeoulSamil::routes[1].first));
 Destination newer(net,rules);LANE_CHECK(newer.plan(cat.goal));
 int count=0,lost=0,improved=0,links=0;
 std::ofstream output(argv[1]);LANE_CHECK(output.good());
 LANE_CHECK(SeoulSamil::count==677&&SeoulSamil::nodes==672);
 const auto& west = SeoulSamil::routes[4];
 LANE_CHECK(west.incoming==294855&&west.outgoing==689345);
 LANE_CHECK(!rules.turn(net,294822,west.first));
 LANE_CHECK(rules.turn(net,293803,west.first)&&rules.turn(net,294855,west.first));
 LANE_CHECK(!rules.turn(net,294855,294039)&&!rules.turn(net,293803,294038));
 LANE_CHECK(rules.turn(net,west.last,689345));
 LANE_CHECK(!levels.augment(SeoulSamil::parkData,sizeof(SeoulSamil::parkData),true));
 auto library=cat.points[1749].road;
 auto pathToGate=newer.route(library);
 const auto trip=rules.trace(net,pathToGate,library.s,cat.goal.s);
 LANE_CHECK(trip.length()>5700.&&trip.length()<5710.);
 LANE_CHECK(std::find(pathToGate.begin(),pathToGate.end(),west.first)!=pathToGate.end());
 LANE_CHECK(std::find(pathToGate.begin(),pathToGate.end(),west.last)!=pathToGate.end());
 constexpr const char* columns="start,edge,hash_before,hash_after,links,new_links,length_m\n";
 output<<columns;
 std::ofstream all,alley;
 if(argc==4){alley.open(argv[3]);LANE_CHECK(alley.good());alley<<columns;}
 if(argc>=3){all.open(argv[2]);LANE_CHECK(all.good());all<<columns;}
 int drives=0;
 for(int i=0;i<int(cat.points.size());i++){
  auto start=cat.points[i].road;
  auto path=newer.route(start);uint64_t key=itineraryKey(path);
  const bool changed=key!=prior[i];
  if(changed)++count;
  if(!changed&&argc==2)continue;
  if(path.empty()){std::cout<<"lost "<<i<<"\n";lost++;continue;}
  if(prior[i]==itineraryKey({}))++improved;
  const auto trace=rules.trace(net,path,start.s,cat.goal.s);
  int fresh=0;
  for(size_t j=0;j<path.size();j++){
   const int k=path[j]; if(size_t(k)>=unchanged)++fresh;
   LANE_CHECK(rules.accepts(net,k));
   if(j>0)LANE_CHECK(rules.turn(net,path[j-1],k)&&newer.fits(path[j-1],k));
  }
  auto write=[&](std::ostream& row){
   row<<i<<","<<start.id<<","<<prior[i]<<","<<key<<","<<path.size()<<","<<fresh<<","<<trace.length()<<"\n";
  };
  if(changed){links+=fresh;write(output);}
  if(argc>=3){
   // Slot 1 is Yonsei's gate itself. It has a valid zero-metre route.
   if(i==1){LANE_CHECK(trace.length()<.001);continue;}
   LANE_CHECK(trace.length()>0.);
   write(all);++drives;
   if(argc==4&&std::any_of(path.begin(),path.end(),[&](int id){return single.at(id);}))write(alley);
  }
 }
 if(argc>=3)LANE_CHECK(all.good()&&drives==22847);
 if(argc==4)LANE_CHECK(alley.good());
 std::cout<<"Single-file links "<<converted<<", fits "<<std::size(SeoulAlleys::fits)<<"\n";
 std::cout<<"checked "<<cat.points.size()<<" starts, changed "<<count<<" improved "<<improved<<" lost "<<lost<<" new links "<<links<<"\n";
 LANE_CHECK(!lost&&cat.points.size()==22848&&count==1263&&output.good());
}
