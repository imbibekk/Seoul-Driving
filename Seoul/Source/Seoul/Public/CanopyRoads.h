#pragma once
#include "CityRoutes.h"
#include <iterator>

// Seoul Express Bus Terminal. The OSM roof and the adjoining parking area
// share level 1. Give their aisles the same plane and retain the only
// street-level connection at the foot of the mapped ramp. These heights
// are estimates. Access, directions, speed and link identity stay intact.
namespace SeoulRoads::Terminal {
struct Tie {int index; XY p; double original,height;};
struct Span {int index,a,b,flags;uint64_t way;};
struct Mesh {int road,segment;uint64_t way;XY a,b;int from,to;};
struct Base {int block,kind;XY ring[4];};
#include "TerminalDeck.inl"

inline bool elevate(Network& net){
 if(net.nodes.size()<=size_t(ties[std::size(ties)-1].index)||
    net.links.size()<=size_t(spans[std::size(spans)-1].index))return false;
 std::unordered_map<int,double> height;
 for(const auto& tie:ties){
  const auto& node=net.nodes[tie.index];
  if(node.signal>=0||(node.p-tie.p).size2()>.0001||std::abs(node.z-tie.original)>.0001||
     !height.emplace(tie.index,tie.height).second)return false;
 }
 for(const auto& line:spans){
  const auto& e=net.links[line.index];
  if(e.a!=line.a||e.b!=line.b||e.way!=line.way||e.flags!=line.flags||e.lanes!=1||
     std::abs(e.width-3.84)>.003||!height.count(e.a)||!height.count(e.b)||
     std::abs(height[e.a]-height[e.b])>e.len*.09)return false;
 }
 unsigned marked=0;
 for(int k=0;k<int(net.links.size());++k){
  const auto& e=net.links[k];
  auto raised=[&](int i){return i!=213628&&i>=ties[0].index&&
                  i<=ties[std::size(ties)-1].index&&height.count(i);};
  if(!raised(e.a)&&!raised(e.b))continue;
  if(marked>=std::size(spans)||spans[marked].index!=k)return false;
  ++marked;
 }
 if(marked!=std::size(spans)||std::size(meshes)*2!=marked)return false;
 // The renderer samples the bridge more often than the OSM source.
 // Require one mesh section for each pair of opposite driving arcs.
 for(const auto& line:spans){
  int matches=0;
  for(const auto& m:meshes){
   if(line.way!=m.way)continue;
   if(!((m.from==line.a&&m.to==line.b)||(m.from==line.b&&m.to==line.a)))continue;
   if((net.nodes[m.from].p-m.a).size2()>.0001||(net.nodes[m.to].p-m.b).size2()>.0001)return false;
   ++matches;
  }
  if(matches!=1)return false;
 }
 for(const auto& tie:ties)net.nodes[tie.index].z=tie.height;
 for(const auto& line:spans)net.links[line.index].flags|=2;
 return true;
}
inline bool rampFoot(XY a,XY b){
 // Use the same first subspan for the driving profile and the pavement.
 // Other bridge landings retain their general terrain blend.
 if(a.x<2783.2||a.x>2783.3||a.y<7630.4||a.y>7630.5)return false;
 for(const auto& m:meshes)
  if(m.way==715692653ULL&&m.from==213628&&(a-m.a).size2()<.0004&&(b-m.b).size2()<.0004)return true;
 return false;
}
inline constexpr uint64_t Mismatch=~uint64_t(0);
inline uint64_t heightAt(int road,int segment,XY a,XY b,double& from,double& to){
 for(const auto& m:meshes)if(m.road==road&&m.segment==segment){
  if(!((a-m.a).size2()<=.0004&&(b-m.b).size2()<=.0004))return Mismatch;
  bool start=false,finish=false;
  for(const auto& v:ties){
   if(v.index==m.from){from=v.height;start=true;}
   if(v.index==m.to){to=v.height;finish=true;}
  }
  return start&&finish?m.way:Mismatch;
 }
 return 0;
}
}

