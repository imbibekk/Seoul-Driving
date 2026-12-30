// Elevation source for Tools/realism_levels.py. Only the active graph
// is sampled. The optional --fitted output includes the derived offsets.
#include <map>
#include "LaneFixture.h"
#include "PilotDriver.h"
#include "MetroSamilNet.inl"
#include "MetroSinwolNet.inl"
#include "MetroSeoripulNet.inl"
#include "MetroNamsanNet.inl"
using namespace SeoulPilot;
using namespace SeoulRoads;
int main(int argc,char** argv){
 LANE_CHECK(argc==2||(argc==3&&std::string(argv[2])=="--fitted"));
 const bool verify=argc==3;
 FILE* out=std::fopen(argv[1],"wb");
 LANE_CHECK(out);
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
 LANE_CHECK(levels.augment(SeoulSamil::surfaceData,sizeof(SeoulSamil::surfaceData),true));
 LANE_CHECK(levels.augment(SeoulSamil::parkData,sizeof(SeoulSamil::parkData),true));
 LANE_CHECK(SeoulSamil::connect(net,rules));
 LANE_CHECK(SeoulSinwol::connect(net,rules,levels));
 LANE_CHECK(SeoulSeoripul::connect(net,rules,levels));
 LANE_CHECK(SeoulNamsan::connect(net,rules,levels,true,verify));
 std::map<int,int> spans;
 for(auto [key,id]:net.modelDecks)spans[id<0?-1-id:id]++;
 for(int i=0;i<int(net.links.size());i++){
  if(!net.activeLink(i))continue;
  const auto& link=net.links[i];
  const auto& a=net.nodes[link.a];const auto& b=net.nodes[link.b];
  std::fprintf(out,"%d %llu %d %d %.6f %.6f %.6f %.6f %.6f %.6f %.4f %d %d %d %d %d\n",
   i,(unsigned long long)link.way,link.a,link.b,a.p.x,a.p.y,a.z,b.p.x,b.p.y,b.z,
   link.width,int(link.flags),int(link.lanes),a.signal,b.signal,int(spans.count(i)>0));
 }
 LANE_CHECK(!std::ferror(out)&&!std::fclose(out));
}
