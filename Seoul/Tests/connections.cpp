// Replay the production lane graph, the earlier survey and the corridor patch.
// Build on macOS with ./VerifyConnections.command. No network access required.
#include "LaneFixture.h"
#include "CoveredFixture.h"
#include "PilotDriver.h"
// At a portal the two end planes must agree even out near the shoulder.
// A bisector mismatch can pass all the centreline and midpoint probes yet
// lose a wheel between the tunnel and the first sloping segment.
static void overheadChecks(const RoadLevels::Map& levels){
 // A lower pedestrian or driver must stay under the roof, while an
 // actor approaching the upper path can walk up a continuous incline.
 assert(!RoadLevels::Map::linkedUpper(2.,7.6));
 assert(!RoadLevels::Map::linkedUpper(2.,2.87));
 assert(RoadLevels::Map::linkedUpper(7.3,7.7));
 assert(RoadLevels::Map::linkedUpper(0.,7.7,true));
 assert(!RoadLevels::Map::linkedUpper(5.,std::numeric_limits<double>::infinity(),true));
 // None of the vertices of this wall is inside the driving space.
 // Its triangle spans both lanes with a slope and a lateral offset.
 using namespace RoadLevels;
 Strip room;room.kind=Rail;room.half=3.2;room.edge=3.82;
 room.samples={{{0.,0.},{0.,1.},3.,0.},{{9.,0.},{0.,1.},3.9,9.}};
 TestPoint probe;
 TestPoint wall[]={{{4.,-9.},1.},{{4.,9.},1.},{{4.,1.},12.}};
 assert(crossesBore(room,1,wall,probe));
 assert(probe.p.x==4.&&std::abs(probe.p.y)<room.half&&probe.z>3.7&&probe.z<7.4);
 for(auto& p:wall)p.p.x+=6.;
 assert(!crossesBore(room,1,wall,probe));
 for(auto& p:wall){p.p.x-=6.;p.z+=8.;}
 assert(!crossesBore(room,1,wall,probe));
 TestPoint road[]={{{0.,-5.},3.137},{{9.,-5.},4.037},{{5.,7.},3.637}};
 assert(!crossesBore(room,1,road,probe));
 double minimum=1.e9;
 auto sample=fixtureTerrain();
 int hits=0;
 for(const auto& path:SeoulCrests::crossings){
  const auto& strip=levels.strips.at(path.strip);
  assert(path.way==strip.way&&strip.kind==Rail);
  assert(&path==SeoulCrests::lookup(path.x,path.y,path.road));
  for(const auto& p:strip.samples){
   auto cap=levels.roofAt(path.strip,p.p,sample(p.p));
   minimum=std::min(minimum,cap.level-p.z-.137);
   assert(cap.level>=p.z+.137+strip.headroom()+1.08);
   auto far=p.p+p.n*(strip.edge+35.);
   double elevation=sample(far);
   // At a bend, measure the actual nearest point on the strip.
   bool nearby=false;
   for(auto& s:strip.samples)if((far-s.p).length()<strip.edge+29.)nearby=true;
   if(!nearby)assert(levels.roofAt(path.strip,far,elevation).level==elevation);
   ++hits;
  }
 }
 for(const auto& bay:SeoulCrests::bays){
  XY p{bay.east,bay.south};
  assert(SeoulCrests::parking(p.x,p.y));
  auto slab=levels.roofAt(425,p,sample(p));
  assert(slab.level>sample(p)+1.2);
  auto lane=levels.find(p,slab.level-5.64,1.25,1.5);
  assert(lane.road&&lane.strip==425&&slab.level-lane.level>5.57);
 }
 assert(levels.bankAboveBore({-10500.,870.},-27.976,-31.724)==-27.976);
 assert(levels.bankAboveBore({-10500.,870.},-32.,-33.)==-33.);
 printf("Checked %d path and service deck samples, minimum %.3f m above lower pavement.\n",hits,minimum);
}
static void portalJoints(const RoadLevels::Map& map){
 size_t ties=0,contacts=0;
 for(size_t i=421;i<435;++i)for(size_t j=i+1;j<435;++j){
  const auto& first=map.strips[i];const auto& second=map.strips[j];
  for(int a=0;a<2;++a)for(int b=0;b<2;++b){
   const auto& l=a?first.samples.back():first.samples.front();
   const auto& r=b?second.samples.back():second.samples.front();
   if((l.p-r.p).length()>.002)continue;
   ++ties;
   assert(std::abs(l.z-r.z)<.002);
   assert((l.n-r.n*(a==b?-1.:1.)).length()<.0001);
   const XY tangent{l.n.y,-l.n.x};
   const double width=std::min(first.half,second.half);
   const int lanes=std::max(first.lanes,second.lanes);
   for(int lane=0;lane<lanes;++lane){
    double offset=width*((2.*lane+1.)/lanes-1.);
    for(int q=-6;q<=6;++q)for(double tyre:{-.79,0.,.79}){
     auto p=l.p+l.n*(offset+tyre)+tangent*(q*.01);
     auto contact=map.find(p,l.z);
     assert(contact.inside(tyre==0.?.92:.12));
     assert(contact.road==&first||contact.road==&second);
     assert(std::abs(contact.level-l.z)<.09);
     ++contacts;
    }
   }
  }
 }
 assert(ties==6&&contacts>700);
 printf("Checked %zu bidirectional portal ties at %zu centre, nose and wheel positions.\n",ties,contacts);
}
struct Trip{XY start,dir,goal;double h;};
static std::array<Trip,3> trips{{
 {{17.10,-71.},{-.0272,-1.},{-3533.,1541.6},.137},
 {{-3510.,1561.},{1.,-.055},{-27.,-128.5},-13.8},
 {{-237.29,-197.98},{cos(-2.945),sin(-2.945)},{-3533.,1541.6},.137}
}};
static Path follow(const Network& net,int test,int stage,std::ostream* data,const SeoulPilot::Destination* plan=nullptr){
 const bool patched=stage!=0;
 const Trip& trip=trips.at(test);
 auto a=net.snap(trip.start,trip.dir.unit(),100.,trip.h,patched);
 auto b=net.snap(trip.goal,{},135.,-5000.,patched);
 std::vector<int> ids;
 if(plan){
  a=plan->snap(trip.start,24.,trip.dir.unit(),trip.h);
  b=plan->end;
  assert(a.id>=0&&b.id>=0);
  ids=plan->route(a);
 }else{
  assert(a.id>=0&&b.id>=0);
  ids=net.connect(a,b,patched);
 }
 assert(!ids.empty());
 Path line=plan?plan->rules.trace(net,ids,a.s,b.s):net.trace(ids,a.s,b.s);
 int bridges=0,covered=0,buses=0,last=-1;
 std::unordered_set<uint64_t> ways;
 for(int id:ids){
  const auto& link=net.links[id];
  if(last!=-1)assert(net.movement(last,id));
  last=id;
  bridges+=bool(link.flags&2);covered+=bool(link.flags&Network::coveredFlag);
  buses+=bool(link.flags&Network::busOnlyFlag);
  ways.insert(link.way);
 }
 if(data){
  for(double s=0;s<line.length()+4.;s+=4.){
   auto v=line.at(std::min(s,line.length()));const auto& edge=net.links[v.id];
   *data<<test<<','<<stage<<','<<v.s<<','<<v.p.x<<','<<v.p.y<<','<<v.z<<','<<edge.way<<','<<edge.flags<<'\n';
  }
 }
 if(patched){
  assert(covered>195&&bridges>165&&!buses&&line.length()>3980&&line.length()<4400);
  auto hints=guidance(net,line);
  int entries=0,exits=0,forks=0;
  for(auto& hint:hints){
   if(hint.action==Direction::Enter)++entries;
   else if(hint.action==Direction::Leave)++exits;
   else ++forks;
  }
  assert(entries>=3&&exits==4&&forks>=3);
  assert(ways.count(test==1?99364608:204778128));
  assert(ways.count(test==1?825346355:99364603));
  assert(ways.count(test==1?338082907:204778122));
  assert(ways.count(test==1?825346359:78594888)||ways.count(test==1?1497011731:1497011739));
  assert((line.track.back().p-trip.goal).length()<3.);
 }else assert(!covered);
 printf("trip %d  %s  %.1f metres  %zu directed segments  %d covered  %d on bridges\n",test,stage==2?"citywide":patched?"restored":"earlier ",line.length(),ids.size(),covered,bridges);
 return line;
}
// The old indices back the city shortcut menu. Check both directions
// between each pair, now using the exact car routing and patched lanes.
static void cityRoutes(const Network& net){
 std::vector<Fix> points;
 std::ifstream input("Content/Metro/index.txt");assert(input);
 std::string row;
 while(std::getline(input,row)){
  std::istringstream in(row);std::string name;std::getline(in,name,'|');
  XY p;double heading;char separator;in>>p.x>>separator>>p.y>>separator>>heading;
  assert(in);
  points.push_back(net.snap(p,{std::cos(heading),std::sin(heading)},200.,-5000.,true));
  assert(points.back().id>=0);
 }
 assert(points.size()==32);
 for(auto& t:trips)points.push_back(net.snap(t.start,t.dir.unit(),100.,t.h,true));
 points.push_back(net.snap(trips[0].goal,{},135.,-5000.,true));
 points.push_back(net.snap(trips[1].goal,{},135.,-5000.,true));
 int count=0,patched=0;
 for(size_t i=0;i<points.size();++i)for(size_t j=0;j<points.size();++j)if(i!=j){
  auto a=points[i],b=points[j];auto ids=net.connect(a,b,true);
  if(ids.empty())fprintf(stderr,"Missing car route from %zu to %zu\n",i,j);
  assert(!ids.empty()&&ids.front()==a.id&&ids.back()==b.id);
  bool changed=false;
  int previous=-1;
  for(int id:ids){
   if(previous>=0)assert(net.movement(previous,id));
   auto& edge=net.links.at(id);
   assert(!(edge.flags&Network::busOnlyFlag));
   changed|=bool(edge.flags&Network::gradedFlag);
   previous=id;
  }
  patched+=changed;
  ++count;
 }
 assert(count==1332&&patched>0);
 printf("Checked %d ordered car routes across 32 existing and five corridor anchors, %d use graded sections.\n",count,patched);
}
int main(int argc,char** argv){
 Network net;
 base(net);
 std::ofstream trace;
 if(argc==2){
  trace.open(argv[1]);assert(trace);
  trace<<"trip,patched,m,x,y,z,way,flags\n";
  trace.precision(10);
 }
 auto write=argc==2?&trace:nullptr;
 std::array<double,3> before{};
 for(int i=0;i<3;i++)before[i]=follow(net,i,false,write).length();
 const int oldN=int(net.nodes.size()),oldM=int(net.links.size());
 assert(oldN==341065&&oldM==683589);
 auto overlay=file("Connections.bin");
 assert(!net.loadConnections(overlay.data(),overlay.size()-3));
 assert(int(net.nodes.size())==oldN&&int(net.links.size())==oldM);
 assert(net.loadConnections(overlay.data(),overlay.size()));
 assert(!net.loadConnections(overlay.data(),overlay.size()));
 assert(int(net.nodes.size())==oldN+2452&&int(net.links.size())==oldM+2884);
 assert(!net.movement(65329,63715)&&!net.movement(65749,63714));
 auto bus=std::count_if(net.links.begin(),net.links.end(),[](auto& e){return e.flags&Network::busOnlyFlag;});
 assert(bus==2211);
 for(int i=0;i<3;i++){
  auto after=follow(net,i,true,write);
  assert(before[i]>after.length()+500.);
 }
 cityRoutes(net);
 RoadLevels::Map map;
 auto grades=file("GradedRoads.bin");
 assert(!map.load(grades.data(),grades.size()-7));
 assert(map.load(grades.data(),grades.size()));
 assert(!map.load(grades.data(),grades.size()-1));
 assert(map.strips.size()==48);
 size_t lanes=0,covers=0,ranges=0,cells=0;
 for(const auto& entry:map.tiles){
  const auto& t=entry.second;
  ranges+=t.ranges.size();cells+=t.cut.size();
  for(auto& item:t.ranges)assert(t.replaced(item.road,item.first)&&t.replaced(item.road,item.last));
 }
 // In an isolated bore, a root on the roof or remote hillside must be retained.
 RoadLevels::Map fixture;
 fixture.strips.emplace_back();
 fixture.strips.back().kind=RoadLevels::Rail;
 fixture.strips.back().edge=4.2;
 fixture.strips.back().samples.resize(2);
 fixture.strips.back().samples.front().p={-4.,0.};
 fixture.strips.back().samples.back().p={4.,0.};
 fixture.bins[fixture.id(0,0)].push_back({0,1});
 assert(fixture.clipsBore({1.,4.},2.,.6,12.));
 assert(fixture.clipsBore({1.,6.},.3,2.5,8.));
 assert(!fixture.clipsBore({1.,.2},5.4,.6,12.));
 assert(!fixture.clipsBore({1.,.2},-12.,.6,3.));
 assert(!fixture.clipsBore({1.,11.},1.,3.,12.));
 for(auto& strip:map.strips){
  if(strip.covered())++covers;
  for(size_t j=1;j<strip.samples.size();j++){
   const auto& a=strip.samples[j-1];const auto& b=strip.samples[j];
   for(int lane=0;lane<strip.lanes;lane++){
    ++lanes;
    auto p=(a.p+b.p)*.5+(a.n+b.n)*.5*(strip.half*((2.*lane+1.)/strip.lanes-1.));
    double z=(a.z+b.z)*.5;
    auto h=map.find(p,z);
    assert(h.inside(.92)&&std::abs(h.level-z)<.30);
    if(strip.covered()){
     assert(map.clipsBore(p,z,.3,4.));
     auto upper=map.find(p,z+5.);
     assert(!upper.road||upper.road!=h.road);
    }
   }
  }
 }
 std::vector<int> seen(net.links.size());
 for(int k=0;k<int(net.nodes.size());k++)net.outgoing(k,[&](int j){
  assert(net.links[j].a==k);++seen.at(j);
 });
 assert(std::count(seen.begin(),seen.end(),1)==int(seen.size()));
 std::array<std::vector<std::vector<int>>,2> adjacency;
 for(auto& direction:adjacency)direction.resize(net.nodes.size()-oldN+1);
 auto key=[&](int j){return std::max(0,j-oldN+1);};
 int blocked=0,checked=0,reroutes=0;
 for(int j=oldM;j<int(net.links.size());++j){
  auto& e=net.links.at(j);assert(e.flags&Network::gradedFlag);
  adjacency[0].at(key(e.a)).push_back(key(e.b));
  adjacency[1].at(key(e.b)).push_back(key(e.a));
  auto at=net.laneAt(j,e.len*.5);
  auto h=map.find(at,net.zAt(j,e.len*.5));
  assert(h.inside(.90));
  if(e.flags&Network::coveredFlag)net.outgoing(e.b,[&](int k){
   if(net.links[k].b==e.a){
    assert(!net.movement(j,k));++blocked;
    // Set the target in the opposing lane. GPS must leave the covered
    // section and come back through a legal entrance instead of reversing.
    auto around=net.connect({j,e.len*.5},{k,net.links[k].len*.5},true);
    assert(around.size()>2&&around.front()==j&&around.back()==k);
    bool outside=false;
    for(size_t t=1;t<around.size();++t){
     assert(net.movement(around[t-1],around[t]));
     if(!(net.links[around[t]].flags&Network::coveredFlag))outside=true;
    }
    assert(outside);++reroutes;
   }
  });
  if(j%19==0){
   auto path=net.cruise(j,1234u,550.);
   for(size_t i=1;i<path.size();i++){
    assert(net.movement(path[i-1],path[i]));
    assert(!(net.links[path[i]].flags&Network::busOnlyFlag));
   }
   ++checked;
  }
 }
 for(auto& adj:adjacency){
  std::vector<bool> found(adj.size());std::vector<int> queue{0};found[0]=true;
  for(size_t i=0;i<queue.size();i++)for(int dest:adj.at(queue[i]))if(!found.at(dest)){
   found[dest]=true;queue.push_back(dest);
  }
  assert(queue.size()==adj.size());
 }
 assert(reroutes==blocked);
 assert(blocked>50&&checked>100&&lanes==4248&&covers==7&&ranges==53&&cells==526);
 printf("Verified %zu passages, %zu lane samples, %d traffic plans, %d forbidden reversals, %zu replaced ranges and %zu terrain cells.\n",
        covers,lanes,checked,blocked,ranges,cells);
 // Keep both historical comparisons. Replay the same trips on the complete
 // city graph independently of Unreal, including the final lane geometry.
 feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);
 RoadLevels::Map current;
 memorial(net);decks(net);passages(net,&current);sections(net,&current);bars(net);
 auto sample=fixtureTerrain();
 accessTests(net,current);
 for(const auto& m:SeoulRoads::Terminal::meshes){
  double a=0.,b=0.;
  assert(SeoulRoads::Terminal::heightAt(m.road,m.segment,m.a,m.b,a,b)==m.way);
  assert(std::abs(net.nodes[m.from].z-a)<.00001&&std::abs(net.nodes[m.to].z-b)<.00001);
  assert(SeoulRoads::Terminal::heightAt(m.road,m.segment,m.a+SeoulRoads::XY{.03,0.},
         m.b,a,b)==SeoulRoads::Terminal::Mismatch);
 }
 current.bankFit=true;
 current.prepareLandings(sample);
 assert(current.strips.size()==435&&current.landings.size()==117);
 portalJoints(current);
 overheadChecks(current);
 // Predict the probe count and separated levels directly from lane strips and DEM.
 // Runtime additionally checks actual collision, GPS, wheel contacts and roof heights.
 size_t surveyed=0;
 int high=0,low=0,roof=0;
 for(size_t i=0;i<current.strips.size();++i){
  const auto& strip=current.strips[i];
  assert(strip.samples.size()>=2&&strip.lanes>0);
  surveyed+=(strip.samples.size()-1)*strip.lanes;
  for(size_t j=1;j<strip.samples.size();++j){
   auto& a=strip.samples[j-1];
   auto& b=strip.samples[j];
   auto point=(a.p+b.p)*.5;
   double dz=current.joinTerrain(point,sample(point))-(a.z+b.z)*.5;
   if(strip.kind!=RoadLevels::Open){
    high+=dz>3.;
    low+=dz< -3.;
   }
   if(strip.covered()&&dz>3.+.137)++roof;
  }
  if(i==47)printf("ROAD_CORE %zu positions %zu ends %d above %d below\n",surveyed,surveyed*2,high,low);
 }
 printf("Independent sweep %zu positions %zu ends %d above %d high %d low\n",surveyed,surveyed*2,roof,high,low);
 auto speeds=file("PilotSpeeds.bin");
 assert(net.loadSpeeds(speeds.data(),speeds.size()));
 // Includes the stadium through lanes, added ramps and the Insu tunnel.
 // These totals also match the packed graph independently used for the origin tests.
 assert(net.links.size()==714016&&net.nodes.size()==368646&&net.hiddenTraces()==91);
 SeoulPilot::Rules rules;
 auto limits=file("PilotRules.bin");
 assert(rules.load(net,limits.data(),limits.size()));
 auto hazards=file("PilotTraffic.bin");
 assert(hazards.size()==net.links.size());
 rules.trafficMasks.assign(hazards.begin(),hazards.end());
 SeoulPilot::Destination campus(net,rules);
 auto gate=campus.snap(SeoulPilot::campus,25.);
 gate.s=float(gate.s);
 assert(campus.plan(gate));
 SeoulPilot::Destination palace(net,rules,&campus);
 assert(palace.plan(campus.snap(trips[1].goal,135.,{},-5000.,true)));
 for(int i=0;i<3;i++){
  auto now=follow(net,i,2,write,i==1?&palace:&campus);
  assert(before[i]>now.length()+500.);
 }
 cityRoutes(net);
 return 0;
}
