// Find traversable turns touching a raised deck. Use the same node
// indices, directions and heights as the playable game. No map scraping.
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
 LANE_CHECK(argc==5);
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


std::ofstream out(argv[1]);
out<<std::fixed<<std::setprecision(4);
std::vector<std::vector<int>> byNode(net.nodes.size());
std::ofstream data(argv[2]);data<<std::fixed<<std::setprecision(5);
for(int k=0;k<int(net.links.size());k++){
 auto& e=net.links[k];
 if(rules.accepts(net,k))byNode[e.a].push_back(k);
 if(!(e.flags&2))continue;
 auto a=net.nodes[e.a],b=net.nodes[e.b];
 data<<k<<","<<e.a<<","<<e.b<<","<<e.way<<","<<e.flags<<","<<e.width<<","<<a.p.x<<","<<a.p.y<<","<<a.z<<","<<b.p.x<<","<<b.p.y<<","<<b.z<<"\n";
}
std::ofstream deck(argv[3]);deck<<std::fixed<<std::setprecision(6);
for(auto [tag,k]:net.modelDecks)deck<<int(tag>>48)-128<<'_'<<int((tag>>40)&255)-128<<","<<((tag>>20)&1048575)<<","<<(tag&1048575)<<","<<(k<0?-k-1:k)<<"\n";
// Record the actual rounded pilot paths as well as the raw lane offsets.
std::ofstream drive(argv[4],std::ios::binary);
auto record=[&](uint32_t i){drive.write(reinterpret_cast<const char*>(&i),sizeof i);};
auto value=[&](float a){drive.write(reinterpret_cast<const char*>(&a),sizeof a);};
int tested=0,ok=0;
for(int k=0;k<int(net.links.size());k++){
 auto& link=net.links[k];
 if(!rules.accepts(net,k))continue;
 for(int next:byNode[link.b]){
  auto& leg=net.links[next];
  if(0==((link.flags|leg.flags)&2)||!rules.turn(net,k,next))continue;
  if((link.flags|leg.flags)&(Network::gradedFlag|Network::coveredFlag))continue;
  tested++;
  auto trace=rules.trace(net,{k,next},0.,leg.len);
  LANE_CHECK(trace.track.size()>=2&&trace.track.size()<=30000);
  record(k);record(next);record(uint32_t(trace.track.size()));
  for(const auto& v:trace.track){
   value(float(v.p.x));value(float(v.p.y));value(float(v.z));
  }
  // Include same-way continuations to catch rails that extend beyond
  // a short mesh subdivision before the actual turn.
  int ids[]={k,next};
  for(int dir:{0,1}){
   auto id=ids[dir],m=ids[1-dir];
   auto& e=net.links[id];auto& v=net.links[m];
   if(!(e.flags&2))continue;
   auto a=net.nodes[e.a],b=net.nodes[e.b],other=net.nodes[dir?v.a:v.b];
   out<<id<<","<<e.a<<","<<e.b<<","<<e.way<<","<<e.flags<<","<<e.width<<","<<a.p.x<<","<<a.p.y<<","<<a.z<<","<<b.p.x<<","<<b.p.y<<","<<b.z<<","<<m<<","<<v.way<<","<<v.flags<<","<<v.width<<","<<dir<<","<<other.p.x<<","<<other.p.y<<","<<other.z<<","<<net.dir(k).dot(net.dir(next));
   for(int l:{k,next}){
    double d=net.links[l].len;
    for(double step:{0.,.5,1.}){
     auto p=net.laneAt(l,d*step);out<<","<<p.x<<","<<p.y;
    }
   }
   out<<"\n";
   ok++;
  }
 }
}
LANE_CHECK(drive.good()&&deck.good()&&data.good()&&out.good()&&ok>=tested&&tested>30000);
std::cout<<"tested="<<tested<<" faces="<<ok<<"\n";
}
