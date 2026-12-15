#include "Footwear.h"
#include "ShoeSound.h"
#include "TrailStride.h"
#include <fstream>
#include <cassert>
#include <cstdio>
using namespace SeoulShoes;
using namespace Hongdae;
std::vector<uint8_t> bytes(std::string name){
 std::ifstream f("Content/StreetData/"+name+".bin",std::ios::binary);assert(f.good());
 return {std::istreambuf_iterator<char>(f),{}};
}
struct Trial {
 Binding rigs[2];Shoe shoes[2];int frames=0;
 std::vector<Point> points;
 double maximum=0,lowest=0,gap=0;
 void start(const WalkCycle& c,int seed){
  points.resize(c.count);
  for(int k=0;k<2;k++){
   int side=k?1:-1;
   auto& rig=rigs[k];assert(rig.bind(c,side));
   auto& g=shoes[k];g.build(rig,seed,side);
   assert(g.indices.size()%3==0&&g.verts.size()>500);
   for(int i:g.indices)assert(i>=0&&i<int(g.verts.size()));
   for(const auto& v:g.verts)assert(std::abs(v.n.norm()-1.)<1.e-6&&v.p.norm()<22.);
   for(size_t i=0;i<g.indices.size();i+=3){
    auto a=g.verts[g.indices[i]],b=g.verts[g.indices[i+1]],d=g.verts[g.indices[i+2]];
    auto n=(b.p-a.p).cross(d.p-a.p);assert(n.norm()>1.e-7);
   }
  }
 }
 auto output(){return [this](unsigned i,double x,double y,double z,double,double,double){points[i]={100*x,100*y,100*z};};}
 double measure(double g=0.,double b=0.){
  auto read=[&](uint32_t i){return points.at(i);};
  double bottom=1000;
  for(int k=0;k<2;k++){
   auto& s=shoes[k];auto& rig=rigs[k];
   Pose f=rig.solve(read,g,b);
   assert(std::abs(f.u.norm()-1.)<1.e-7&&std::abs(f.v.dot(f.u))<1.e-7&&f.n.dot(f.u.cross(f.v))>.99999);
   s.contact(f,g,b);maximum=std::max(maximum,std::abs(f.correction));
   double low=1000;
   for(auto v:s.verts)low=std::min(low,f.at(v.p).ground(g,b));
   bottom=std::min(bottom,low);
   lowest=std::min(lowest,low-f.base);gap=std::max(gap,low-f.base);
   rig.dress(f,read,[&](unsigned i,Point p){assert(std::isfinite(p.norm()));points.at(i)=p;});
  }
  frames++;return bottom;
 }
};
int main(){
 Trial t;FootTraffic people;
 auto raw=bytes("walk");assert(people.load(raw.data(),raw.size()));
 int models=0;
 PavementSound steps;
 assert(!steps.add(15.,4,0.,1.2)&&!steps.add(2.,6,.6,0.));
 assert(steps.add(1.,3,.4,1.2)&&steps.add(1.5,6,.3,1.3));
 int16_t wave[8192]{};steps.mix(wave,8192,1.);
 int peak=0;for(int i=0;i<8192;i++){peak=std::max(peak,std::abs(int(wave[i])));if(i>=3552)assert(wave[i]==0);}
 assert(peak>950&&peak<31500);
 for(auto& clip:people.clips){
  for(int style=0;style<8;style++){
   t.start(clip,style);
   for(int j=0;j<64;j++){
    clip.sample(j/64.,t.output(),j%3==0?.4:1.);
    t.measure(.18*std::sin(j),.17*std::cos(j));
   }
  }
  Landing taps[2];int n=0;
  for(int j=0;j<320;j++){
   clip.sample(j/64.,t.output());
   for(int k=0;k<2;k++){
    auto f=t.rigs[k].solve([&](uint32_t i){return t.points[i];},0,0);
    if(taps[k].step(f.base,true)&&j>=64)++n;
   }
  }
  assert(n==8);++models;
 }
 auto wet=bytes("../Metro/rainwalk");
 WalkReader reader{wet.data()+8,wet.size()-8};
 for(int i=0;i<3;i++){
  WalkCycle cycle;float grip[33][3];assert(cycle.read(reader)&&reader.take(grip));
  const auto& ref=*std::find_if(people.clips.begin(),people.clips.end(),[&](const WalkCycle& r){return r.model==cycle.model;});
  t.start(ref,3+i);for(int j=0;j<64;j++){cycle.sample(j/64.,t.output());t.measure();}
 }
 assert(!reader.left);
 CourierSet flat;SeoulTrail::HillStride hill;
 auto load=[](auto& set,std::string file){auto data=bytes(file);assert(set.load(data.data(),data.size()));};
 load(flat,"courier");load(hill.uphill,"ascent");load(hill.downhill,"descent");assert(hill.compatible(flat));
 t.start(flat.clips[0],0);
 double worst=0;
 for(double grade:{-.46,-.24,0.,.24,.46})for(double bank:{-.09,0.,.09})for(double run:{0.,.5,1.})for(int j=0;j<64;j++){
  hill.pose(flat,0,j/64.,1.,run,grade,bank,t.output());
  double expected=1.e5;
  for(auto k:flat.soles)expected=std::min(expected,t.points[k/3].ground(grade,bank));
  worst=std::max(worst,std::abs(t.measure(grade,bank)-expected));
 }
 for(const char* name:{"handoff","pedal","balance"}){
  auto data=bytes(name);WalkReader r{data.data(),data.size()};WalkCycle c;
  assert(c.read(r)&&!r.left&&c.triangles==flat.clips[0].triangles);
  for(int j=0;j<64;j++){c.sample(j/64.,t.output());t.measure();}
 }
 printf("models %d, frames %d, maximum height adjustment %.4f cm, low %.4f cm, gap %.4f cm, support deviation %.4f cm\n",models,t.frames,t.maximum,t.lowest,t.gap,worst);
 assert(t.maximum<4.&&t.lowest>-.1&&t.gap<.1&&worst<.1);
}
