#pragma once
#include "CityRoutes.h"
#include <algorithm>
#include <cmath>

// Refit a single approach to a constrained corner, in metres. This is
// only used after a collision forecast. It never edits the road graph,
// buildings, permitted movements, stop marks, or crossing priorities.
namespace SeoulBend {
using namespace SeoulRoads;
// The flags refer to traffic variants 1 through 6 in the local game.
// A failed lane fit changes only the random trip generator. There is no
// change to OSM access, turn law, navigation or destination availability.
struct Profile {
 int entry,exit;
 uint64_t inWay,outWay;
 unsigned inspect,avoid;
};
#include "StreetBendData.inl"
inline const Profile* profile(const Network& net,int a,int b){
 if(a<0||b<0||size_t(a)>=net.links.size()||size_t(b)>=net.links.size())return nullptr;
 const auto* last=reviewed+sizeof(reviewed)/sizeof(*reviewed);
 const auto* row=std::lower_bound(reviewed,last,std::pair{a,b},
  [](const Profile& p,const auto& ids){return std::pair{p.entry,p.exit}<ids;});
 if(row==last||row->entry!=a||row->exit!=b||row->inWay!=net.links[a].way||row->outWay!=net.links[b].way)return nullptr;
 return row;
}
inline unsigned bit(unsigned variant){return variant>=1&&variant<=6?1u<<(variant-1):0u;}
inline bool permits(const Network& net,int a,int b,unsigned variant){
 if(const auto* hazard=profile(net,a,b))return !(hazard->avoid&bit(variant));
 return true;
}
struct Bend {
 int entry=-1,exit=-1;
 double centre=0.,distance=0.;
 XY lateral{};
 size_t first=0,last=0;
};
inline bool surface(const Link& link){
 // Include the two Jongno approaches whose extra width is reserved
 // for the median bus lane. Retain all their previous turn checks.
 return link.width>=4.65&&(link.width<=11.9||Network::jongro(link.way))&&
  !(link.flags&(2|Network::gradedFlag|Network::busOnlyFlag|Network::coveredFlag));
}
inline Bend corner(const Network& net,const Path& path,double s){
 if(s<12.||path.length()-s<12.)return {};
 // Use the projected street node rather than a sample label. Labels
 // can change a few metres before the steering reaches its midpoint.
 const auto& track=path.track;
 for(size_t i=std::max<size_t>(1,path.upper(s-6.));i<track.size()&&track[i].s<s+6.;i++){
  int a=track[i-1].id,b=track[i].id;
  if(a==b||a<0||b<0)continue;
  const auto& entering=net.links[a];const auto& leaving=net.links[b];
  if(entering.b!=leaving.a||!surface(entering)||!surface(leaving))continue;
  auto u=net.dir(a),v=net.dir(b);
  if(u.det(v)<.61||u.dot(v)<-.49)continue;
  auto hit=path.nearest(net.nodes[entering.b].p,s-6.,s+6.);
  if(hit.score>88.36||std::abs(hit.s-s)>5.1||hit.s<12.||path.length()-hit.s<12.)continue;
  // Never carry a lateral move through a second junction.
  auto begin=path.upper(hit.s-10.8)-1,end=path.upper(hit.s+10.8);
  if(end>=track.size()||end<=begin+6)continue;
  bool single=true;
  for(size_t j=begin;j<=end;j++)if(track[j].id!=a&&track[j].id!=b){single=false;break;}
  if(single)return {a,b,hit.s,0.,(u+v).unit().right(),begin,end};
 }
 return {};
}
inline bool supported(const Network& net,const Bend& bend,XY p,XY axis){
 for(int id:{bend.entry,bend.exit}){
  const auto& link=net.links[id];auto u=net.dir(id);
  if(u.dot(axis)<.44)continue;
  XY delta=p-net.nodes[link.a].p;
  double along=u.dot(delta),side=u.det(delta);
  const double edge=link.width*.5-1.;
  if(along>=-.56&&along<=link.len+.56&&side<=edge&&
     side>=((link.flags&8)?-edge:.36))return true;
 }
 return false;
}
// Keep every original sample and interpolate each control point by
// distance along the same segment. Keep the active car on the untouched
// prefix. The proposal is committed only after a dense body sweep.
template<class Test>inline bool fit(const Network& net,Path& path,Bend& turn,double driven,Test freeAt){
 if(turn.entry<0||turn.first>=turn.last||turn.last>=path.track.size()||
    path.track[turn.first].s<driven+2.)return false;
 const auto& src=path.track;
 const double lo=src[turn.first].s,hi=src[turn.last].s;
 Path arc;arc.track.reserve(turn.last-turn.first+1);
 // First try a symmetric line. A kerb at just one corner can demand
 // more room on one approach, so also try gentle, biased arcs.
 for(double bias:{0.,-.34,.34,-.62,.62})for(double amount:{.24,.42,.61,.82,1.04,1.31,1.55,1.83}){
  const auto direction=(turn.lateral+turn.lateral.right()*bias).unit();
  arc.track.clear();
  bool legal=true;
  for(size_t j=turn.first;j<=turn.last;j++){
   const auto& old=src[j];
   double span=old.s<turn.centre?turn.centre-lo:hi-turn.centre;
   double t=std::clamp((std::abs(old.s-turn.centre)-2.)/(span-2.),0.,1.);
   auto p=old.p-direction*(amount*(1.-t*t*(3.-2.*t)));
   if(j>turn.first){
    auto delta=p-arc.track.back().p;
    if(delta.dot(old.p-src[j-1].p)<.69*(old.p-src[j-1].p).size2()){legal=false;break;}
   }
   arc.add(p,old.z,old.id);
  }
  if(!legal||arc.track.size()!=turn.last-turn.first+1)continue;
  for(double d=.045;d<arc.length();d+=.115){
   auto probe=arc.at(d);
   auto front=d+1.65>arc.length()?path.at(hi+d+1.65-arc.length()):arc.at(d+1.65);
   auto back=d<1.65?path.at(lo+d-1.65):arc.at(d-1.65);
   auto bearing=(front.p-back.p).unit();
   if(!supported(net,turn,probe.p,bearing)||!freeAt(probe,bearing)){legal=false;break;}
  }
  if(!legal)continue;
  const double shift=lo+arc.length()-hi;
  auto map=[&](double s){
   if(s<=lo)return s;
   if(s>=hi)return s+shift;
   const size_t k=path.upper(s),offset=k-turn.first;
   const double progress=(s-src[k-1].s)/(src[k].s-src[k-1].s);
   return lo+arc.track[offset-1].s+(arc.track[offset].s-arc.track[offset-1].s)*progress;
  };
  for(auto& stop:path.stops)stop.s=map(stop.s);
  for(auto& cue:path.cues)cue.s=map(cue.s);
  for(size_t i=turn.first;i<=turn.last;i++){
   auto& sample=path.track[i];sample=arc.track[i-turn.first];sample.s+=lo;
  }
  for(size_t i=turn.last+1;i<path.track.size();i++)path.track[i].s+=shift;
  turn.distance=amount;
  return true;
 }
 return false;
}
}
