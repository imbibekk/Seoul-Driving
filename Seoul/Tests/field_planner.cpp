// Compare the offline Mac planner with the same schedule code as the game.
// Standard input contains the actual decoded game timetable, service arcs and queries.
#include "../Source/Seoul/Public/MetroSchedule.h"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <utility>

int main() {
 using namespace SeoulSchedule;
 static_assert(sizeof(int)==4);
 auto read=[](){
  int32_t n;
  std::cin.read(reinterpret_cast<char*>(&n),sizeof(n));
  assert(std::cin);
  return int(n);
 };
 Schedule table;
 table.links.resize(read());
 int arcCount=read();
 std::vector<std::pair<int,int>> route;
 for(int i=0;i<arcCount;i++){
  int from=read(),to=read(),metres=read();
  route.emplace_back(from,to);
  if(!metres)table.links.at(from).push_back({to,i});
 }
 assert(read()==0x53434831);
 int trains=read();
 table.trainCount=read();
 for(auto& value:table.calendar){char byte;std::cin.get(byte);value=static_cast<unsigned char>(byte);}
 for(int arc=0;arc<trains;arc++){
  for(auto& day:table.service){
   int count=read();
   for(int i=0;i<count;i++){
    int depart=read(),arrive=read(),train=read();
    day.push_back({route.at(arc).first,route.at(arc).second,arc,depart,arrive,train});
   }
  }
 }
 assert(table.prepare());
 int count=read();
 for(int i=0;i<count;i++){
  int from=read(),to=read(),day=read(),seconds=read();
  auto trip=table.journey(from,to,day,seconds);
  std::cout<<"[";
  bool first=true;
  for(const auto& step:trip){
   if(!first)std::cout<<",";
   std::cout<<"["<<step.arc<<","<<step.depart<<","<<step.arrive<<","<<step.train<<"]";
   first=false;
  }
  std::cout<<"]\n";
 }
 return 0;
}
