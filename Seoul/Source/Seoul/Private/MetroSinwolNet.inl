// Optional supplement for the two passenger-car bores and the two ramps.
// Existing edge numbers are shared with the bus, speed and signal tables.
#pragma once
#include "MetroSinwolData.inl"
namespace SeoulSinwol {
inline bool motorway(uint64_t way){return way==862460944ULL||way==862460945ULL;}
inline bool branch(uint64_t way){return way==931083420ULL||way==931083419ULL;}
inline bool olympic(uint64_t way){return way==862460946ULL||way==862460947ULL;}
inline bool underground(uint64_t way){return motorway(way)||branch(way)||olympic(way);}
inline bool approach(uint64_t way){
 return way==931083421ULL||way==931083422ULL||way==1413206563ULL||way==1413206564ULL||
        way==931082548ULL||way==931082549ULL||way==931082550ULL;
}
inline bool connect(SeoulRoads::Network& net,SeoulPilot::Rules& rules,RoadLevels::Map& levels){
 using namespace SeoulPilot;
 if(net.links.size()!=first||net.nodes.size()!=base||rules.properties.size()!=first||
    (!rules.trafficMasks.empty()&&rules.trafficMasks.size()!=first))return false;
 // A regenerated grade can move only the known unshared ramp vertices.
 for(const auto& t:ties){
  const auto& e=net.links[t.edge];
  if(e.a!=t.from||e.b!=t.to||e.way!=t.way||net.nodes[t.from].signal>=0||
     std::abs(net.nodes[t.from].z-t.original)>.024||!rules.accepts(net,t.edge))return false;
 }
 if(!levels.augment(roadData,sizeof(roadData),true))return false;
 for(uint64_t w:{931083422ULL,1413206563ULL,931082549ULL})
  if(!levels.gradeApproach(net,w))return false;
 for(const auto& t:ties){
  if(std::abs(net.nodes[t.from].z-t.z)>.024)return false;
  net.links[t.edge].speed=t.limit/3.6;
 }
 if(!net.loadFeeders(linkData,sizeof(linkData)))return false;
 if(net.nodes.size()!=base+points||net.links.size()!=first+count)return false;
 rules.properties.resize(first+count,Major|NoStart);
 if(!rules.trafficMasks.empty())rules.trafficMasks.resize(first+count,0);
 // The feeder archive uses a common 20 m/s ceiling for older projects.
 // Only these two two-lane covered ways have an 80 km/h motorway posting.
 for(int j=first;j<first+count;++j){
  auto& e=net.links[j];
  if(!rules.accepts(net,j)||!(e.flags&SeoulRoads::Network::gradedFlag))return false;
  const bool tunnel=e.flags&SeoulRoads::Network::coveredFlag;
  if(tunnel!=underground(e.way)||(!tunnel&&!approach(e.way)))return false;
  if(motorway(e.way)){
   if(e.lanes!=2||std::abs(e.width-6.5)>.001||std::abs(e.speed-20.)>.001)return false;
   e.speed=80./3.6;
  }
 }
 // The three entrances must connect to the named road, never a nearby
 // track. The two underground chambers are the only nontrivial junctions.
 constexpr int from[]={40701,192046,224016},to[]={688439,688436,686855};
 constexpr uint64_t before[]={975874959ULL,97523839ULL,525738552ULL};
 constexpr uint64_t initial[]={931083421ULL,1413206564ULL,931082550ULL};
 for(int i=0;i<3;i++){
  if(net.links[from[i]].way!=before[i]||net.links[first+i].way!=initial[i]||
     !rules.accepts(net,from[i])||!rules.turn(net,from[i],first+i)||
     net.dir(from[i]).dot(net.dir(first+i))<.86)return false;
 }
 int arrivals=0,departures=0;int tails[3]={};
 for(int k=first;k<first+count;k++){
  const auto& e=net.links[k];
  if(e.b==mergeNode)arrivals++;
  if(e.a==forkNode)departures++;
  if(e.b<base){
   int i=0;while(i<3&&e.b!=net.links[to[i]].a)++i;
   if(i==3||++tails[i]!=1||!rules.turn(net,k,to[i])||net.dir(k).dot(net.dir(to[i]))<.94)return false;
  }
 }
 return arrivals==2&&departures==2&&tails[0]==1&&tails[1]==1&&tails[2]==1;
}
}

