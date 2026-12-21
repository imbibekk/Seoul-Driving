#pragma once
#include "CityRoutes.h"

namespace SeoulRoads {
enum class SectionName{None,Sajik,Geumhwa,Hyeonjeo,Bongwon,Jungang,Sinchon};
enum class Direction{Enter,Leave,Left,Right};
struct Guidance{double s;SectionName section;Direction action;};

// OSM way IDs from Reference/Connections/Source.json. Several adjacent
// directed ways can represent a single facility.
inline SectionName sectionName(uint64_t id){
 switch(id){
  case 1497011739:case 1497011731:case 78594888:case 825346359:return SectionName::Sajik;
  case 204778128:case 99364608:return SectionName::Geumhwa;
  case 99364603:case 825346355:return SectionName::Hyeonjeo;
  case 204778122:case 338082907:case 1504807475:case 1504803469:return SectionName::Bongwon;
  case 141957153:return SectionName::Jungang;
  case 1495371406:return SectionName::Sinchon;
  default:return SectionName::None;
 }
}
// Work with the links the route actually traverses, including on rerouting.
// When there are several forward continuations, the det sign in south-positive
// coordinates determines whether our branch runs to the left or right.
inline std::vector<Guidance> guidance(const Network& graph,const Path& path){
 std::vector<Guidance> hints;
 if(path.track.empty()||std::none_of(path.track.begin(),path.track.end(),[&](const Sample& p){
  return graph.links[p.id].flags&Network::gradedFlag;
 }))return hints;
 int last=path.track.front().id;
 for(auto& sample:path.track){
  int next=sample.id;
  if(last==next)continue;
  const auto& from=graph.links[last];const auto& to=graph.links[next];
  auto before=sectionName(from.way),after=sectionName(to.way);
  double s=sample.s;
  if(before!=after&&before!=SectionName::None)
   hints.push_back({s,before,Direction::Leave});
  XY forward=graph.dir(last),turn=graph.dir(next);
  bool left=false,right=false;
  if(from.b==to.a&&forward.dot(turn)>.84&&std::min(from.width,to.width)>3.)
   graph.outgoing(from.b,[&](int other){
    if(next==other||!graph.movement(last,other))return;
    const auto& candidate=graph.links[other];
    if(candidate.flags&Network::busOnlyFlag||candidate.b==from.a||candidate.width<3.)return;
    XY alternative=graph.dir(other);
    if(forward.dot(alternative)<.6)return;
    double delta=turn.det(alternative);
    left|=delta>.07;right|=delta<-.07;
   });
  if(left!=right)hints.push_back({s,after,left?Direction::Left:Direction::Right});
  else if(before!=after&&after!=SectionName::None)
   hints.push_back({s,after,Direction::Enter});
  last=next;
 }
 return hints;
}
} // namespace SeoulRoads
