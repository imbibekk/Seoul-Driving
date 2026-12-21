#pragma once
#include <algorithm>
#include <array>
#include <vector>

namespace SeoulSchedule {
constexpr int daySeconds=24*3600, transferSeconds=180, reboardSeconds=60;
struct Segment {
 int from,to,arc,depart,arrive,train;
};
struct Step {
 int arc,depart,arrive,train;
};
struct Footway {
 int next,arc;
};
// Connection scan for local trains. Arriving in time to change trains and
// being able to stay on the same train are separate states at a platform.
struct Schedule {
 std::array<std::vector<Segment>,3> service;
 std::array<unsigned char,367> calendar{};
 std::vector<std::vector<Footway>> links;
 int trainCount=0;
 bool prepare(){
  if(trainCount<=0||links.empty())return false;
  for(auto pat:calendar)if(pat>2)return false;
  for(auto& records:service){
   if(records.empty())return false;
   std::sort(records.begin(),records.end(),[](const Segment& a,const Segment& b){
    if(a.depart!=b.depart)return a.depart<b.depart;
    if(a.arrive!=b.arrive)return a.arrive<b.arrive;
    if(a.arc!=b.arc)return a.arc<b.arc;
    return a.train<b.train;
   });
   // This cut never overlaps the following service day. Changing producer
   // format or adding an overnight line must revisit the merge order.
   for(const auto& v:records){
    if(v.depart<4*3600||v.arrive>=28*3600||v.arrive<=v.depart||v.train<0||v.train>=trainCount||
       v.from<0||v.to<0||v.from>=int(links.size())||v.to>=int(links.size())||v.from==v.to)return false;
   }
  }
  for(auto& group:links)for(auto l:group)if(l.next<0||l.next>=int(links.size()))return false;
  return true;
 }
 std::vector<Step> journey(int from,int to,int day,int second)const{
  const int n=int(links.size()),inf=daySeconds*4;
  if(from<0||to<0||from>=n||to>=n||from==to||day<0||day>=365||second<0||second>=daySeconds)return {};
  struct State {int time,index;};
  struct Node {Step step;int previous;};
  std::vector<State> best(n,{inf,-1}),ready=best;
  std::vector<Node> trace;
  trace.reserve(4096);
  std::vector<int> pending;
  // Walking is an estimate. A transfer includes the allowance to board.
  auto arrive=[&](int at,int time,int index,int buffer){
   if(ready[at].time>time+buffer)ready[at]={time+buffer,index};
   if(best[at].time<=time)return;
   best[at]={time,index};pending.push_back(at);
   while(!pending.empty()){
    int u=pending.back();pending.pop_back();
    auto start=best[u];int end=start.time+transferSeconds;
    for(auto walk:links[u]){
     int v=walk.next;
     if(ready[v].time<=end&&best[v].time<=end)continue;
     int k=int(trace.size());
     trace.push_back({{walk.arc,start.time,end,-1},start.index});
     if(ready[v].time>end)ready[v]={end,k};
     if(best[v].time>end){best[v]={end,k};pending.push_back(v);}
    }
   }
  };
  arrive(from,second,-1,0);
  struct Seat {int stop,index;};
  std::vector<Seat> aboard(trainCount);
  for(int offset=second<4*3600?-1:0;offset<=1;offset++){
   int base=offset*daySeconds;
   const auto& records=service[calendar[day+1+offset]];
   if(records.front().depart+base>=best[to].time)break;
   std::fill(aboard.begin(),aboard.end(),Seat{-1,-1});
   auto start=std::lower_bound(records.begin(),records.end(),second-base,[](const Segment& v,int t){return v.depart<t;});
   for(auto it=start;it!=records.end();++it){
    const Segment& c=*it;
    int leave=c.depart+base,end=c.arrive+base;
    if(leave>=best[to].time)break;
    auto& seat=aboard[c.train];
    bool stay=seat.index>=0&&seat.stop==c.from&&trace[seat.index].step.arrive<=leave;
    if(!stay&&ready[c.from].time>leave){seat={-1,-1};continue;}
    int previous=stay?seat.index:ready[c.from].index;
    int index=int(trace.size());
    trace.push_back({{c.arc,leave,end,c.train},previous});
    seat={c.to,index};
    arrive(c.to,end,index,reboardSeconds);
   }
  }
  std::vector<Step> steps;
  for(int k=best[to].index;k>=0;k=trace[k].previous)steps.push_back(trace[k].step);
  std::reverse(steps.begin(),steps.end());
  return steps;
 }
};
}
