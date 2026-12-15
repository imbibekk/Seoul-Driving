#pragma once
#include "CityRoutes.h"

namespace SeoulDetour {
using SeoulRoads::XY;
using SeoulRoads::Path;
// Search only around a blocked interval. All candidate edges are tested at
// walking width, including the chords used to simplify the result.
template<class Obstacle> bool around(const Path& original,double a,double b,Obstacle occupied,std::vector<XY>& result){
 const XY begin=original.at(a).p,last=original.at(b).p;
 const double pitch=.205;
 auto open=[&](XY u,XY v){
  int n=std::max(1,int(std::ceil((v-u).length()/.082)));
  for(int i=n;i>0;--i)if(occupied(u+(v-u)*(double(i)/n)))return false;
  return true;
 };
 if(occupied(begin)||occupied(last))return false;
 if(open(begin,last)){result.push_back(last);return true;}
 XY lo=begin,hi=begin;
 auto span=[&](XY q){lo.x=std::min(lo.x,q.x);lo.y=std::min(lo.y,q.y);hi.x=std::max(hi.x,q.x);hi.y=std::max(hi.y,q.y);};
 for(auto v:original.track)if(v.s>a&&v.s<b)span(v.p);
 span(last);
 int x0=int(std::ceil((begin.x-lo.x+4.8)/pitch)),y0=int(std::ceil((begin.y-lo.y+4.8)/pitch));
 int w=x0+int(std::ceil((hi.x-begin.x+4.8)/pitch))+1,h=y0+int(std::ceil((hi.y-begin.y+4.8)/pitch))+1;
 if(w*h>200000)return false;
 int seed=y0*w+x0,done=-1;
 std::vector<int> parent(w*h,-1);std::vector<double> cost(w*h,1.e10);
 auto point=[&](int i){return begin+XY{pitch*(i%w-x0),pitch*(i/w-y0)};};
 using Event=std::pair<double,int>;
 std::priority_queue<Event,std::vector<Event>,std::greater<Event>> queue;
 cost[seed]=0;queue.emplace((last-begin).length(),seed);
 while(!queue.empty()){
  auto [estimate,id]=queue.top();queue.pop();
  XY q=point(id);double gap=(q-last).length();
  if(estimate>cost[id]+gap+.0001)continue;
  if(gap<.37&&open(q,last)){done=id;break;}
  for(int k=-1;k<=1;k++)for(int j=-1;j<=1;j++){
   int x=id%w+j,y=id/w+k;
   if(x<0||x>=w||y<0||y>=h||(!k&&!j))continue;
   int next=x+w*y;
   XY u=point(next);
   double len=(u-q).length();
   if(cost[id]+len>=cost[next]-.00001)continue;
   double deviation=original.nearest(u,a,b).score;
   if(deviation>21.)continue;
   double value=cost[id]+len*(1.+.24*deviation);
   if(value>=cost[next]-.00001||!open(q,u))continue;
   cost[next]=value;parent[next]=id;
   queue.emplace(value+(u-last).length(),next);
  }
 }
 if(done<0)return false;
 std::vector<XY> out{last};
 for(int i=done;i!=seed;i=parent[i])out.push_back(point(i));
 XY p=begin;
 for(int j=int(out.size())-1;j>=0;){
  int k=0;
  while(k<j&&!open(p,out[k]))++k;
  p=out[k];result.push_back(p);j=k-1;
 }
 return true;
}
template<class Obstacle> int fit(const Path& original,Path& output,Obstacle occupied){
 std::vector<std::pair<double,double>> spans;
 double len=original.length();
 int n=int(std::ceil(len/.094));
 for(int j=0;j<=n;j++){
  double s=len*j/n;
  if(!occupied(original.at(s).p))continue;
  double left=std::max(0.,s-1.51),right=std::min(len,s+1.51);
  if(!spans.empty()&&spans.back().second+.31>=left)spans.back().second=right;
  else spans.emplace_back(left,right);
 }
 if(spans.empty()){output=original;return 0;}
 Path patched;
 auto add=[&](XY p){patched.add(p,original.at(original.nearest(p).s).z,0);};
 add(original.at(0).p);
 double previous=0;
 for(auto [a,b]:spans){
  for(auto& v:original.track)if(v.s>previous&&v.s<a)add(v.p);
  add(original.at(a).p);
  std::vector<XY> local;
  if(!around(original,a,b,occupied,local))return -1;
  for(auto p:local)add(p);
  previous=b;
 }
 for(auto& v:original.track)if(v.s>previous)add(v.p);
 if(patched.length()>len*1.25+2.)return -1;
 output=std::move(patched);return int(spans.size());
}
}
