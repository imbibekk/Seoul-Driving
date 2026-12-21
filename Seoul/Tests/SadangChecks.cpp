// Export the two Sadang turns with identical road IDs and traffic variants.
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

int main(int argc,char **argv){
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

 std::ofstream out(argv[1]);LANE_CHECK(out.good());
 out<<"start,updated,lane,phase,at,x,y,ux,uy,edge\n"<<std::fixed<<std::setprecision(6);
 const auto corner=pairId(84571,84574),through=pairId(74016,72695);
 LANE_CHECK(rules.cornerFit.count(corner)&&rules.mergeGuides.count(through));
 auto prior=rules;
 prior.cornerFit.erase(corner);prior.mergeGuides.erase(through);
 Destination plan(net,rules);
 const auto goal=cat.points.at(1).road;
 LANE_CHECK(plan.plan(goal));
 for(int id: {15506,15626,15643}){
  auto start=cat.points.at(id).road;
  const auto path=plan.route(start);LANE_CHECK(!path.empty());
  const bool junction=id==15506;
  const XY at=junction?XY(-223.58,10111.05):XY(-173.151,9638.1387);
  for(int lane=0;lane<(junction?7:1);lane++){
   for(int phase=0;phase<(junction?10:1);phase++){
    for(int updated=0;updated<2;updated++){
     const auto& controller=updated?rules:prior;
     const double entry=start.s+phase*.24;
     LANE_CHECK(entry<net.links[start.id].len);
     auto line=controller.trace(net,path,entry,goal.s,lane);
     const double station=junction?1127:id==15626?36:207;
     double nearest=100.;
     for(int i=-190;i<=190;i++){
      double s=station+i*.1;
      auto p=line.at(s);auto v=line.heading(s);
      nearest=std::min(nearest,(p.p-at).length());
      out<<id<<','<<updated<<','<<lane<<','<<phase<<','<<s<<','<<p.p.x<<','<<p.p.y<<','<<v.x<<','<<v.y<<','<<p.id<<'\n';
     }
     LANE_CHECK(nearest<5.0);
    }
   }
  }
 }
 LANE_CHECK(out.good());
}
