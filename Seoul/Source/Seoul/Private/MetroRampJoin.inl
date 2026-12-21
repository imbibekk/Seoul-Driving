// The deck and the vehicles reference the same surveyed pair of roads.
// All offsets below are model stations measured along the rendered mesh.
// Never use proximity alone to open a barrier on a grade-separated road.
#pragma once
namespace SeoulDeckJoin {
struct Edge {
 int x,y,mesh,flags,n;
 double width,ax,ay,bx,by;
 double leftFrom,leftTo,rightFrom,rightTo;
 bool ramp()const{return flags==10;}
 bool contains(double side,double s)const{
  const double lo=side<0.?leftFrom:rightFrom,hi=side<0.?leftTo:rightTo;
  return hi>lo&&s>=lo&&s<hi;
 }
};
struct Lift {
 int x,y,mesh,j,node;
 double px,py,before,after;
};
#include "MetroRampData.inl"
inline const Edge* find(int x,int y,int row){
 for(const auto& edge:boundaries)if(edge.x==x&&edge.y==y&&edge.mesh==row)return &edge;
 return nullptr;
}
inline bool prepare(SeoulRoads::Network& graph){
 for(const auto& v:heights){
  if(v.node<0||size_t(v.node)>=graph.nodes.size())return false;
  const auto& node=graph.nodes[v.node];
  if(std::abs(node.p.x-v.px)>.012||std::abs(node.p.y-v.py)>.012||
     std::abs(node.z-v.before)>.012||node.signal>=0||std::abs(v.after-v.before)>1.25)return false;
 }
 for(const auto& v:heights)graph.nodes[v.node].z=v.after;
 return true;
}
inline bool elevatedPoint(const Edge& road,int j,double x,double y,double& z){
 if(j+1==road.n&&(std::abs(x-road.bx)>.012||std::abs(y-road.by)>.012))return false;
 if(!road.ramp())return true;
 for(const auto& v:heights)if(v.x==road.x&&v.y==road.y&&v.mesh==road.mesh&&v.j==j){
  if(std::abs(v.px-x)>.012||std::abs(v.py-y)>.012||std::abs(v.before-z)>.012)return false;
  z=v.after;return true;
 }
 return true;
}
// Clip the concrete, metal and guide line at exactly the same station.
// x and y are local segment distances. base is the distance to its start.
template<class Draw>
inline void solid(const Edge* e,double side,double base,double x,double y,Draw draw){
 if(!e){draw(x,y);return;}
 double low=(side<0.?e->leftFrom:e->rightFrom)-base;
 double high=(side<0.?e->leftTo:e->rightTo)-base;
 if(high<=low||low>=y||high<=x){draw(x,y);return;}
 if(low-x>.0001)draw(x,low);
 if(y-high>.0001)draw(high,y);
}
}

