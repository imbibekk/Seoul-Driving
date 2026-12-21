// Read-only route probe. Build with -I Source/Seoul/Public -lz.
// Reads a list of flagged directed links from stdin. Emit the native lane
// plan around each link for every origin using it, including spawn offsets.
#include "LaneFixture.h"
#include "PilotDriver.h"
#include <iostream>
#include <iomanip>
using namespace SeoulPilot;
int main(){
 Network net;
 base(net);
 auto overlay=file("Connections.bin");
 LANE_CHECK(net.loadConnections(overlay.data(),overlay.size()));
 feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);memorial(net);
 decks(net);passages(net);sections(net);bars(net);
 auto speeds=file("PilotSpeeds.bin");
 LANE_CHECK(net.loadSpeeds(speeds.data(),speeds.size()));
 Rules rules;
 auto limits=file("PilotRules.bin");
 LANE_CHECK(rules.load(net,limits.data(),limits.size()));
 Catalog starts;
 auto pts=file("PilotStarts.bin");
 LANE_CHECK(starts.load(net,rules,pts.data(),pts.size()));
 Destination plan{net,rules};
 LANE_CHECK(plan.plan(starts.goal));
 int k;std::unordered_set<int> wanted;
 while(std::cin>>k){
  LANE_CHECK(k>=0&&size_t(k)<net.links.size());
  wanted.insert(k);
 }
 LANE_CHECK(!wanted.empty());
 std::cout<<std::fixed<<std::setprecision(4);
 for(int id:wanted){
  const auto &e=net.links[id];const auto a=net.nodes[e.a].p,b=net.nodes[e.b].p;
  std::cout<<"L "<<id<<" "<<a.x<<" "<<a.y<<" "<<b.x<<" "<<b.y<<" "<<e.width<<" "<<e.lanes<<" "<<e.way<<"\n";
 }
 for(size_t i=0;i<starts.points.size();++i){
  auto from=starts.points[i].road;
  if(i==1)continue;
  auto edges=plan.route(from);
  LANE_CHECK(!edges.empty());
  std::vector<int> check;
  for(auto id:edges)if(wanted.count(id))check.push_back(id);
  if(check.empty())continue;
  auto route=rules.trace(net,edges,from.s,plan.end.s);
  std::cout<<"R "<<i<<" "<<itineraryKey(edges);
  for(int id:check)std::cout<<" "<<id;
  std::cout<<"\n";
  for(const auto& p:route.track){
   bool near=false;
   for(auto id:check){
    const auto& e=net.links[id];
    const XY mid=(net.nodes[e.a].p+net.nodes[e.b].p)*.5;
    if((mid-p.p).length()<60.+e.len*.5){near=true;break;}
   }
   if(near)std::cout<<"P "<<p.s<<" "<<p.p.x<<" "<<p.p.y<<" "<<p.z<<" "<<p.id<<"\n";
  }
 }
 return 0;
}
