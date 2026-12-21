// Supplemental links that start or finish on a previously restored road.
#pragma once
#include "MetroSlipsData.inl"
#include "MetroOlympicData.inl"
namespace SeoulOlympic {
inline const Fit* approach(int x,int y,int mesh,int leg){
 if(x!=-3||y!=6)return nullptr;
 if(mesh==71&&leg>0&&leg<=11)return &lanes[leg-1];
 if(mesh==166&&leg==1)return &lanes[11];
 return nullptr;
}
inline bool attach(SeoulRoads::Network& net){
 if(!net.throughOffsets.empty())return false;
 for(const auto& m:lanes){
  if(m.id<126429||m.id>126441||int(net.links.size())<=m.id)return false;
  const auto& r=net.links[m.id];
  if(r.way!=(m.mesh==71?525856592ULL:1384129338ULL)||r.lanes!=2||
     r.flags!=28||std::abs(r.width-6.4)>.015||net.profileFor(m.id)||
     (net.nodes[r.a].p-SeoulRoads::XY{m.ax,m.ay}).length()>.02||
     (net.nodes[r.b].p-SeoulRoads::XY{m.bx,m.by}).length()>.02)return false;
 }
 net.throughStart=126429;
 net.throughOffsets.resize(13);
 for(const auto& m:lanes){
  auto& r=net.links[m.id];
  r.width=3.2*m.count;r.lanes=m.count;
  net.throughOffsets[m.id-net.throughStart]={m.start,m.end};
 }
 return true;
}
}
#include "MetroRampClasses.inl"
namespace SeoulSlips {
inline const Mesh* surface(int x,int y,int i){
 // Ordered by tile then source road. Skip the vast majority of tiles.
 if(x<surfaces[0].tx||x>13||y<0||y>10)return nullptr;
 for(const auto& q:surfaces){
  if(q.tx>x)break;
  if(q.tx==x&&q.ty==y&&q.mesh==i)return &q;
 }
 return nullptr;
}
inline bool connect(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 using namespace SeoulPilot;
 if(net.nodes.size()!=base||net.links.size()!=first||rules.properties.size()!=first||
    (!rules.trafficMasks.empty()&&rules.trafficMasks.size()!=first))return false;
 if(!net.loadFeeders(linkData,sizeof(linkData))||net.links.size()!=first+count||
    net.nodes.size()!=base+points)return false;
 rules.properties.resize(first+count,NoStart);
 if(!rules.trafficMasks.empty())rules.trafficMasks.resize(first+count,0);
 bool used[count]={};
 for(const auto& run:moves){
  for(int i=0;i<run.length;i++){
   int id=run.links[i];
   if(!rules.accepts(net,id))return false;
   if(i>0&&!rules.turn(net,run.links[i-1],id))return false;
   if(i>0&&i<run.length-1){
    if(id<first||id>=first+count)return false;
    auto& a=net.links[id];
    if(a.flags!=24||std::abs(a.lanes*3.2-a.width)>.01||a.lanes>2)return false;
    bool match=false;
    for(const auto& q:surfaces)if(a.way==q.way&&a.lanes==q.lanes)match=true;
    if(!match)return false;
    used[id-first]=true;
   }
  }
 }
 for(bool ok:used)if(!ok)return false;
 return registerProfiles(net);
}
// The dedicated turn lanes have no opposing traffic. Treat the two
// existing approach sections and the continuation as one movement.
// Retain the mapped speed and curvature constraints on every edge.
inline bool apply(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 if(!connect(net,rules)||!SeoulOlympic::attach(net))return false;
 rules.motorApproach.assign(net.links.size(),0);
 for(int id=0;id<int(net.links.size());++id){
  const auto& a=net.links[id];
  if(!(a.flags&8)||a.width<3.149||a.width>=6.5||a.lanes>2||a.speed*3.6<34.99)continue;
  if((rules.properties[id]&SeoulPilot::Local)||!rules.accepts(net,id))continue;
  for(uint64_t way:dedicated){
   if(a.way==way){rules.motorApproach[id]=1;break;}
  }
 }
 return true;
}
}
