// Heights are game metres relative to the city datum. Roadview confirms
// that the roads pass at separate levels. It supplies no survey elevations.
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
 LANE_CHECK(SeoulNamsan::connect(net,rules,levels,false));
 const auto prior=net.nodes;
 const auto count=net.links.size();
 LANE_CHECK(SeoulGyo::apply(net));
 LANE_CHECK(net.links.size()==count&&net.nodes.size()==prior.size());
 const std::set<int> approaches(std::begin(SeoulGyo::paved),std::end(SeoulGyo::paved));
 LANE_CHECK(approaches.size()==42);
 int modified=0;
 for(int k=0;k<int(prior.size());++k){
  const auto& n=net.nodes[k];
  LANE_CHECK(n.p.x==prior[k].p.x&&n.p.y==prior[k].p.y&&n.signal==prior[k].signal);
  const double dz=n.z-prior[k].z;
  if(approaches.count(k)){
   LANE_CHECK(dz>0.&&std::abs(dz-SeoulGyo::lift(n.p.x,n.p.y))<1.e-7);
  }else if(dz!=0.){
   LANE_CHECK((k>=109742&&k<=109747)||(k>=109698&&k<=109702)||k==110095||k==110363);
  }
  modified+=dz!=0.;
 }
 LANE_CHECK(modified==55);
 LANE_CHECK(SeoulGyo::join(net,rules));
 LANE_CHECK(net.links.size()==count+8&&net.nodes.size()==prior.size()+7);
 std::vector<int> approach{SeoulGyo::entering};
 for(size_t k=count;k<count+8;++k){
  const auto& leg=net.links[k];
  LANE_CHECK(rules.accepts(net,int(k))&&rules.turn(net,approach.back(),int(k)));
  LANE_CHECK(leg.lanes==1&&leg.flags==26&&leg.width>=3.19);
  approach.push_back(int(k));
 }
 LANE_CHECK(rules.turn(net,approach.back(),SeoulGyo::exiting));
 approach.push_back(SeoulGyo::exiting);
 auto trace=rules.trace(net,approach,0.,net.links[SeoulGyo::exiting].len);
 LANE_CHECK(trace.length()>95.&&trace.length()<113.);
 auto keyed=[&](int link,int road,int span){
  auto key=Network::deckKey(-6,5,road,span);
  LANE_CHECK(net.modelDecks.count(key)&&net.modelDecks.at(key)==link);
  LANE_CHECK((net.links[link].flags&2)&&(net.links[link].flags&8));
 };
 for(int j=0;j<7;++j)keyed(223777+j,70,18+j);
 for(int j=0;j<5;++j)keyed(223732+j,68,1+j);
 double grade=0.;
 for(int k:{223777,223778,223779,223780,223781,223782,223783,224337,224338,
            224339,224962,223732,223733,223734,223735,223736,223737}){
  const auto& e=net.links[k];
  grade=std::max(grade,std::abs(net.nodes[e.a].z-net.nodes[e.b].z)/e.len);
 }
 LANE_CHECK(grade<.093);
 // Check every wheel track on the lower expressway, including the merge.
 int tracks=0;
 for(int k:{224034,224035,224036}){
  const auto& e=net.links[k];
  LANE_CHECK(e.way==525856592ULL&&!(e.flags&2));
  for(double s=.1;s<e.len;s+=.2)for(int lane=0;lane<e.lanes;++lane){
   for(double lateral:{-.75,0.,.75}){
    auto p=net.nodes[e.a].p+net.dir(k)*s+net.dir(k).right()*(((lane+.5)/e.lanes-.5)*e.width+lateral);
    LANE_CHECK(SeoulGyo::lift(p.x,p.y)==0.);
    ++tracks;
   }
  }
 }
 int pairs=0;
 double lowest=1.e6,previous=1.e6;
 for(int k:{223780,223781,223782,223783,224338,224339,224962,223732,223733}){
  for(int under:{224035,224036}){
   const auto& a=net.links[k];const auto& b=net.links[under];
   const auto d=net.nodes[b.a].p-net.nodes[a.a].p;
   const auto u=net.dir(k),v=net.dir(under);
   const double s=d.det(v)/u.det(v),t=d.det(u)/u.det(v);
   if(s<0.||s>=a.len||t<0.||t>=b.len)continue;
   LANE_CHECK(a.a!=b.a&&a.b!=b.b&&a.a!=b.b&&a.b!=b.a);
   auto space=[&](const auto& table){
    return std::lerp(table[a.a].z,table[a.b].z,s/a.len)-
           std::lerp(table[b.a].z,table[b.b].z,t/b.len);
   };
   lowest=std::min(lowest,space(net.nodes));
   previous=std::min(previous,space(prior));
   ++pairs;
  }
 }
 LANE_CHECK(pairs==2&&previous<2.&&lowest>=5.75);
 LANE_CHECK(net.links[688438].way==SeoulGyo::feeder&&net.links[688438].b==net.links[224035].a);
 LANE_CHECK(!SeoulGyo::merge(SeoulGyo::feeder,-5551.13,5840.94));
 LANE_CHECK(SeoulGyo::merge(SeoulGyo::feeder,-5508.22,5909.41));
 LANE_CHECK(!SeoulGyo::merge(525856592ULL,-5474.73,5952.80));
 std::cout<<"Seoulgyo: "<<pairs<<" grade separations, "<<tracks<<" lower wheel positions, "
          <<modified<<" adjusted elevations, maximum grade "<<grade<<", minimum centreline "
          <<previous<<" -> "<<lowest<<" m.\n";
}
