// Jong-ro at Donhwamun-ro. See Grounding/Jongno.csv. OSM counts
// four lanes on these ways. Account for the protected median platform
// and the red cycle track before assigning general traffic to them.
#pragma once
namespace SeoulLocalRoads {
inline uint64_t road(int tx,int ty,int mesh,int count){
 if(ty==0){
  if(tx==0&&mesh==196&&count==5)return 517641017;
  if(tx==1){
   if(mesh==242&&count==12)return 517641011;
   if(mesh==243&&count==10)return 517641017;
   if(mesh==62&&count==8)return 220027347;
   if(mesh==544&&count==7)return 1533106754;
  }
 }
 return 0;
}
inline int countLanes(uint64_t way,double x){
 if((way==517641017||way==517641011)&&x>1194.07&&x<1479.42)return 4;
 return 3;
}
inline double span(int n){return n==4?12.:9.6;}
inline bool apply(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 // The turn off Gwancheon-ro meets the narrow two-way street at
 // an acute angle. Tuck the exit back into the right-hand lane.
 if(net.links.size()<=197279||net.links[197279].way!=489813613||
    net.links[196101].way!=168226828||net.links[197279].b!=net.links[196101].a||
    !rules.cornerFit.emplace(SeoulPilot::pairId(197279,196101),std::make_pair(-.1,.82)).second)return false;
 int changes=0;
 for(auto& q:net.links){
  if(!SeoulRoads::Network::jongro(q.way))continue;
  // ARS 01015 already has a measured taper and a separate bus bay.
  if(q.way==1533106754&&q.a==193572&&q.b==193573)continue;
  if(q.flags!=28||q.lanes!=2||std::abs(q.width-6.4)>.01)return false;
  q.lanes=countLanes(q.way,(net.nodes[q.a].p.x+net.nodes[q.b].p.x)*.5);
  q.width=span(q.lanes);changes++;
 }
 return changes==36;
}
}
