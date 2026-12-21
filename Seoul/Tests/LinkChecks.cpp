// Inspect the active overlay after all road supplements have loaded.
// Read directed edge IDs from stdin. This tool never changes the road rules.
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
 LANE_CHECK(SeoulNamsan::connect(net,rules,levels));

 std::set<int> inspected;
 std::cout<<"id,way,from_node,to_node,active,properties,accepted\n";
 int k;
 while(std::cin>>k){
  LANE_CHECK(k>=0&&k<int(net.links.size())&&inspected.insert(k).second);
  const auto& link=net.links[k];
  std::cout<<k<<','<<link.way<<','<<link.a<<','<<link.b<<','<<net.activeLink(k)<<','
    <<int(rules.properties[k])<<','<<rules.accepts(net,k)<<'\n';
 }
 LANE_CHECK(std::cin.eof()&&!inspected.empty()&&std::cout.good());
}
