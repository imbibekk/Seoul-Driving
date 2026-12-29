// Join the two isolated portal nodes. Retain the original four approach
// IDs so existing signal, bus and turn tables keep their meanings.
#pragma once
#include "MetroSeoripulData.inl"
namespace SeoulSeoripul {
inline constexpr uint64_t tunnel=178441451ULL;
inline constexpr int isu[]={304636,304640,304642,304645,304647,304649,304639,304641,304644,304646,304648,304650};
inline bool part(uint64_t way){
 return way==tunnel||way==523141749ULL||way==684691948ULL;
}
// The east cut meets Donggwang-ro (6.4 m) and Myeongdal-ro (13.8 m)
// at a single surface node. The wider south leg is oblique, so its
// upstream corner is 9.45 m from the node at the outer gallery edge.
// End the cut walls at the first full mesh section outside that corner.
inline bool eastJunction(const RoadLevels::Strip& r,int k){
 if(r.way!=684691948ULL||k<1||k>=int(r.samples.size()))return false;
 const auto& tip=r.samples.back();
 if((tip.p-SeoulRoads::XY{2414.858,9260.878}).size2()>.022*.022)return false;
 return tip.s-r.samples[k].s<9.65;
}
// Test the transverse joint in plan. At a standing start on a slope,
// choosing a strip by altitude alone can pick the seam behind the player.
inline double approachFraction(const RoadLevels::Hit& h,SeoulRoads::XY p){
 if(!h.road||h.road->way!=684691948ULL)return 1.;
 const auto& r=*h.road;
 int i=int(r.samples.size())-1;
 while(i>0&&eastJunction(r,i))--i;
 if(i<1||i==int(r.samples.size())-1)return 1.;
 const auto& seam=r.samples[i];
 const double d=(seam.p-r.samples[i-1].p).det(seam.n);
 if(std::abs(d)<1.e-6)return 1.;
 return std::clamp((seam.p-p).det(seam.n)/d,0.,1.);
}
inline bool eastJunction(const RoadLevels::Hit& h,SeoulRoads::XY p){
 return approachFraction(h,p)<=1.e-7;
}
inline bool mappedEastJunction(const SeoulRoads::Network& n){
 if(n.links.size()<=430697)return false;
 const auto& north=n.links[429870];const auto& south=n.links[429868];const auto& cut=n.links[430697];
 return north.way==37400162ULL&&south.way==604536613ULL&&cut.way==684691948ULL&&
  north.b==cut.b&&south.a==cut.b&&n.links[429867].a==cut.b&&n.nodes[cut.b].signal==205&&
  std::abs(north.width-6.4)<.01&&std::abs(south.width-13.8)<.01;
}
inline bool connect(SeoulRoads::Network& net,SeoulPilot::Rules& rules,RoadLevels::Map& levels){
 using namespace SeoulPilot;
 using namespace SeoulRoads;
 if(!mappedEastJunction(net)||net.links.size()!=first||net.nodes.size()!=base||rules.properties.size()!=first||
    (!rules.trafficMasks.empty()&&rules.trafficMasks.size()!=first))return false;
 for(int i:{402381,402383,429869,430697}){
  const auto& v=net.links[i];
  if(v.way!=(i<410000?523141749ULL:684691948ULL)||v.flags!=20||v.lanes!=6||
     !rules.accepts(net,i))return false;
 }
 // The original mesh and graph stored the entire Sadang-ro segment
 // under its older parent ID. The seven retained nodes exactly coincide
 // with the newly split 1589503948. Keep every prior turn restriction.
 for(int i:isu){
  const auto& arc=net.links[i];
  if(arc.way!=180126089ULL||arc.lanes!=8||arc.flags!=20||
     rules.properties[i]!=(Major|Unverified)||!net.activeLink(i))return false;
  rules.properties[i]=Major|NoStart;
 }
 // Sadang-ro 27-gil. Ease into the narrow road around the surveyed
 // signal post. Only the right-turn centreline moves. Keep the pole,
 // crossing, kerb and opposite flow at their measured locations.
 const auto& incoming=net.links[84571];const auto& side=net.links[84574];
 if(incoming.way!=171850415ULL||side.way!=419527868ULL||incoming.b!=side.a||
    !rules.turn(net,84571,84574)||std::abs(side.width-5.76)>.01)return false;
 if(!rules.cornerFit.emplace(pairId(84571,84574),std::make_pair(-.78,-.78)).second)return false;
 // On Sadang-ro the centre lane is already clear. Avoid a two-lane
 // swing toward the mapped corner of block -1_10/1371.
 const auto& approach=net.links[74016];const auto& wide=net.links[72695];
 if(approach.way!=481020927ULL||wide.way!=521118062ULL||approach.b!=wide.a||
    approach.lanes!=4||wide.lanes!=6||net.dir(74016).dot(net.dir(72695))<.99||
    !rules.turn(net,74016,72695))return false;
 if(!rules.trafficMasks.empty()&&rules.trafficMasks[72695]!=18)return false;
 rules.mergeGuides.insert(pairId(74016,72695));
 if(!levels.augment(roadData,sizeof(roadData),true))return false;
 if(!net.loadPassages(grades,sizeof(grades),linkData,sizeof(linkData),true))return false;
 if(net.links.size()!=first+count||net.nodes.size()!=base+points)return false;
 rules.properties.resize(first+count,Major|NoStart);
 if(!rules.trafficMasks.empty())rules.trafficMasks.resize(first+count,0);
 // Every new interior node has two exits. At each portal the only
 // additional movement is straight through the correct side of the road.
 int ties=0;
 for(int j=first;j<first+count;j++){
  const auto& e=net.links[j];
  if(e.way!=tunnel||e.lanes!=6||e.flags!=116||!rules.accepts(net,j))return false;
  if(e.a<base){
   int before=e.a==200460?402381:e.a==214861?429869:-1;
   if(before<0||!rules.turn(net,before,j)||net.dir(before).dot(net.dir(j))<.999)return false;
   ++ties;
  }
  if(e.b<base){
   int after=e.b==200460?402383:e.b==214861?430697:-1;
   if(after<0||!rules.turn(net,j,after)||net.dir(j).dot(net.dir(after))<.999)return false;
   ++ties;
  }
 }
 if(ties!=4)return false;
 for(int id:{SeochoSplit::outbound,SeochoSplit::inbound}){
  const auto& v=net.links[id];const int branch=SeochoSplit::arm(id);
  if(v.way!=SeochoSplit::way||v.lanes!=2||v.flags!=8||
     (net.nodes[branch>0?v.a:v.b].p-SeochoSplit::fork).length()>.018||
     (net.nodes[branch>0?v.b:v.a].p-SeochoSplit::join(branch)).length()>.018)return false;
 }
 if(net.links[401969].way!=SeochoSplit::way||net.links[401969].b!=net.links[SeochoSplit::inbound].a)return false;
 net.separateSeocho=true;
 return true;
}
}
