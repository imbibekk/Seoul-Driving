// Export north-up previews from exactly the same directed lane network as the game.
// Map data © OpenStreetMap contributors, ODbL 1.0. Coordinates are local metres.
#include "CityRoutes.h"
#include <cstdio>
#include <fstream>
#include <set>
#include <zlib.h>
using namespace SeoulRoads;
struct Job {int a;double s;int b;double t,metres;};
constexpr Job jobs[]={
#include "../Source/Seoul/Private/CurbRoutes.inl"
};
int main(){
 std::ifstream file("Content/Metro/lanes.bin",std::ios::binary);
 uint32_t size=0;
 if(!file.read(reinterpret_cast<char*>(&size),4)||!size||size>512*1024*1024)return 1;
 std::vector<unsigned char> compressed((std::istreambuf_iterator<char>(file)),{}),bytes(size);
 uLongf len=size;
 if(uncompress(bytes.data(),&len,compressed.data(),compressed.size())!=Z_OK||len!=size)return 2;
 Network network;
 if(!network.load(bytes.data(),len))return 3;
 puts("[");
 int number=0;
 for(auto job:jobs){
  auto links=network.connect({job.a,job.s},{job.b,job.t});
  auto route=network.trace(links,job.s,job.t);
  if(std::abs(route.length()-job.metres)>.08)return 4;
  if(number++)puts(",");
  XY lo=route.track.front().p,hi=lo;
  printf("{\"metres\":%.4f,\"points\":[",route.length());
  bool first=true;
  for(auto sample:route.track){
   XY p=sample.p;
   lo={std::min(lo.x,p.x),std::min(lo.y,p.y)};
   hi={std::max(hi.x,p.x),std::max(hi.y,p.y)};
   printf("%s[%.3f,%.3f]",first?"":",",p.x,p.y);first=false;
  }
  XY centre=(lo+hi)*.5;
  double span=std::max(hi.x-lo.x,1.54*(hi.y-lo.y))+104.;
  printf("],\"view\":[%.2f,%.2f,%.2f,%.2f],\"links\":[",centre.x-span*.5,centre.y-span/3.08,span,span/1.54);
  first=true;
  for(int idx:links){
   auto& e=network.links[idx];
   printf("%s[%d,%llu]",first?"":",",idx,(unsigned long long)e.way);first=false;
  }
  printf("],\"roads\":[");
  std::set<std::pair<int,int>> seen;first=true;
  network.around(centre,span*.56,[&](int idx){
   auto& e=network.links[idx];
   auto a=network.nodes[e.a].p,b=network.nodes[e.b].p;
   if(std::min(a.x,b.x)>centre.x+span*.51||std::max(a.x,b.x)<centre.x-span*.51||
      std::min(a.y,b.y)>centre.y+span*.34||std::max(a.y,b.y)<centre.y-span*.34)return;
   if(!seen.insert(std::minmax(e.a,e.b)).second)return;
   printf("%s[%.1f,%.1f,%.1f,%.1f,%.1f]",first?"":",",a.x,a.y,b.x,b.y,e.width);first=false;
  });
  printf("]}");
 }
 puts("]");
}
