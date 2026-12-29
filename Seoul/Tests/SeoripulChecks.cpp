// Test the new Isu connection, both directions under the park and the unchanged surface routes.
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
 using namespace SeoulSeoripul;
 LANE_CHECK(net.nodes.size()==SeoulSeoripul::base+points&&net.links.size()==first+count);
 LANE_CHECK(!SeoulSeoripul::connect(net,rules,levels));
 LANE_CHECK(!levels.augment(roadData,sizeof(roadData),true));
 LANE_CHECK(net.links.size()==rules.properties.size()&&net.links.size()==rules.trafficMasks.size());
 for(int e:isu){
  LANE_CHECK(rules.accepts(net,e)&&net.links[e].way==180126089ULL);
  LANE_CHECK((rules.properties[e]&NoStart)&&!(rules.properties[e]&Unverified));
 }
 LANE_CHECK(rules.turn(net,304639,304637)&&rules.turn(net,304636,304640));
 LANE_CHECK(mappedEastJunction(net));
 int ends=0,slopes=0;
 for(const auto& strip:levels.strips)if(strip.way==684691948ULL){
  RoadLevels::Hit hit;hit.road=&strip;
  for(int k=1;k<int(strip.samples.size());k++){
   const auto& a=strip.samples[k-1];const auto& b=strip.samples[k];
   const bool open=eastJunction(strip,k),slope=!open&&eastJunction(strip,k+1);
   ends+=open;slopes+=slope;
   for(double side:{-12.2,-9.85,0.,9.85,11.08,12.2})for(int i=0;i<=19;++i){
    const double f=(i+.5)/20.;
    const XY p=(a.p+a.n*side)*(1.-f)+(b.p+b.n*side)*f;
    LANE_CHECK(eastJunction(hit,p)==open);
    LANE_CHECK(std::abs(approachFraction(hit,p)-(open?0.:(slope?1.-f:1.)))<.002);
   }
  }
 }
 LANE_CHECK(ends==3&&slopes==1);
 int samples=0;
 auto check=[&](int id){
  const auto& e=net.links[id];
  LANE_CHECK(SeoulSeoripul::part(e.way)&&e.lanes==6&&std::abs(e.width-19.2)<.004);
  LANE_CHECK(rules.accepts(net,id));
  int steps=int(std::ceil(e.len/.27));
  for(int j=0;j<steps;j++)for(int m=1;m<=3;m++){
   double along=(j+.5)*e.len/steps;
   auto hit=levels.find(net.laneAt(id,along,m),net.zAt(id,along),.34,.44,1.12);
   LANE_CHECK(hit.road&&hit.road->way==e.way&&hit.inside(1.12));
   LANE_CHECK(std::abs(hit.lateral)>1.42&&std::abs(hit.lateral)<8.17);
   LANE_CHECK(std::abs(hit.level-net.zAt(id,along))<.075);
   ++samples;
  }
 };
 for(int j=first;j<first+count;j++)check(j);
 for(int j:{402381,402383,429869,430697})check(j);
 Destination plan(net,rules);
 const auto dongjak=cat.points.at(1727).road;
 int outbound=0,home=0,via=0;
 for(int goal=0;goal<11;goal++){
  auto to=cat.points.at(places[goal].index).road;
  LANE_CHECK(plan.plan(to));
  auto path=plan.route(dongjak);LANE_CHECK(!path.empty());
  int links=0,through=0;
  for(int e:path){
   if(e>=first){++links;LANE_CHECK(net.dir(e).x>.90);}
   if(std::find(std::begin(isu),std::end(isu),e)!=std::end(isu))through++;
  }
  LANE_CHECK(through==6);via++;
  LANE_CHECK(links==((goal==4||goal==5||goal==9)?count/2:0));
  if(!links)continue;
  ++outbound;
  if(goal==5){
   const auto trip=rules.trace(net,path,dongjak.s,to.s);
   LANE_CHECK(trip.length()>5498.&&trip.length()<5501.);
  }
  LANE_CHECK(plan.plan(dongjak));
  auto back=plan.route(to);
  int west=0;
  for(int e:back)if(e>=first){++west;LANE_CHECK(net.dir(e).x<-.90);}
  LANE_CHECK(west==count/2);home++;
 }
 LANE_CHECK(home==3&&via==11&&outbound==3);
 std::cout<<"Seoripul "<<samples<<" lane probes, "<<via<<" Isu approaches, "<<outbound<<" east, "<<home<<" west\n";
}
