// No extra exits to the adjacent motorway or the opposing carriageway.
// The two slip roads meet each other before they meet Olympic-daero.
#pragma once
#include "MetroNodeulData.inl"
namespace SeoulNodeul {
inline bool connect(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 using namespace SeoulPilot;
 if(net.nodes.size()!=base||net.links.size()!=first||rules.properties.size()!=first||
    (!rules.trafficMasks.empty()&&rules.trafficMasks.size()!=first))return false;
 for(int id:{125990,125991,126124,125994,126435,126436})if(!rules.accepts(net,id))return false;
 if(net.links[126124].way!=359930763||net.links[125990].way!=282907472||
    net.links[126436].way!=525856592||net.links[126435].way!=525856592)return false;
 if(!net.loadFeeders(linkData,sizeof(linkData))||net.nodes.size()!=base+points||
    net.links.size()!=first+count)return false;
 rules.properties.resize(first+count,NoStart);
 if(!rules.trafficMasks.empty())rules.trafficMasks.resize(first+count,0);
 auto arm=[&](const auto& run,int in,int out,uint64_t way){
  int previous=in;
  for(int id:run){
   if(id<first||id>=first+count||!rules.accepts(net,id))return false;
   const auto& a=net.links[id];
   if(a.way!=way||a.flags!=24||std::abs(a.width-3.2)>.01||a.lanes!=1||
      std::abs(a.speed*3.6-40.)>.01||!rules.turn(net,previous,id))return false;
   previous=id;
  }
  return rules.turn(net,previous,out);
 };
 return net.links[slip[0]].a==merge&&arm(fromWest,126124,slip[0],359930763)&&
        arm(fromEast,125990,slip[0],282907473)&&arm(slip,fromWest[1],126436,359930758)&&
        rules.turn(net,125990,125991)&&rules.turn(net,126124,125994)&&rules.turn(net,126435,126436);
}
}
