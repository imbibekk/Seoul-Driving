// Compile with the same include paths as pilot_flow.cpp. Run from Seoul.
// This checks base footprints and PilotFootprints, then tests the solver
// on an interior section of each eligible right turn. Cooked props, trees,
// traffic and multi-turn approaches are separate Unreal checks.
#include "StreetBend.h"
#include "StreetFlow.h"
#include "LaneFixture.h"
#include <filesystem>
#include <string>
#include <tuple>
#include <set>
using namespace SeoulRoads;

struct Footprint {
 XY lo{1.e8,1.e8},hi{-1.e8,-1.e8};
 std::vector<XY> vertices;
 std::vector<int> rings;
 int count=0;
 bool hit(XY p,double r)const{
  if(p.x<lo.x-r||p.x>hi.x+r||p.y<lo.y-r||p.y>hi.y+r)return false;
  int begin=0;bool inside=false;
  for(int end:rings){
   XY a=vertices[end-1];
   for(int i=begin;i<end;++i){
    auto b=vertices[i];auto d=b-a;
    auto u=std::clamp((p-a).dot(d)/std::max(1.e-20,d.size2()),0.,1.);
    if((a+d*u-p).size2()<r*r)return true;
    if((a.y>p.y)!=(b.y>p.y)&&p.x<a.x+(p.y-a.y)*d.x/d.y)inside=!inside;
    a=b;
   }
   begin=end;
  }
  return inside;
 }
 void read(Reader& r){
  int contours=r.i(),n=r.i(),ix=r.i();
  LANE_CHECK(n>=0&&contours>=0&&n>=3*contours&&n<100000&&ix>=0&&ix<1000000);
  for(int i=0;i<contours;i++){
   int k=r.i();
   LANE_CHECK(k<=(int)n&&k>=(i?rings.back():0)+3);
   rings.push_back(k);
  }
  LANE_CHECK((contours?rings.back():0)==n);
  vertices.reserve(n);
  for(int i=0;i<n;i++){
   XY p{r.f(),r.f()};
   lo.x=std::min(lo.x,p.x);lo.y=std::min(lo.y,p.y);
   hi.x=std::max(hi.x,p.x);hi.y=std::max(hi.y,p.y);
   vertices.push_back(p);
  }
  r.cursor+=4*ix;
  LANE_CHECK(r.cursor<=r.data.size());
 }
};
struct Buildings {
 using Address=std::tuple<int,int,int>;
 std::map<Address,Footprint> edits;
 std::vector<Footprint> all;
 std::unordered_map<int,std::vector<size_t>> grid;
 int tiles=0,used=0;
 int cell(double x)const{return int(std::floor(x/12.));}
 int key(int x,int y)const{return x*12000+y;}
 bool clear(XY p,double radius=.98)const{
  const auto it=grid.find(key(cell(p.x),cell(p.y)));
  if(it!=grid.end())for(auto i:it->second)if(all[i].hit(p,radius))return false;
  return true;
 }
 void tile(int x,int y,const std::string& name){
  Reader pack{file(name)};
  const int n=pack.i();
  LANE_CHECK(n>=50820&&n<100000000);
  Bytes raw(n);uLongf size=n;
  LANE_CHECK(uncompress(raw.data(),&size,pack.data.data()+4,pack.data.size()-4)==Z_OK&&size==uLongf(n));
  Reader items{std::move(raw),50816};int blocks=items.i();
  for(int i=0;i<blocks;i++){
   items.f();items.i();Footprint p;p.read(items);
   if(auto it=edits.find({x,y,i});it!=edits.end()){
    LANE_CHECK(size_t(it->second.count)==p.vertices.size());p=std::move(it->second);++used;
   }
   for(int col=cell(p.lo.x-1.1);col<=cell(p.hi.x+1.1);col++)
    for(int row=cell(p.lo.y-1.1);row<=cell(p.hi.y+1.1);row++)
     grid[key(col,row)].push_back(all.size());
   all.push_back(std::move(p));
  }
  ++tiles;
 }
 void load(){
  Reader corrections{file("PilotFootprints.bin")};
  LANE_CHECK(corrections.i()==0x31545046);
  int count=corrections.i();
  for(int i=0;i<count;i++){
   Address id{corrections.i(),corrections.i(),corrections.i()};
   auto& p=edits[id];p.count=corrections.i();corrections.cursor+=16;
   p.read(corrections);
  }
  LANE_CHECK(corrections.cursor==corrections.data.size()&&int(edits.size())==count);
  all.reserve(710000);
  for(const auto& f:std::filesystem::directory_iterator("Content/Metro")){
   int x=0,y=0,end=0;auto name=f.path().filename().string();
   if(std::sscanf(name.c_str(),"%d_%d.bin%n",&x,&y,&end)!=2||end!=int(name.size()))continue;
   tile(x,y,name);
  }
  LANE_CHECK(tiles==762&&used==count&&all.size()==708822);
  std::fprintf(stderr,"%zu building records, %d edits, %d tiles\n",all.size(),used,tiles);
 }
};
int main(int argc,char** argv){
 LANE_CHECK(argc==2);
 std::ofstream rows(argv[1]);LANE_CHECK(rows);
 rows<<"from,to,east,south,blocked,fit,lateral_m\n";
 Buildings buildings;buildings.load();
 Network net;SeoulPilot::Rules rules;
 base(net);
 auto overlay=file("Connections.bin");LANE_CHECK(net.loadConnections(overlay.data(),overlay.size()));
 feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);memorial(net);decks(net);
 RoadLevels::Map levels;passages(net,&levels);sections(net);bars(net);
 auto speeds=file("PilotSpeeds.bin");LANE_CHECK(net.loadSpeeds(speeds.data(),speeds.size()));
 auto limits=file("PilotRules.bin");LANE_CHECK(rules.load(net,limits.data(),limits.size()));
 rules.trafficMasks=file("PilotTraffic.bin");
 auto clear=[&](const Sample& p,XY u){
  for(double offset:{0.,1.31,-1.31})if(!buildings.clear(p.p+u*offset))return false;
  return true;
 };
 int seen=0,blocked=0,succeeded=0,regressions=0;
 for(int a=0;a<int(net.links.size());++a){
  const auto& left=net.links[a];
  if(!SeoulBend::surface(left)||left.len<15.||!rules.accepts(net,a))continue;
  net.outgoing(left.b,[&](int b){
   const auto& right=net.links[b];
   if(!SeoulBend::surface(right)||right.len<15.||!rules.accepts(net,b)||!rules.turn(net,a,b))return;
   auto u=net.dir(a),v=net.dir(b);
   if(u.det(v)<.61||u.dot(v)<-.49)return;
   XY point=net.nodes[left.b].p;
   auto p=rules.trace(net,{a,b},0.,right.len,1);
   double vertex=p.nearest(point).s;
   if(vertex<12.||vertex+12.>=p.length())return;
   bool overlap=false,good=false;double moved=0.;
   ++seen;
   for(double d=-5.;d<=5.;d+=.15){
    double s=vertex+d;
    if(buildings.clear(p.at(s).p))continue;
    overlap=true;++blocked;
    auto bend=SeoulBend::corner(net,p,s);Path before=p;
    good=SeoulBend::fit(net,p,bend,0.,clear);
    if(good){
     // A second pass at finer spacing checks the actual path after
     // remapping the segments, independent of the acceptance phase.
     double start=p.track[bend.first].s,end=p.track[bend.last].s;
     for(double r=start+.05;r<end;r+=.0475){
      auto q=p.at(r);auto axis=p.heading(r);
      for(double offset:{0.,1.31,-1.31})LANE_CHECK(buildings.clear(q.p+axis*offset,.92));
     }
     LANE_CHECK(p.track.size()==before.track.size()&&p.stops.size()==before.stops.size());
     LANE_CHECK(p.cues.size()==before.cues.size());
     for(size_t i=0;i<p.track.size();++i){
      LANE_CHECK(p.track[i].id==before.track[i].id&&p.track[i].z==before.track[i].z);
      if(i)LANE_CHECK(p.track[i].s>p.track[i-1].s);
     }
     for(size_t i=0;i<p.stops.size();++i){
      auto p0=p.at(p.stops[i].s).p,p1=before.at(before.stops[i].s).p;
      LANE_CHECK((p0-p1).length()<=bend.distance+.001&&p.stops[i].mark==before.stops[i].mark);
     }
     ++succeeded;moved=bend.distance;
    }
    if(a==483940&&b==483619){
     LANE_CHECK(good&&left.way==380561562&&right.way==380561529);++regressions;
    }
    break;
   }
   rows<<a<<','<<b<<','<<point.x<<','<<point.y<<','<<overlap<<','<<good<<','<<moved<<'\n';
  });
 }
 LANE_CHECK(regressions==1&&rows);
 std::printf("%d legal surface bends, %d initial centre conflicts, %d bodies refitted.\n",seen,blocked,succeeded);
}
