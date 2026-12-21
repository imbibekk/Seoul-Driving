// Rules and signal tables are indexed by the original directed edge IDs.
// Append only after the stock data has been checked against its own header.
#pragma once
#include "MetroSamilData.inl"
#include "MetroRampJoin.inl"
namespace SeoulSamil {
inline bool connect(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 using namespace SeoulPilot;
 if(net.links.size()!=first||net.nodes.size()!=firstNode||rules.properties.size()!=first||
    (!rules.trafficMasks.empty()&&rules.trafficMasks.size()!=first))return false;
 if(!SeoulDeckJoin::prepare(net))return false;
 // This was a degree-one orphan. The first northbound exit span now
 // rises from the tunnel invert to its unchanged second vertex.
 auto& old=net.links[691825];
 if(old.a!=348595||old.b!=348596||old.way!=135131180||old.flags!=28||
    net.nodes[old.a].signal>=0||rules.properties[691825]!=(Major|Clearance))return false;
 net.nodes[old.a].z=portalZ;old.flags|=SeoulRoads::Network::gradedFlag;
 // The legacy surface run intersected a solid 3.2 m wall at the toll
 // canopy. Reclassify just its graded replacement. The structure and
 // the two lane envelopes are checked together by -SamilReview.
 rules.properties[691825]=Major|NoStart;
 if(!rules.trafficMasks.empty())rules.trafficMasks[691825]=0;
 // The original exit has no incoming link. Its first three vertices
 // are the downhill cutting. The fourth vertex remains unchanged.
 for(int i=0;i<3;i++){
  auto& e=net.links[689345+i];
  if(e.a!=346238+i||e.b!=346239+i||e.way!=244399271ULL||e.flags!=28||
     net.nodes[e.a].signal>=0||!rules.accepts(net,689345+i))return false;
  net.nodes[e.a].z=exitZ[i];e.flags|=SeoulRoads::Network::gradedFlag;
 }
 if(!net.loadFeeders(payload,sizeof(payload),true))return false;
 if(net.links.size()!=first+count||net.nodes.size()!=firstNode+nodes)return false;
 // Preserve ordinary through traffic and all existing stops. These links
 // are not independent origins. No extra assumed turn permissions.
 rules.properties.resize(first+count,Major|NoStart);
 if(!rules.trafficMasks.empty())rules.trafficMasks.resize(first+count,0);
 for(const Branch& branch:routes){
  if(!rules.turn(net,branch.incoming,branch.first)||!rules.turn(net,branch.last,branch.outgoing))return false;
  if(net.dir(branch.incoming).dot(net.dir(branch.first))<.85||
     net.dir(branch.last).dot(net.dir(branch.outgoing))<.85)return false;
  const auto start=net.links[branch.first].a;
  // Only the continuous westbound flow and the right turn from the
  // library exit may enter Sowol-ro. Never add a U-turn at this point.
  const bool library=start==146459;
  if(library&&(!rules.turn(net,293803,branch.first)||net.links[293803].way!=357958295ULL))return false;
  for(int i=0;i<first;i++)if(net.links[i].b==start&&i!=branch.incoming&&!(library&&i==293803))
   rules.banned.insert(pairId(i,branch.first));
  net.outgoing(net.links[branch.last].b,[&](int i){
   if(i!=branch.outgoing)rules.banned.insert(pairId(branch.last,i));
  });
 }
 rules.banned.insert(pairId(294855,294039));
 rules.banned.insert(pairId(293803,294038));
 // Haebangchon. The through route can use this one-block loop when
 // approaching from the eastbound side of the divided arterial. Keep
 // the corner buildings and the normal opposing-lane and yield checks.
 const auto& south=net.links[296811];const auto& alley=net.links[295278];const auto& west=net.links[296343];
 if(south.way!=474076983||alley.way!=464648833||west.way!=1147807765||
    south.b!=alley.a||alley.b!=west.a||std::abs(alley.len-29.002)>.02||std::abs(west.len-51.432)>.02)return false;
 if(!rules.cornerFit.emplace(pairId(296811,295278),std::make_pair(-.65,-.8)).second||
    !rules.cornerFit.emplace(pairId(295278,296343),std::make_pair(.4,.8)).second)return false;
 for(int i=first;i<first+count;i++)if(!rules.accepts(net,i))return false;
 return true;
}
}

