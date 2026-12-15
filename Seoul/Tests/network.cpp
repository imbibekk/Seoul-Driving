#include "CityRoutes.h"
#include "StreetMotion.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <zlib.h>
using namespace SeoulRoads;
int main(){
 std::ifstream file("Content/Metro/lanes.bin",std::ios::binary);assert(file);
 uint32_t sz=0;file.read((char*)&sz,4);assert(sz>0&&sz<32000000);
 std::vector<uint8_t> packed(std::istreambuf_iterator<char>(file),{}),raw(sz);
 uLongf n=sz;
 assert(uncompress(raw.data(),&n,packed.data(),packed.size())==Z_OK&&n==sz);
 Network net;assert(!net.load(raw.data(),raw.size()-4));assert(net.load(raw.data(),raw.size()));
 std::vector<Fix> anchors;std::string row;
 std::ifstream index("Content/Metro/index.txt");
 while(getline(index,row)){
  std::istringstream in(row);std::string name;getline(in,name,'|');
  XY p;double a;char c;in>>p.x>>c>>p.y>>c>>a;
  auto fix=net.snap(p,{std::cos(a),std::sin(a)},200);
  assert(fix.id>=0);
  printf("%s  snap %.1f  width %.1f\n",name.c_str(),(net.laneAt(fix.id,fix.s)-p).length(),net.links[fix.id].width);
  anchors.push_back(fix);
 }
 assert(anchors.size()==32);
 double maxDist=0,total=0;int tests=0,signals=0,bridges=0;
 for(int i=0;i<32;i++)for(int j=0;j<32;j++){
  if(i==j)continue;
  auto a=anchors[i],b=anchors[j];
  auto route=net.connect(a,b);assert(!route.empty()&&route.front()==a.id&&route.back()==b.id);
  int last=net.links[a.id].a;
  for(int id:route){
   auto& e=net.links[id];
   assert(last==e.a);last=e.b;
   if(e.flags&2)bridges++;
  }
  Path line=net.trace(route,a.s,b.s);
  assert(std::isfinite(line.length()));
  if(line.length()>.1){
   assert((line.track.front().p-net.laneAt(a.id,a.s)).length()<.05);
   assert((line.track.back().p-net.laneAt(b.id,b.s)).length()<.05);
  }
  for(auto stop:line.stops)assert(stop.group>=0&&stop.group<int(net.lights.size()));
  maxDist=std::max(maxDist,line.length());total+=line.length();tests++;signals+=int(line.stops.size());
 }
 for(int group=0;group<int(net.lights.size());++group)for(int k=0;k<300;k++){
  assert(lamp(k*.1,group,0)==Lamp::Red||lamp(k*.1,group,1)==Lamp::Red);
 }
 assert(signals>100&&bridges>100&&tests==992);
 printf("Validated %d directed stop pairs. Mean %.1f m / longest %.1f m. %d controls. %d bridge arc traversals.\n",tests,total/tests,maxDist,signals,bridges);
}
