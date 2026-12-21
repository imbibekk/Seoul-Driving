// Cross-check the four passenger routes against signed entrance IDs.
// Run from the project root with the standard lane fixture.
#include "LaneFixture.h"
#include "PilotDriver.h"
#include "MetroSamilNet.inl"
#include "MetroSinwolNet.inl"
#include "MetroSeoripulNet.inl"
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
int main(){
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
 using namespace SeoulSinwol;
 LANE_CHECK(!connect(net,rules,levels));
 LANE_CHECK(!levels.augment(roadData,sizeof(roadData),true));
 int failures=0,probes=0,used=0;
 auto checkAt=[&](XY p,double h,int k,double radius){
  auto hit=levels.find(p,h,.34,.44,radius);
  if(!hit.road||!hit.inside(radius)){
   if(failures++<8)std::cerr<<"miss "<<k<<" "<<net.links[k].way<<" "<<p.x<<","<<p.y<<" z="<<h<<"\n";
  }
  ++probes;
 };
 auto linkTest=[&](int k){
  const auto& e=net.links[k];
  LANE_CHECK(rules.accepts(net,k));
  int n=std::max(2,int(std::ceil(e.len/.6)));
  for(int j=0;j<n;j++){
   double d=(j+.5)*e.len/n,z=net.zAt(k,d);
   checkAt(net.laneAt(k,d,0),z,k,1.12);
   if(e.lanes==2)checkAt(net.laneAt(k,d,1),z,k,1.12);
  }
 };
 for(int k=first;k<first+count;++k)linkTest(k);
 for(auto& t:ties)linkTest(t.edge);
 std::cout<<"Checked "<<probes<<" lane samples, misses "<<failures<<"\n";
 Destination planner(net,rules);
 for(auto [f,t]: {std::pair{40701,688278},{40701,224035},{192046,41740},{224016,41740}}){
  Fix from{};from.id=f;from.s=net.links[f].len*.05;
  Fix to{};to.id=t;to.s=net.links[t].len*.9;
  LANE_CHECK(planner.plan(to));
  auto path=planner.route(from);LANE_CHECK(!path.empty());
  int newLinks=0;
  for(size_t j=0;j<path.size();j++){
   auto e=path[j];
   if(e>=first)++newLinks;
   if(j)LANE_CHECK(rules.turn(net,path[j-1],e)&&planner.fits(path[j-1],e));
  }
  LANE_CHECK(newLinks>1100);
  auto line=rules.trace(net,path,from.s,to.s);
  std::cout<<f<<" -> "<<t<<" "<<line.length()<<" m, "<<newLinks<<" new links\n";
  LANE_CHECK(line.length()>7080&&line.length()<8400);
  for(double d=.1;d<line.length();d+=.45){
   auto p=line.at(d);
   // The sampled path carries its next vertex ID. Before entering
   // the cut, check the actual road carrying the car at this station.
   if(p.id>=first&&p.id<first+3){
    auto& e=net.links[p.id];
    double along=(p.p-net.nodes[e.a].p).dot(net.dir(p.id));
    if(along<-.24){
     auto& entry=net.links[f];
     XY delta=p.p-net.nodes[entry.b].p;
     double station=entry.len+delta.dot(net.dir(f));
     LANE_CHECK(entry.b==e.a&&station>=-.05&&station<=entry.len+.35);
     LANE_CHECK(std::abs(delta.det(net.dir(f)))+1.02<=entry.width*.5+.12);
     LANE_CHECK(std::abs(net.zAt(f,station)-p.z)<.15);
     ++probes;continue;
    }
   }
   if(p.id>=first||(net.links[p.id].flags&64))checkAt(p.p,p.z,p.id,1.02);
  }
 }
 for(int j=0;j<11;++j){
  auto to=cat.points[places[j].index].road;LANE_CHECK(planner.plan(to));
  for(const auto& origin:origins){
   auto from=cat.points[origin.index].road;
   auto path=planner.route(from);LANE_CHECK(!path.empty());
   bool through=false,toRiver=false;
   for(int k:path)if(k>=first&&k<first+count){through=true;if(olympic(net.links[k].way))toRiver=true;}
   LANE_CHECK(through==(origin.index==origins[10].index&&j!=1&&j!=10));
   if(!through)continue;
   LANE_CHECK(toRiver==(j==3||j==4||j==5||j==6||j==9));
   ++used;
  }
 }
 auto guro=cat.points[origins[10].index].road;
 LANE_CHECK(planner.plan(guro));
 int returns=0;
 for(const auto& place:places){
  auto start=cat.points[place.index].road;
  auto path=planner.route(start);
  LANE_CHECK(!path.empty());
  bool useTunnel=false,fromOlympic=false,fromYeoui=false;
  for(int k:path)if(k>=first&&k<first+count){
   uint64_t way=net.links[k].way;
   useTunnel|=way==862460945ULL;
   fromOlympic|=way==862460947ULL;
   fromYeoui|=way==931083419ULL;
  }
  LANE_CHECK(useTunnel==(place.index!=12623&&place.index!=2019&&place.index!=1));
  if(!useTunnel)continue;
  LANE_CHECK(fromYeoui!=fromOlympic);
  LANE_CHECK(fromOlympic==(place.index==3214||place.index==17236||place.index==2305));
  ++returns;
 }
 LANE_CHECK(returns==8);
 std::cout<<"Portal and branch probes "<<probes<<" misses "<<failures<<" Guro trips "<<used<<"\n";
 LANE_CHECK(!failures&&used==9);
}
