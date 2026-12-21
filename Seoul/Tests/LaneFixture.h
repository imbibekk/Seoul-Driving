#pragma once
// Shared reader for the exact staged lane graph used by the game.
#include "RoadLevels.h"
#include "CanopyRoads.h"
#include "RoadGuidance.h"
#include <array>
#include <cassert>
#include <cstdlib>
#define LANE_CHECK(expr) do { if(!(expr)){ std::fprintf(stderr,"Lane check failed at %s:%d: %s\n",__FILE__,__LINE__,#expr);std::abort(); } } while(false)
#include <cstdio>
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <map>
#include <zlib.h>
using namespace SeoulRoads;

using Bytes=std::vector<uint8_t>;
static Bytes file(const std::string& name){
 std::ifstream stream("Content/Metro/"+name,std::ios::binary);
 LANE_CHECK(stream);
 return Bytes(std::istreambuf_iterator<char>(stream),{});
}
struct Reader{
 Bytes data;size_t cursor=0;
 template<class T> T read(){
  T v;LANE_CHECK(cursor+sizeof(T)<=data.size());std::memcpy(&v,data.data()+cursor,sizeof(T));cursor+=sizeof(T);return v;
 }
 int i(){return read<int32_t>();}
 double f(){return read<float>();}
};
[[maybe_unused]] static void feeders(Network& net){
 auto roads=file("PilotLinks.bin");
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()-1));
 LANE_CHECK(net.loadFeeders(roads.data(),roads.size()));
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()));
}
[[maybe_unused]] static void crossings(Network& net){
 auto data=file("PilotCrossings.bin");
 LANE_CHECK(!net.loadFeeders(data.data(),data.size()-1));
 LANE_CHECK(net.loadFeeders(data.data(),data.size()));
 LANE_CHECK(!net.loadFeeders(data.data(),data.size()));
 RoadLevels::Map levels;
 auto baseFile=file("GradedRoads.bin"),surfaces=file("PilotSurfaces.bin");
 LANE_CHECK(levels.load(baseFile.data(),baseFile.size()));
 auto old=levels.strips.size();
 LANE_CHECK(!levels.augment(surfaces.data(),surfaces.size()-1));
 LANE_CHECK(levels.strips.size()==old);
 LANE_CHECK(levels.augment(surfaces.data(),surfaces.size()));
 LANE_CHECK(!levels.augment(surfaces.data(),surfaces.size()));
 for(size_t i=old;i<levels.strips.size();i++){
  auto& strip=levels.strips[i];
  for(auto& s:strip.samples){
   auto hit=levels.find(s.p,s.z,.2,.20);
   LANE_CHECK(hit.road&&std::abs(hit.level-s.z)<.20);
  }
 }
}
[[maybe_unused]] static void ramps(Network& net){
 auto roads=file("PilotRamps.bin");
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()-1));
 LANE_CHECK(net.loadFeeders(roads.data(),roads.size()));
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()));
}
[[maybe_unused]] static void boundary(Network& net){
 auto roads=file("PilotBoundary.bin");
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()-1));
 LANE_CHECK(net.loadFeeders(roads.data(),roads.size()));
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()));
}
[[maybe_unused]] static void approaches(Network& net){
 auto roads=file("PilotAccess.bin");
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()-1));
 LANE_CHECK(net.loadFeeders(roads.data(),roads.size()));
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()));
}
[[maybe_unused]] static void memorial(Network& net){
 RoadLevels::Map levels;
 auto baseFile=file("GradedRoads.bin"),tubes=file("PilotSurfaces.bin");
 auto surface=file("PilotBore.bin"),roads=file("PilotMemorial.bin");
 LANE_CHECK(levels.load(baseFile.data(),baseFile.size()));
 LANE_CHECK(levels.augment(tubes.data(),tubes.size()));
 LANE_CHECK(!levels.augment(surface.data(),surface.size()));
 LANE_CHECK(!levels.augment(surface.data(),surface.size()-1,true));
 LANE_CHECK(levels.augment(surface.data(),surface.size(),true));
 LANE_CHECK(!levels.augment(surface.data(),surface.size(),true));
 LANE_CHECK(!levels.gradeApproach(net,0));
 LANE_CHECK(levels.gradeApproach(net,375713525ULL));
 LANE_CHECK(!levels.gradeApproach(net,375713525ULL));
 auto start=net.links.size();
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()-1));
 LANE_CHECK(net.loadFeeders(roads.data(),roads.size()));
 LANE_CHECK(!net.loadFeeders(roads.data(),roads.size()));
 int covered=0;
 for(size_t j=start;j<net.links.size();++j){
  auto& e=net.links[j];
  if(!(e.flags&Network::gradedFlag))continue;
  auto road=levels.find(net.laneAt(j,e.len*.5),net.zAt(j,e.len*.5));
  LANE_CHECK(road.road&&road.road->way==e.way&&road.inside(1.));
  if(e.flags&Network::coveredFlag){LANE_CHECK(road.road->covered());++covered;}
 }
 LANE_CHECK(covered>200);
}
[[maybe_unused]] static void decks(Network& net){
 auto road=file("PilotDecks.bin");
 LANE_CHECK(!net.loadDecks(road.data(),road.size()-1));
 auto corrupt=road;
 // Clobber a node reference, then the final span reference. Neither
 // rejected patch may change the graph or prevent a later valid load.
 std::memset(corrupt.data()+24,0xff,4);
 LANE_CHECK(!net.loadDecks(corrupt.data(),corrupt.size())&&net.modelDecks.empty());
 corrupt=road;
 int32_t outside=int32_t(net.links.size());
 std::memcpy(corrupt.data()+corrupt.size()-4,&outside,4);
 LANE_CHECK(!net.loadDecks(corrupt.data(),corrupt.size())&&net.modelDecks.empty());
 LANE_CHECK(net.loadDecks(road.data(),road.size()));
 LANE_CHECK(!net.loadDecks(road.data(),road.size()));
 LANE_CHECK(net.modelDecks.size()>100);
 for(auto [key,k]:net.modelDecks){
  const auto& link=net.links[k<0?-(k+1):k];
  auto u=net.nodes[k<0?link.b:link.a],v=net.nodes[k<0?link.a:link.b];
  double start=0,end=0;
  int x=int(key>>48)-128,y=int((key>>40)&255)-128,index=int((key>>20)&0xfffff),segment=int(key&0xfffff);
  LANE_CHECK(net.deckAt(x,y,index,segment,u.p,v.p,start,end));
  LANE_CHECK(start==u.z&&end==v.z&&(link.flags&2));
  LANE_CHECK(!net.deckAt(x,y,index,segment,v.p,u.p,start,end));
 }
}
// Use the same raw DEM for passage registration and independent sweep counts.
[[maybe_unused]] static auto fixtureTerrain(){
 Reader world{file("world.bin")};
 auto jump=[&](size_t stride){
  int count=world.i();
  LANE_CHECK(count>=0&&size_t(count)*stride<=world.data.size()-world.cursor);
  world.cursor+=size_t(count)*stride;
 };
 jump(20);jump(24);jump(8);
 int x0=world.i(),y0=world.i(),step=world.i(),nx=world.i(),ny=world.i();
 LANE_CHECK(nx==841&&ny==721&&step==50&&world.data.size()-world.cursor>=size_t(nx*ny*4));
 std::vector<float> dem(nx*ny);
 for(auto& q:dem)q=float(world.f());
 return [=,dem=std::move(dem)](XY p){
  double x=std::clamp((p.x-x0)/step,0.,nx-1.00001),y=std::clamp((p.y-y0)/step,0.,ny-1.00001);
  int k=int(y)*nx+int(x);x-=int(x);y-=int(y);
  return (1-y)*((1-x)*dem[k]+x*dem[k+1])+y*((1-x)*dem[k+nx]+x*dem[k+nx+1]);
 };
}
[[maybe_unused]] static void passages(Network& net,RoadLevels::Map* fixture=nullptr){
 RoadLevels::Map levels;
 auto baseFile=file("GradedRoads.bin"),previous=file("PilotSurfaces.bin"),gate=file("PilotBore.bin");
 LANE_CHECK(levels.load(baseFile.data(),baseFile.size()));
 LANE_CHECK(levels.augment(previous.data(),previous.size()));
 LANE_CHECK(levels.augment(gate.data(),gate.size(),true));
 auto mesh=file("PilotOpenings.bin"),slopes=file("PilotGrades.bin"),data=file("PilotPassages.bin");
 auto old=net.links.size();
 LANE_CHECK(!levels.augment(mesh.data(),mesh.size()-1,true));
 // Check the new lower road tiles and reject a bad count atomically.
 LANE_CHECK(mesh.size()>=16);
 int tileCount=0;std::memcpy(&tileCount,mesh.data()+12,4);
 LANE_CHECK(tileCount>128&&tileCount<=256);
 auto excess=mesh;int tooMany=257;std::memcpy(excess.data()+12,&tooMany,4);
 LANE_CHECK(!levels.augment(excess.data(),excess.size(),true));
 LANE_CHECK(levels.augment(mesh.data(),mesh.size(),true));
 LANE_CHECK(!levels.augment(mesh.data(),mesh.size(),true));
 // Check both generation fences, including rollback of modified heights.
 LANE_CHECK(data.size()>28);
 for(int i=0;i<5;i++){
  auto input=slopes;
  auto graph=data;
  if(i>=3)std::memset(graph.data()+20+(i-3)*4,0,4);
  uint32_t end=0xffffffff;
  if(!i)std::memcpy(input.data()+16,&end,sizeof(end));
  std::vector<double> before;
  for(auto& n:net.nodes)before.push_back(n.z);
  LANE_CHECK(!net.loadPassages(input.data(),input.size()-(i==1),graph.data(),graph.size()-(i==2)));
  LANE_CHECK(net.links.size()==old&&net.nodes.size()==before.size());
  for(size_t j=0;j<before.size();j++)LANE_CHECK(net.nodes[j].z==before[j]);
 }
 // The Nodeul access road can keep its original 3.84 m width only.
 constexpr int access=104639;
 LANE_CHECK(net.links[access].way==989393042&&net.links[access].lanes==1&&
            std::abs(net.links[access].width-3.84)<.001);
 const double widthBefore=net.links[access].width;
 net.links[access].width=3.2;
 LANE_CHECK(!net.loadPassages(slopes.data(),slopes.size(),data.data(),data.size()));
 net.links[access].width=widthBefore;
 LANE_CHECK(net.loadPassages(slopes.data(),slopes.size(),data.data(),data.size()));
 LANE_CHECK((net.links[access].flags&Network::gradedFlag)&&std::abs(net.links[access].width-widthBefore)<.001);
 LANE_CHECK(!net.loadPassages(slopes.data(),slopes.size(),data.data(),data.size()));
 auto forks=file("PilotForks.bin");
 auto corrupt=forks;
 std::memset(corrupt.data()+28,0xff,4);
 LANE_CHECK(!levels.loadForks(net,corrupt.data(),corrupt.size()));
 LANE_CHECK(!levels.loadForks(net,forks.data(),forks.size()-1));
 LANE_CHECK(levels.loadForks(net,forks.data(),forks.size()));
 LANE_CHECK(!levels.loadForks(net,forks.data(),forks.size()));
 for(const auto& strip:levels.strips){
  LANE_CHECK(!strip.apron(0)&&!strip.apron(int(strip.samples.size())));
  if(!strip.onGradeStart&&!strip.onGradeEnd){
   LANE_CHECK(!strip.apron(1)&&!strip.apron(int(strip.samples.size())-1));
  }
 }
 LANE_CHECK(!longLanding({0.,0.},{450.,0.}));
 auto sampled=fixtureTerrain();
 auto terrain=[&](XY p){return levels.joinTerrain(p,sampled(p));};
 LANE_CHECK(net.registerLandings(terrain)==8);
 for(int k:{468718,468720,468727,468738,510121,510142,338469,338716}){
  auto link=net.links[k];
  XY a=net.nodes[link.a].p,b=net.nodes[link.b].p;
  LANE_CHECK(longLanding(a,b)&&longLanding(b,a));
  LANE_CHECK(std::abs(net.zAt(k,link.len*.5)-terrain((a+b)*.5))<.12);
 }
 std::unordered_set<uint64_t> active;
 int stations=0,bad=0,insu=0;
 // The existing two-way Insu road is roofed only between two
 // chainages. Its 27 m slab cuts across the original link boundaries.
 const XY south{3111.27636,-5851.58633},north{3109.53149,-5878.52989};
 auto axis=(north-south).unit();
 auto check=[&](int id){
  auto& e=net.links[id];
  LANE_CHECK(e.flags&Network::gradedFlag);
  if(e.flags&Network::coveredFlag)LANE_CHECK(e.flags&8);
  if(e.flags&Network::coveredFlag)active.insert(e.way);
  int n=std::max(2,int(std::ceil(e.len/1.5)));
  for(int j=0;j<n;j++){
   double at=e.len*(j+.5)/n;
   auto p=net.laneAt(id,at);
   double h=net.zAt(id,at);
   auto hit=levels.find(p,h,.15,.48);
   bool below=e.flags&Network::coveredFlag;
   if(e.way==1137552050ULL){
    below=(p-south).dot(axis)>=0.&&(p-north).dot(axis)<0.;
    if(below){
     LANE_CHECK(hit.road&&hit.road->way==e.way&&hit.road->kind==RoadLevels::Underpass&&
      std::abs(hit.road->samples.back().s-27.)<.01&&std::abs(hit.road->edge*2.-11.15)<.01&&
      hit.road->lanes==3&&!hit.road->one&&std::abs(hit.road->headroom()-4.67)<.01);
     ++insu;
    }
   }
   if(!hit.road||!hit.inside(1.)||hit.road->covered()!=below){
    if(bad<8)std::fprintf(stderr,"Profile mismatch %d (%llu) %.2f/%.2f dist %.2f z %.2f/%.2f layer %d\n",id,(unsigned long long)e.way,
      at,e.len,hit.distance,h,hit.level,hit.strip);
    bad++;
   }
   ++stations;
  }
 };
 uint32_t patches=0;
 std::memcpy(&patches,slopes.data()+12,4);
 size_t j=16;
 for(uint32_t i=0;i<patches;i++){
  int id,points;
  std::memcpy(&id,slopes.data()+j,4);
  std::memcpy(&points,slopes.data()+j+36,4);
  j+=40u+8u*points;
  check(id);
 }
 for(size_t id=old;id<net.links.size();id++)check(int(id));
 std::fprintf(stderr,"Measured %d passage stations on %zu one-way tubes. %d mismatches.\n",stations,active.size(),bad);
 LANE_CHECK(insu==38&&!bad&&stations>1000&&active.count(1412734789ULL)&&active.count(1412734790ULL));
 if(fixture)*fixture=std::move(levels);
}
[[maybe_unused]] static void bars(Network& net){
 auto paint=file("PilotBars.bin");
 LANE_CHECK(paint.size()>44&&!net.loadBars(paint.data(),paint.size()-1));
 auto bad=paint;
 int outside=int(net.links.size());std::memcpy(bad.data()+bad.size()-4,&outside,4);
 LANE_CHECK(!net.loadBars(bad.data(),bad.size())&&net.stopBars.empty());
 bad=paint;std::memset(bad.data()+20,0xff,4);
 LANE_CHECK(!net.loadBars(bad.data(),bad.size())&&net.stopBars.empty());
 LANE_CHECK(net.loadBars(paint.data(),paint.size())&&!net.loadBars(paint.data(),paint.size()));
 LANE_CHECK(net.stopBars.size()>2000);
 auto holds=file("PilotCrossbars.bin");
 const auto known=net.stopBars.size();
 LANE_CHECK(holds.size()>48&&!net.loadCrossbars(holds.data(),holds.size()-1));
 for(int offset:{0,4,8,12,20,24,28,36,40,44}){
  auto wrong=holds;
  std::memset(wrong.data()+offset,0xff,4);
  LANE_CHECK(!net.loadCrossbars(wrong.data(),wrong.size())&&net.stopBars.size()==known);
 }
 LANE_CHECK(holds.size()>=80);
 // Each failure must be atomic, even if the first record was valid.
 const auto groups=net.controlledApproaches.size();
 auto rejectHold=[&](const auto& input){
  LANE_CHECK(!net.loadCrossbars(input.data(),input.size())&&net.stopBars.size()==known&&
             net.controlledApproaches.size()==groups);
 };
 auto duplicate=holds;
 std::memcpy(duplicate.data()+72,duplicate.data()+40,4);
 rejectHold(duplicate); // same crossing on two arms
 auto unordered=holds;
 std::swap_ranges(unordered.begin()+16,unordered.begin()+48,unordered.begin()+48);
 rejectHold(unordered);
 int32_t arm=0;
 std::memcpy(&arm,holds.data()+16,4);
 LANE_CHECK(arm>=0&&arm<int(net.links.size()));
 auto shortLine=holds;
 float shortBy=.01f;
 float distance=float(net.basicBar(arm)+2.498)-shortBy;
 std::memcpy(shortLine.data()+36,&distance,4);
 rejectHold(shortLine);
 auto prior=holds;
 int32_t unrelated=0;
 while(unrelated<int(net.links.size())&&net.links[unrelated].way==net.links[arm].way)++unrelated;
 LANE_CHECK(unrelated<int(net.links.size()));
 std::memcpy(prior.data()+44,&unrelated,4);
 rejectHold(prior);
 net.stopBars.emplace(arm,net.stopBars.begin()->second);
 LANE_CHECK(!net.loadCrossbars(holds.data(),holds.size())&&net.stopBars.size()==known+1);
 net.stopBars.erase(arm);
 LANE_CHECK(net.loadCrossbars(holds.data(),holds.size())&&net.stopBars.size()>known);
 LANE_CHECK(!net.loadCrossbars(holds.data(),holds.size()));
 LANE_CHECK(net.stopBars.at(371931).mark==-2686&&net.stopBars.at(371931).upstream==371745);
 LANE_CHECK(std::abs(net.barDistance(371931)-26.707)<.003);
 LANE_CHECK(net.crossingEstimate(net.stopBars.at(154090).mark));
 LANE_CHECK(net.stopBars.at(154090).upstream==154086&&std::abs(net.barDistance(154090)-33.584)<.002);
 for(auto [k,entry]:net.stopBars)LANE_CHECK(net.barDistance(k)==entry.setback);
}
static void base(Network& network,bool withAlignment=true){
 Reader pack{file("lanes.bin")};int n=pack.i();LANE_CHECK(n>0&&n<32000000);
 Bytes raw(n);uLongf size=n;
 LANE_CHECK(uncompress(raw.data(),&size,pack.data.data()+4,pack.data.size()-4)==Z_OK&&size==uLongf(n));
 Reader edits{file("Survey/Corrections.bin")};LANE_CHECK(edits.i()==0x53565231);
 int buildings=edits.i(),files=edits.i();
 edits.cursor+=20*buildings;
 for(int f=0;f<files;f++){
  auto key=edits.read<std::array<char,32>>();
  int count=edits.i();
  if(std::string(key.data())!="lanes.bin"){edits.cursor+=16*count;continue;}
  for(int i=0;i<count;i++){
   int offset=edits.i(),width=edits.i(),old=edits.i(),next=edits.i();
   LANE_CHECK(offset>=0&&width<=4&&width>=1&&offset+width<=n);
   LANE_CHECK(std::memcmp(raw.data()+offset,&old,width)==0);
   std::memcpy(raw.data()+offset,&next,width);
  }
 }
 LANE_CHECK(edits.cursor==edits.data.size());
 // Preserve earlier field revisions across road overlays, exactly as
 // the streaming reader does. A measured bend can refine a prior fit.
 std::map<std::pair<std::string,int>,uint32_t> earlier;
 if(withAlignment)for(auto fileName:{"PilotAlignment.bin","PilotApproaches.bin","PilotMeasured.bin","PilotCurves.bin","PilotUicheon.bin"}){
  bool surveyed=std::string(fileName)=="PilotMeasured.bin";
  auto editsBuffer=file(fileName);
  std::vector<Network::PointEdit> positions;
  LANE_CHECK(!Network::readAlignment(editsBuffer.data(),editsBuffer.size()-1,positions,surveyed));
  auto bad=editsBuffer;
  std::memset(bad.data()+48,0xff,4);
  LANE_CHECK(!Network::readAlignment(bad.data(),bad.size(),positions,surveyed));
  LANE_CHECK(!Network::readAlignment(editsBuffer.data(),editsBuffer.size(),positions,!surveyed));
  LANE_CHECK(positions.empty()&&Network::readAlignment(editsBuffer.data(),editsBuffer.size(),positions,surveyed));
  LANE_CHECK(!Network::readAlignment(editsBuffer.data(),editsBuffer.size(),positions,surveyed));
  std::string current;
  Bytes tile;
  for(auto& edit:positions){
   bool road=std::string(edit.name)=="lanes.bin";
   if(!road&&current!=edit.name){
    current=edit.name;
    Reader buffer{file(current)};
    uLongf len=buffer.i();LANE_CHECK(len>50816&&len<=32000000);
    tile.resize(len);
    LANE_CHECK(uncompress(tile.data(),&len,buffer.data.data()+4,buffer.data.size()-4)==Z_OK&&len==tile.size());
   }
   auto& model=road?raw:tile;
   LANE_CHECK(edit.offset>=0&&size_t(edit.offset)+4<=model.size());
   if(!road){
    auto key=std::make_pair(current,edit.offset);
    auto prior=earlier.find(key);
    if(prior!=earlier.end())std::memcpy(model.data()+edit.offset,&prior->second,4);
    earlier[key]=edit.to;
   }
   LANE_CHECK(!std::memcmp(model.data()+edit.offset,&edit.from,4));
   std::memcpy(model.data()+edit.offset,&edit.to,4);
  }
 }
 LANE_CHECK(network.load(raw.data(),raw.size()));
 Reader sections{file("Footways/Sajik.bin")};LANE_CHECK(sections.i()==0x53504B31);
 int parts=sections.i();sections.cursor+=40;
 for(int i=0;i<parts;i++){
  sections.cursor+=12;network.survey.ways.push_back(sections.read<uint64_t>());
 }
 int rows=sections.i();
 for(int i=0;i<rows;i++){
  auto f=[&](){return sections.f();};
  network.survey.rows.push_back({f(),f(),f(),f(),f(),f()});
 }
 LANE_CHECK(sections.cursor==sections.data.size());
}

