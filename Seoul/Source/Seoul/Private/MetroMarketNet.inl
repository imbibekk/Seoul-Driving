#pragma once
// Baegun market (Dobong). The survey has lane centres on Uicheon-ro,
// but not among the stalls. The fit below is constrained by retainable
// building outlines and the two unchanged ends, not a survey measurement.
namespace SeoulMarket {
using SeoulRoads::XY;
struct Seat {int id;XY original,fit;};
inline constexpr Seat road[]={
 {216196,{3303.09,-9074.83},{3303.09,-9074.83}},
 {216313,{3311.03,-9075.04},{3311.03,-9075.04}},
 {216314,{3333.05,-9074.00},{3333.05,-9076.02}},
 {216315,{3346.86,-9076.70},{3346.59,-9078.45}},
 {216316,{3356.19,-9079.56},{3355.70,-9081.35}},
 {216317,{3358.75,-9080.80},{3358.31,-9082.38}},
 {216318,{3372.51,-9087.44},{3372.51,-9087.44}},
 {216319,{3393.29,-9097.28},{3393.29,-9097.28}},
 {216224,{3417.27,-9108.65},{3417.27,-9108.65}}
};
inline constexpr Seat fork[]={
 road[1],
 {216425,{3324.47,-9056.68},{3323.31,-9056.40}},
 {216426,{3335.95,-9038.05},{3337.64,-9038.70}},
 {216427,{3338.10,-9027.54},{3341.10,-9028.15}},
 {216386,{3345.13,-9010.15},{3345.13,-9010.15}}
};
inline constexpr int east[]={433624,433875,433878,433880,433882,433884,433887,433889};
inline constexpr int west[]={433874,433877,433879,433881,433883,433886,433888,433685};
inline constexpr int south[]={433876,434138,434140,434142};
inline constexpr int north[]={434137,434139,434141,434054};
// Width is the shared paved surface. At the pinch between the villa and
// the low wall, vehicles pass one at a time. A centre line would be false.
inline constexpr double paved=4.52;
inline constexpr double sideWidth(int j){return j==4?2.76:4.24;}
inline bool fit(SeoulRoads::Network& graph,SeoulPilot::Rules& rules){
 using namespace SeoulPilot;
 if(graph.nodes.size()<=216436||graph.links.size()<=434159||
   rules.properties.size()!=graph.links.size()||
   (!rules.trafficMasks.empty()&&rules.trafficMasks.size()!=graph.links.size()))return false;
 auto validStreetSeries=[&](const auto& path,const auto& forward,const auto& back,uint64_t way){
  int j=0;
  for(auto& v:path){
   auto& node=graph.nodes[v.id];
   if((node.p-v.original).length()>.017||
      ((v.fit-v.original).length()>.01&&node.signal>=0))return false;
   if(j){
    for(int arc:{forward[j-1],back[j-1]}){
     auto& q=graph.links[arc];
     if(q.way!=way||q.flags||q.lanes!=2||std::abs(q.width-5.76)>.01||!graph.activeLink(arc)||
        q.a!=path[j-int(arc==forward[j-1])].id||q.b!=path[j-int(arc==back[j-1])].id||
        graph.stopBars.count(arc)||(!rules.trafficMasks.empty()&&rules.trafficMasks[arc])||
        (rules.properties[arc]&~Clearance)!=Local)return false;
    }
   }
   ++j;
  }
  return true;
 };
 if(!validStreetSeries(road,east,west,381663317ULL)||!validStreetSeries(fork,south,north,412553145ULL))return false;
 // The two dead-end traces pass through occupied shopfronts. Both
 // directions already fail the clearance audit. Also exclude them from
 // the fallback navigation graph while keeping the building indices.
 for(int arc:{433885,434159,433890,434152,434153,434154,434155,434156,434157,434158}){
  if(graph.links[arc].way!=(arc==433885||arc==434159?412553153ULL:412553152ULL)||
     rules.properties[arc]!=(Local|Clearance)||
     (!rules.trafficMasks.empty()&&rules.trafficMasks[arc]))return false;
  graph.closeDirection(arc);
 }
 for(auto& v:road)if((v.fit-v.original).length()>.01)graph.nodes[v.id].p=v.fit;
 for(auto& v:fork)if((v.fit-v.original).length()>.01)graph.nodes[v.id].p=v.fit;
 std::vector<int> changed={433885,434159,434143,434146};
 for(int j=0;j<8;j++){
  if(!rules.accepts(graph,west[j]))return false;
  auto& lane=graph.links[west[j]];
  lane.lanes=1;lane.flags|=8;lane.width=j==7?5.76:paved;
  rules.properties[east[j]]|=WrongWay;
  graph.closeDirection(east[j]);
  changed.push_back(east[j]);changed.push_back(west[j]);
 }
 for(int j=0;j<4;j++)for(int arc:{south[j],north[j]}){
  auto& q=graph.links[arc];
  q.width=sideWidth(j+1);q.lanes=1;q.flags|=SeoulRoads::Network::sharedFlag;
  rules.bands.erase(arc);
  changed.push_back(arc);
 }
 graph.refitLinks(changed);
 return true;
}
}
