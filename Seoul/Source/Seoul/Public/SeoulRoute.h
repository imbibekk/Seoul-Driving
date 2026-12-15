#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <queue>
#include <utility>
#include <vector>

namespace Hongdae {
struct Point{double x=0,y=0;};
inline double Dist(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
class Roads {
 struct Edge{int a,b;double length;bool twoWay;};
 struct Vertex{Point p;std::vector<std::pair<int,double>> next;};
 std::vector<Vertex> Nodes;
 std::vector<Edge> Segments;
 std::map<std::pair<int,int>,int> Lookup;
 int Add(Point p){
  const auto key=std::make_pair(int(std::round(p.x*100)),int(std::round(p.y*100)));
  auto ins=Lookup.emplace(key,int(Nodes.size()));
  if(ins.second)Nodes.push_back({p,{}});
  return ins.first->second;
 }
 struct Contact{int index;double t;Point p;};
 Contact Closest(Point p)const{
  Contact result{};double best=1.e20;
  for(int i=0;i<int(Segments.size());i++){
   const auto& e=Segments[i];auto a=Nodes[e.a].p,b=Nodes[e.b].p;
   double t=std::clamp(((p.x-a.x)*(b.x-a.x)+(p.y-a.y)*(b.y-a.y))/(e.length*e.length),0.,1.);
   Point q{a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)};
   const double dist=Dist(q,p);
   if(dist<best){result={i,t,q};best=dist;}
  }return result;
 }
public:
 void Connect(Point a,Point b,bool both){
  double d=Dist(a,b);if(d<.05)return;
  int u=Add(a),v=Add(b);
  Nodes[u].next.emplace_back(v,d);if(both)Nodes[v].next.emplace_back(u,d);
  Segments.push_back({u,v,d,both});
 }
 std::vector<Point> Route(Point from,Point to)const{
  if(Segments.empty())return {};
  const Contact s=Closest(from),t=Closest(to);
  const Edge first=Segments[s.index],last=Segments[t.index];
  if(s.index==t.index&&(s.t<=t.t||first.twoWay))return {s.p,t.p};
  using Step=std::pair<double,int>;
  std::priority_queue<Step,std::vector<Step>,std::greater<Step>> queue;
  std::vector<double> length(Nodes.size(),1.e20);
  std::vector<int> prev(Nodes.size(),-1);
  auto relax=[&](int v,double d,int parent){
   if(d<length[v]){length[v]=d;prev[v]=parent;queue.emplace(d,v);}
  };
  relax(first.b,(1-s.t)*first.length,-1);if(first.twoWay)relax(first.a,s.t*first.length,-1);
  int end=-1;double best=1.e20;
  while(!queue.empty()){
   auto [cost,id]=queue.top();queue.pop();if(cost>length[id])continue;
   if(cost>=best)break;
   double tail=id==last.a?t.t*last.length:id==last.b&&last.twoWay?(1.-t.t)*last.length:1.e20;
   if(cost+tail<best){end=id;best=cost+tail;}
   for(const auto& [v,d]:Nodes[id].next)relax(v,cost+d,id);
  }
  if(end<0)return {};
  std::vector<Point> path{t.p};
  for(int i=end;i!=-1;i=prev[i])path.push_back(Nodes[i].p);
  path.push_back(s.p);std::reverse(path.begin(),path.end());return path;
 }
};
}