[[maybe_unused]] static void sections(Network& net,RoadLevels::Map* levelMap=nullptr,bool terrainOnly=false,bool beforeJoins=false){
 // Test the ordered overlays and ensure a malformed height, span or
 // overlapping reference leaves the source network exactly unchanged.
 {
  auto layers=file("PilotLayers.bin");
  LANE_CHECK(layers.size()>=52&&!net.separatedDecks);
  const auto original=net.modelDecks.size();
  std::vector<double> input;
  for(const auto& n:net.nodes)input.push_back(n.z);
  for(int j=0;j<4;j++){
   auto bad=layers;
   if(j)std::memset(bad.data()+(j==1?28:j==2?44:bad.size()-4),0xff,4);
   LANE_CHECK(!net.loadStacks(bad.data(),bad.size()-(j==0)));
   LANE_CHECK(net.modelDecks.size()==original&&!net.separatedDecks);
   for(size_t q=0;q<input.size();q++)LANE_CHECK(net.nodes[q].z==input[q]);
  }
  LANE_CHECK(net.loadStacks(layers.data(),layers.size()));
  LANE_CHECK(net.separatedDecks&&!net.loadStacks(layers.data(),layers.size()));
  LANE_CHECK(net.modelDecks.size()>original);
  LANE_CHECK(net.nodes[net.links[156108].a].z-net.nodes[net.links[156074].b].z>5.75);
  LANE_CHECK(RoadLevels::Map::embankment({-1821.,6672.},-26.)< -34.);
  LANE_CHECK(RoadLevels::Map::embankment({-1850.,6791.},-26.)==-26.);
 }
 auto data=file("PilotLanes.bin");
 LANE_CHECK(data.size()==16+220*52+1864*12);
 for(int fault:{0,1,2}){
  auto bad=data;
  if(fault==0)bad.pop_back();
  if(fault==1)bad.back()^=1;
  if(fault==2)std::memset(bad.data()+60,0xff,4);
  LANE_CHECK(!net.loadSections(bad.data(),bad.size()));
  LANE_CHECK(net.links[262848].lanes==1&&net.links[424640].lanes>2);
 }
 // Changing the tile or a link on the reviewed width increase must fail
 // before any existing road section changes.
 for(size_t pos:{size_t(0),size_t(8),size_t(52)}){
  auto bad=data;bad[bad.size()-124-364-76+pos]^=1;
  LANE_CHECK(!net.loadSections(bad.data(),bad.size()));
  LANE_CHECK(net.links[190754].lanes==1&&net.links[191447].lanes==1);
 }
 for(size_t pos:{size_t(0),size_t(8),size_t(52),size_t(64)}){
  auto bad=data;bad[bad.size()-124-364+pos]^=1;
  LANE_CHECK(!net.loadSections(bad.data(),bad.size()));
  LANE_CHECK(net.links[370551].lanes==2&&net.links[370553].lanes==2);
 }
 for(size_t pos=0;pos<124;pos+=4){
  if(pos>8&&pos<52)continue; // all six link ids and both endpoints, plus header checks
  auto bad=data;bad[bad.size()-124+pos]^=1;
  LANE_CHECK(!net.loadSections(bad.data(),bad.size()));
  LANE_CHECK(net.links[491610].lanes==2&&net.links[491614].lanes==2);
 }
 LANE_CHECK(net.loadSections(data.data(),data.size()));
 LANE_CHECK(SeoulRoads::Terminal::elevate(net));
 LANE_CHECK(!SeoulRoads::Terminal::elevate(net));
 auto tubes=file("PilotShared.bin"),banks=file("PilotBanks.bin"),roofs=file("PilotVaults.bin");
 if(levelMap){
  const size_t count=levelMap->strips.size();
  LANE_CHECK(!levelMap->augment(roofs.data(),roofs.size()-1,true));
  LANE_CHECK(levelMap->strips.size()==count);
  LANE_CHECK(levelMap->augment(roofs.data(),roofs.size(),true));
  LANE_CHECK(levelMap->strips.size()==count+14);
  LANE_CHECK(!levelMap->augment(roofs.data(),roofs.size(),true));
 }
 auto oldSize=net.links.size(),oldNodes=net.nodes.size();
 double portalZ=net.nodes[314600].z;
 LANE_CHECK(!net.loadPassages(banks.data(),banks.size()-1,tubes.data(),tubes.size(),true));
 LANE_CHECK(!net.loadPassages(banks.data(),banks.size(),tubes.data(),tubes.size()-1,true));
 LANE_CHECK(net.links.size()==oldSize&&net.nodes.size()==oldNodes&&net.nodes[314600].z==portalZ);
 LANE_CHECK(net.loadPassages(banks.data(),banks.size(),tubes.data(),tubes.size(),true));
 LANE_CHECK(!net.loadPassages(banks.data(),banks.size(),tubes.data(),tubes.size(),true));
 LANE_CHECK(net.links.size()==oldSize+1192&&net.nodes.size()==oldNodes+588);
 LANE_CHECK(std::abs(net.nodes[314600].z-portalZ+4.94)<.002);
 for(size_t k=oldSize;k<net.links.size();++k){
  const auto& road=net.links[k];
  LANE_CHECK((road.flags&(8|32|64))==(32|64)&&road.lanes>=2&&road.lanes%2==0);
  LANE_CHECK(road.len<=3.67&&std::abs(net.nodes[road.a].z-net.nodes[road.b].z)<road.len*.104);
  int reverse=0,forward=0;
  net.outgoing(road.a,[&](int id){if(id==int(k))++forward;});
  net.outgoing(road.b,[&](int id){
   const auto& other=net.links[id];
   if(other.way==road.way&&other.b==road.a&&other.lanes==road.lanes&&other.width==road.width){
    LANE_CHECK((net.laneAt(k,road.len*.5)-net.laneAt(id,road.len*.5)).length()>2.7);
    ++reverse;
   }
  });
  LANE_CHECK(forward==1&&reverse==1);
 }
 if(!beforeJoins){
  auto lanes=file("PilotJoins.bin"),models=file("PilotJoinTiles.bin");
  auto join=[&](const auto& graph,const auto& mesh){return net.loadJoins(graph.data(),graph.size(),mesh.data(),mesh.size());};
  const size_t first=net.links.size(),nodeStart=net.nodes.size();
  auto bad=lanes;bad.pop_back();LANE_CHECK(!join(bad,models));
  bad=lanes;bad.back()^=4;LANE_CHECK(!join(bad,models));
  auto mapBad=models;mapBad.pop_back();LANE_CHECK(!join(lanes,mapBad));
  mapBad=models;mapBad[8+20]=3;LANE_CHECK(!join(lanes,mapBad));
  mapBad=models;mapBad[8+35]^=128;LANE_CHECK(!join(lanes,mapBad));
  LANE_CHECK(net.rampTiles.empty()&&net.links.size()==first&&net.nodes.size()==nodeStart);
  LANE_CHECK(join(lanes,models)&&!join(lanes,models));
  LANE_CHECK(net.rampTiles.size()==11&&net.nodes.size()==nodeStart+82&&net.links.size()==first+93);
  auto* g=net.rampAt(-14,7,23);
  LANE_CHECK(g&&g->way==910060853&&g->lanes==1&&!net.rampAt(-13,7,31));
  auto* y=net.rampAt(-5,1,25);
  LANE_CHECK(y&&y->way==219137020&&y->lanes==2);
  for(size_t j=first;j<net.links.size();j++){
   const auto& r=net.links[j];
   LANE_CHECK((r.flags&11)==8&&r.len<=5.01&&r.len>.09);
   LANE_CHECK(std::abs(net.nodes[r.a].z-net.nodes[r.b].z)<r.len*.126);
   int forward=0,reverse=0;
   net.outgoing(r.a,[&](int i){if(i==int(j))forward++;});
   net.outgoing(r.b,[&](int i){if(net.links[i].b==r.a)reverse++;});
   LANE_CHECK(forward==1&&!reverse);
  }
 }
 if(terrainOnly)return;
 for(int k:{491610,491611,491612,491613,491614,489535})
  LANE_CHECK(net.links[k].lanes==4&&std::abs(net.links[k].width-12.16)<.01);
 LANE_CHECK(net.links[491606].lanes==2&&net.links[491609].lanes==2);
 for(int j:{16,17,18,19}){
  double width=6.4;int lanes=2;
  LANE_CHECK(net.bindSection(4,-8,296,j,false,width,lanes));
  LANE_CHECK(lanes==(j==16?2:4)&&std::abs(width-(j==16?6.4:12.16))<.01);
 }
 for(int k:{370546,370548,370549,370550,370551,370553,370554,370555,370451,370439})
  LANE_CHECK(net.links[k].lanes==4&&std::abs(net.links[k].width-13.8)<.01);
 for(int j=1;j<=13;j++){
  double width=6.4;int lanes=2;
  LANE_CHECK(net.bindSection(15,0,32,j,false,width,lanes)&&lanes==4&&std::abs(width-13.8)<.01);
 }
 for(int i:{190753,190754,191447})LANE_CHECK(net.links[i].lanes==3&&std::abs(net.links[i].width-9.6)<.01);
 LANE_CHECK(net.links[191241].lanes==1&&net.links[190072].lanes==4);
 for(int j:{1,2}){
  double width=3.2;int lanes=1;
  LANE_CHECK(net.bindSection(-5,3,117,j,true,width,lanes)&&lanes==3&&std::abs(width-9.6)<.01);
  width=3.2;lanes=1;
  LANE_CHECK(net.bindSection(-5,3,106,j,true,width,lanes)&&lanes==1);
 }
 // Reviewed stretches include both directions across a tile boundary.
 for(int k:{318278,318279,318292,674542,674543,674545,251432,251435,302552,424489}){
  const auto& segment=net.links[k];
  LANE_CHECK(segment.lanes==2&&std::abs(segment.width-6.4)<.001);
 }
 // Adjacent wider sections keep their original lane count.
 LANE_CHECK(net.links[318264].lanes==4&&net.links[130523].lanes==4);
 auto pockets=file("PilotPockets.bin");
 LANE_CHECK(pockets.size()==8+2*68);
 for(int index:{0,1,2,3}){
  auto invalid=pockets;
  if(index==0)invalid.pop_back();
  if(index==1)invalid[8]^=1;
  if(index==2)std::memcpy(invalid.data()+8+68,invalid.data()+8,68);
  if(index==3)std::memset(invalid.data()+8+44,0xff,4);
  LANE_CHECK(!net.loadPockets(invalid.data(),invalid.size())&&net.pockets.empty());
 }
 LANE_CHECK(net.loadPockets(pockets.data(),pockets.size()));
 LANE_CHECK(!net.loadPockets(pockets.data(),pockets.size()));
 for(const auto& item:net.pockets){
  const double s=item.orientation==1?item.bar:item.length-item.bar;
  LANE_CHECK(std::abs(item.across(s,3.2*item.orientation)*item.orientation-item.high)<.001);
  LANE_CHECK(std::abs(item.across(s,0.)*item.orientation-item.middle)<.001);
  LANE_CHECK(std::abs(item.across(s,-3.2*item.orientation)*item.orientation-item.low)<.001);
 }
 auto curbs=file("PilotCurbs.bin");
 LANE_CHECK(curbs.size()>70);
 for(int i=0;i<6;i++){
  auto invalid=curbs;
  if(!i)invalid.pop_back();
  if(i==1)invalid[8]^=1;
  if(i==2)invalid[44]^=2;
  if(i==3)std::memset(invalid.data()+64,0xff,4);
  if(i==4)std::memset(invalid.data()+56,0xff,4);
  if(i==5)invalid.push_back(0);
  LANE_CHECK(!net.loadProfiles(invalid.data(),invalid.size())&&net.measuredProfiles.empty());
 }
 LANE_CHECK(net.loadProfiles(curbs.data(),curbs.size())&&net.measuredProfiles.size()>=3);
 LANE_CHECK(!net.loadProfiles(curbs.data(),curbs.size()));
 // The hand-checked carriageway returns to four lanes at both ends.
 // Corrupt headers, endpoints and internal seams must fail atomically.
 const auto priorSize=net.measuredProfiles.size();
 auto split=file("PilotSplits.bin");
 LANE_CHECK(split.size()>640);
 for(int i=0;i<8;i++){
  auto wrong=split;
  if(!i)wrong.pop_back();
  if(i==1)wrong[4]^=1;
  if(i==2)wrong[16]^=1;
  if(i==3)wrong[24]^=1;
  if(i==4)wrong[44]^=1;
  if(i==5)std::memset(wrong.data()+68,0xff,4);
  if(i==6)std::memset(wrong.data()+68+26*12+52,0,4);
  if(i==7)wrong.push_back(1);
  LANE_CHECK(!net.loadSplits(wrong.data(),wrong.size())&&net.measuredProfiles.size()==priorSize&&
             !net.profileFor(318242)&&!net.turnPocket(10,10,7,4));
 }
 LANE_CHECK(net.loadSplits(split.data(),split.size())&&net.measuredProfiles.size()==priorSize+7);
 LANE_CHECK(!net.loadSplits(split.data(),split.size()));
 auto centrePair=net.profileFor(318242);
 LANE_CHECK(centrePair&&centrePair->split&&net.turnPocket(10,10,7,4)==centrePair);
 for(int i=0;i<=100;++i){
  double t=i*.01*centrePair->length;
  LANE_CHECK(centrePair->threeLanes(t));
  LANE_CHECK((net.laneAt(318242,t,1)-net.laneAt(318242,t,2)).size2()<.00001);
  LANE_CHECK((net.laneAt(318241,t,1)-net.laneAt(318241,t,2)).size2()>2.87*2.87);
 }
 // The mesh can be stored in the opposite direction to the link.
 // The lane count and both road edges must reverse together.
 for(int k:{318237,318242,318250}){
  auto forward=*net.profileFor(k),back=forward;
  forward.orientation=1;back.orientation=-1;
  for(double s=.02;s<forward.length;s+=.33){
   LANE_CHECK(forward.threeLanes(s)==back.threeLanes(back.length-s));
   for(double q:{-7.,-5.,-3.45,-1.,0.,1.,6.9}){
    LANE_CHECK(std::abs(forward.across(s,q)+back.across(back.length-s,-q))<1.e-5);
   }
  }
 }
 LANE_CHECK(!net.profileFor(318237)->threeLanes(0.));
 LANE_CHECK(!net.profileFor(318250)->threeLanes(59.));
 for(const auto& profile:net.measuredProfiles){
  int k=profile.approach,l=profile.reverse;
  LANE_CHECK(net.profileFor(k)==&profile);
  LANE_CHECK(l<0||net.profileFor(l)==&profile);
  LANE_CHECK(net.profileMesh.at(profile.part)==size_t(&profile-net.measuredProfiles.data()));
  for(double s=0.;s<profile.length;s+=.48){
   auto dir=net.dir(k);
   XY anchor=net.nodes[net.links[k].a].p+dir*s;
   auto centre=profile.at(s);
   double a=dir.det(net.laneAt(k,s)-anchor);
   double b=dir.det((l<0?net.laneAt(k,s,1):net.laneAt(l,profile.length-s))-anchor);
   if(l<0){
    LANE_CHECK((net.links[k].flags&8)&&k==388802&&!net.profileFor(-1));
    if(s>55.9&&s<71.9)LANE_CHECK(centre.low>-.94&&a>3.9&&b>.75);
   }
   LANE_CHECK(a>centre.middle+1.2&&a<centre.high-1.2);
   LANE_CHECK(b<centre.middle-1.2&&b>centre.low+1.2);
   double p=profile.orientation>0?s:profile.length-s;
   LANE_CHECK(std::abs(profile.orientation*profile.across(p,0.)-centre.middle)<.001);
  }
 }
 LANE_CHECK(!net.loadSections(data.data(),data.size()));
 LANE_CHECK(net.links[262848].lanes==4&&net.links[424640].lanes==2);
 int lanes=3;double width=9.6;
 LANE_CHECK(net.links[522227].lanes==1&&net.links[522228].lanes==3);
 LANE_CHECK(net.bindSection(5,-3,7,9,true,width,lanes)&&lanes==3);
 LANE_CHECK(net.bindSection(5,-3,7,8,true,width,lanes)&&lanes==1&&std::abs(width-3.4)<.01);
 lanes=1;width=3.2;
 LANE_CHECK(!net.bindSection(-8,2,35,1,false,width,lanes));
 LANE_CHECK(net.bindSection(-8,2,35,1,true,width,lanes)&&lanes==4&&std::abs(width-12.8)<.01);
 LANE_CHECK(!net.bindSection(-8,2,35,1,true,width,lanes));
}
