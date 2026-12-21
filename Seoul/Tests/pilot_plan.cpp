// Standalone planner and steering replay. Streamed-world verification runs separately in Unreal.
#include "LaneFixture.h"
#include "PilotDriver.h"
#include <atomic>
#include <iostream>
#include <iomanip>
#include <thread>
#include <mutex>
#include <filesystem>
using namespace SeoulPilot;
namespace fs=std::filesystem;

struct Row{std::string id;XY pin;bool outside;Fix start;};
struct Plan {
 Network net;
 Rules rules;
 Destination city{net,rules};
 std::vector<Row> rows;
 fs::path folder;
 std::unordered_map<std::string,std::unordered_set<int>> rejected;
 void load(){
  base(net);
  auto overlay=file("Connections.bin");
  LANE_CHECK(net.loadConnections(overlay.data(),overlay.size()));
  feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);memorial(net);decks(net);passages(net);sections(net);bars(net);
  auto speeds=file("PilotSpeeds.bin");
  LANE_CHECK(!net.loadSpeeds(speeds.data(),speeds.size()-1));
  LANE_CHECK(net.loadSpeeds(speeds.data(),speeds.size()));
  auto limits=file("PilotRules.bin");
  LANE_CHECK(rules.load(net,limits.data(),limits.size()));
  LANE_CHECK(!rules.load(net,limits.data(),limits.size()-1));
  auto goal=city.snap(campus,25.);
  LANE_CHECK(goal.id>=0);
  goal.s=float(goal.s);
  LANE_CHECK(city.plan(goal));
  std::ifstream stream(folder/"points.txt");
  Row row;
  while(stream>>row.id>>row.pin.x>>row.pin.y>>row.outside)rows.push_back(row);
  LANE_CHECK(rows.size()>=2);
  std::ifstream skip("Reference/Pilot/RejectedStarts.txt");std::string key;int edge;
  while(skip>>key>>edge)rejected[key].insert(edge);
  std::cout<<"Target "<<goal.id<<" way "<<net.links[goal.id].way<<" offset "<<(net.laneAt(goal.id,goal.s)-campus).length()
           <<" reach "<<std::count_if(city.following.begin(),city.following.end(),[](int v){return v!=-2;})<<std::endl;
 }
 void status()const{
  std::ofstream topology(folder/"Status.bin",std::ios::binary);
  for(size_t k=0;k<net.links.size();k++){
   int32_t next=city.following[k];
   if(!rules.accepts(net,int(k)))next=-3;
   topology.write(reinterpret_cast<const char*>(&next),sizeof(next));
  }
  LANE_CHECK(topology.good());
 }
 #include "StartDirections.inl"
 void choose(){
  readLandings();
  std::ofstream flips(folder/"directions.csv");
  flips<<"index,id,previous,selected,crosswalk,estimated_access_m,retraced_m,original_gap_m,new_gap_m\n";
  bool success=true;
  size_t distant=0;
  std::ifstream failed("Reference/Pilot/RejectedAdvances.txt");
  std::unordered_map<std::string,std::unordered_set<int>> noAdvance;
  std::string id;int blocked;
  while(failed>>id>>blocked)noAdvance[id].insert(blocked);
  struct Approach{long long way;XY axis;double radius;};
  std::unordered_map<std::string,Approach> departures;
  std::ifstream reviewed("Reference/Pilot/ReviewedDepartures.txt");
  long long way;double yaw,radius;
  LANE_CHECK(reviewed.good());
  while(reviewed>>id){
   LANE_CHECK(bool(reviewed>>way>>yaw>>radius));
   LANE_CHECK(radius>0.&&radius<=25.&&std::isfinite(yaw)&&!departures.count(id));
   departures[id]={way,{std::cos(yaw),std::sin(yaw)},radius};
  }
  std::ofstream fits(folder/"advanced.csv");
  fits<<"index,id,edge,previous,metres,old_gap,new_gap\n";
  std::ofstream starts(folder/"starts.csv");
  starts<<"index,id,edge,way,offset,x,y,z,heading,gap,outside,route_m,links,signals,path_hash\n"<<std::fixed<<std::setprecision(3);
  std::vector<int> use(net.links.size());
  for(size_t j=0;j<rows.size();j++){
   Row& row=rows[j];
   auto bad=rejected.find(row.id);
   auto permit=[&](int k){return bad==rejected.end()||!bad->second.count(k);};
   auto a=city.departure(row.pin,row.outside?15000.:4500.,permit,j==0?XY{-.0272,-1.}:XY{});
   // A blocked parking point does not invalidate an entire street. Check
   // a second placement 16 m downstream on the same eligible approach.
   // Keep the measured pin intact, and re-test every such move in Unreal.
   if(a.id>=0&&bad!=rejected.end()&&j>1){
    auto keys=std::vector<int>(bad->second.begin(),bad->second.end());
    std::sort(keys.begin(),keys.end());
    for(int k:keys){
     if(noAdvance[row.id].count(k))continue;
     auto b=city.departure(row.pin,4500.,[&](int candidate){return candidate==k;});
     if(b.id<0||net.links[b.id].len-b.s<31.)continue;
     auto moved=b.s+16.;
     if(moved>city.departureLimit(b.id))continue;
     if(b.id==city.end.id&&moved>city.end.s)continue;
     double gap=(rules.position(net,b.id,moved)-row.pin).length();
     double old=(rules.position(net,a.id,a.s)-row.pin).length();
     if(old>gap+3.){
      fits<<j<<','<<row.id<<','<<b.id<<','<<b.s<<','<<moved<<','<<old<<','<<gap<<'\n';
      a={b.id,moved,gap};
     }
    }
   }
   if(j>1)a=beforeJunction(a,row,permit);
   const Fix nearest=a;int crossing=-1;double access=0.,saving=0.;
   if(j>1)a=towardCampus(a,row,permit,crossing,access,saving);
   if(j==1)a=city.end;
   // A newly opened passage may make an outbound carriageway reachable.
   // Retain a reviewed departure only on an eligible nearby game approach.
   // Match a road and forward direction, never an unstable graph index.
   auto review=departures.find(row.id);
   if(review!=departures.end()){
    const auto& pref=review->second;
    auto better=city.departure(row.pin,pref.radius,[&](int k){
     return permit(k)&&net.links[k].way==pref.way&&net.dir(k).dot(pref.axis)>.90;
    });
    LANE_CHECK(better.id>=0);
    a=better;saving=0.;
   }
   // The fitted steering curve is shorter at some tight turns. Verify the
   // first bar using that same curve before admitting a car to the lane.
   if(j>1){
    std::unordered_set<int> tooClose;
    for(int trial=0;a.id>=0;++trial){
     LANE_CHECK(trial<80);
     auto sequence=city.route(a);LANE_CHECK(!sequence.empty());
     double distance=-a.s;
     size_t keep=0;
     for(int edge:sequence){distance+=net.links[edge].len;++keep;if(distance>92.)break;}
     double last=keep==sequence.size()?city.end.s:net.links[sequence[keep-1]].len;
     sequence.resize(keep);
     auto shape=rules.trace(net,sequence,a.s,last);
     if(shape.stops.empty()||shape.stops.front().s>3.2)break;
     double retreat=3.74-shape.stops.front().s;
     if(a.s>retreat+1.){a.s-=retreat;continue;}
     tooClose.emplace(a.id);
     a=city.departure(row.pin,row.outside?15000.:4500.,[&](int k){return !tooClose.count(k)&&permit(k);});
    }
   }
   if(a.id<0){std::cerr<<"No start "<<row.id<<"\n";success=false;continue;}
   if(review!=departures.end()){
    const auto& pref=review->second;
    LANE_CHECK(net.links[a.id].way==pref.way&&net.dir(a.id).dot(pref.axis)>.90);
    LANE_CHECK((rules.position(net,a.id,a.s)-row.pin).length()<=pref.radius);
    departures.erase(review);
   }
   a.s=float(a.s);row.start=a;
   auto ids=city.route(a);
   LANE_CHECK(!ids.empty()&&ids.back()==city.end.id);
   XY loc=rules.position(net,a.id,a.s),u=net.dir(a.id);
   double gap=(loc-row.pin).length(),distance=city.end.s-a.s;
   if(j>1&&saving>0.&&a.id!=nearest.id&&net.links[a.id].a==net.links[nearest.id].b&&net.links[a.id].b==net.links[nearest.id].a){
    flips<<j<<','<<row.id<<','<<nearest.id<<','<<a.id<<','<<crossing<<','<<access<<','<<saving<<','
         <<(rules.position(net,nearest.id,nearest.s)-row.pin).length()<<','<<gap<<'\n';
   }
   if(gap>150.)++distant;
   int lights=0;
   for(size_t t=0;t<ids.size();t++){
    int k=ids[t];
    ++use[k];
    if(t+1<ids.size()){
     distance+=net.links[k].len;
     lights+=net.nodes[net.links[k].b].signal>=0;
    }
   }
   starts<<j<<','<<row.id<<','<<a.id<<','<<net.links[a.id].way<<','<<a.s<<','<<loc.x<<','<<loc.y<<','
         <<net.zAt(a.id,a.s)<<','<<std::atan2(u.y,u.x)<<','<<gap<<','<<row.outside<<','<<distance<<','<<ids.size()<<','<<lights<<','<<itineraryKey(ids)<<'\n';
  }
  LANE_CHECK(success&&departures.empty());
  std::ofstream tree(folder/"tree.csv");
  tree<<"edge,next,uses\n";
  for(int i=0;i<int(use.size());i++)if(use[i])tree<<i<<','<<city.following[i]<<','<<use[i]<<'\n';
  std::cout<<"Origins "<<rows.size()<<" gap >150m "<<distant<<" unique edges "
           <<std::count_if(use.begin(),use.end(),[](int v){return v>0;})<<std::endl;
  std::ofstream out(folder/"PilotStarts.bin",std::ios::binary);
  auto put=[&](auto v){out.write(reinterpret_cast<const char*>(&v),sizeof(v));};
  put(int32_t(0x31544C50));put(int32_t(rows.size()));put(int32_t(city.end.id));put(float(city.end.s));
  for(auto& row:rows){put(int32_t(row.start.id));put(float(row.start.s));put(float(row.pin.x));put(float(row.pin.y));}
  out.close();LANE_CHECK(out.good());
 }
 void read(){
  Catalog disk;
  auto bytes=file("PilotStarts.bin");
  LANE_CHECK(disk.load(net,rules,bytes.data(),bytes.size())&&disk.points.size()==rows.size());
  LANE_CHECK(!disk.load(net,rules,bytes.data(),bytes.size()-1));
  LANE_CHECK(disk.goal.id==city.end.id&&disk.goal.s==city.end.s);
  for(size_t k=0;k<rows.size();k++){
   LANE_CHECK((disk.points[k].pin-rows[k].pin).length()<.006);
   rows[k].start=disk.points[k].road;
   LANE_CHECK(city.reachable(rows[k].start.id));
  }
 }
 // Evaluate the exact fallback used by the game with each registered
 // stripe held out. No timing or geometry is adjusted by this check.
 void auditModels(){
  std::ofstream test(folder/"BarMethods.csv");
  test<<"edge,group,basic_m,queue_m,line_m,method,nominal_m,upstream,cross_right,cross_left,near_m\n"<<std::fixed<<std::setprecision(3);
  decltype(net.stopBars) registered;
  registered.swap(net.stopBars);
  int adjusted=0,measured=0,overlap=0;
  for(int k=0;k<int(net.links.size());++k){
   int group=net.nodes[net.links[k].b].signal;
   if(group<0)continue;
   auto bar=registered.find(k);
   double width=net.basicBar(k),queue=net.queueBar(k);
   auto section=net.acrossStreet(k);
   bool wide=section.right>=0;
   bool acute=!wide&&queue>width+.001;
   if(wide)LANE_CHECK(std::abs(section.stop-queue)<.001);
   double active=queue;
   int first=k;
   const char* evidence=wide?"cross street":acute?"acute fork":"width";
   test<<k<<","<<group<<","<<width<<","<<queue<<",";
   if(bar!=registered.end()){
    const auto& line=bar->second;
    active=line.setback;
    first=line.upstream;
    if(line.mark>=0){test<<line.setback;evidence="paint";++measured;if(acute)++overlap;}
    else evidence=net.crossingEstimate(line.mark)?"crossing":"lane end";
   }else if(acute)++adjusted;
   test<<","<<evidence<<","<<active<<","<<first;
   if(wide)test<<","<<section.right<<","<<section.left<<","<<section.limit;
   else test<<",,,";
   test<<"\n";
  }
  registered.swap(net.stopBars);
  LANE_CHECK(test.good()&&measured>0);
  std::cout<<"Signal approaches: "<<measured<<" registered, "<<adjusted<<" wide holds, "<<overlap<<" overlapping stripes\n";
 }
 void auditBars(){
  auditModels();
  std::ofstream scan(folder/"BarCheck.csv");
  scan<<"index,id,first_m,bars,painted,first_mark\n"<<std::fixed<<std::setprecision(3);
  int early=0,references=0,paint=0;
  for(size_t i=0;i<rows.size();i++){
   auto a=rows[i].start;
   auto ids=city.route(a);LANE_CHECK(!ids.empty());
   auto path=rules.trace(net,ids,a.s,city.end.s);
   auto& list=path.stops;
   LANE_CHECK(std::is_sorted(list.begin(),list.end(),[](auto a,auto b){return a.s<b.s;}));
   double first=list.empty()?-1.:list.front().s;
   int actual=0;
   for(const auto& item:list)actual+=item.mark>=0;
   if(first>=0.&&first<2.6)early++;
   references+=int(list.size());paint+=actual;
   scan<<i<<','<<rows[i].id<<','<<first<<','<<list.size()<<','<<actual<<','<<(list.empty()?-1:list.front().mark)<<'\n';
  }
  LANE_CHECK(scan.good());
  std::cout<<"Close starts "<<early<<" painted "<<paint<<" of "<<references<<std::endl;
 }
 #include "TurnAudit.inl"
 #include "GuideAudit.inl"
 #include "PilotBends.inl"
 int simulate(int from,int to,int workers){
  std::ofstream out(folder/("motion-"+std::to_string(from)+"-"+std::to_string(to)+".csv"));
  out<<"index,id,result,edge,x,y,remaining,peak,driven,seconds,gap\n"<<std::fixed<<std::setprecision(3);
  int failures=0;
  std::mutex guard;std::atomic_int cursor{from};
  std::vector<std::thread> pool;
  auto worker=[&](){
   for(int j=cursor++;j<to;j=cursor++){
    auto& row=rows[j];auto a=row.start;
    auto sequence=city.route(a);LANE_CHECK(!sequence.empty());
    auto path=rules.trace(net,sequence,a.s,city.end.s);
    XY p=rules.position(net,a.id,a.s),u=net.dir(a.id);
    Hongdae::Motion car;car.metropolitan=true;car.x=p.x;car.y=p.y;car.heading=std::atan2(u.y,u.x);
    Controller controller;controller.begin(net,path);
    XY goal=net.laneAt(city.end.id,city.end.s);
    bool local=path.length()<2.5&&(p-goal).length()<3.6;
    constexpr double dt=.08;
    const char* outcome=local?"local":"timeout";
    int timeout=0;
    while(!local&&controller.duration<80.+path.length()*.52){
     auto keys=controller.command(car,path,{},dt);
     if(controller.arrived){outcome="arrived";break;}
     if(controller.offPath){outcome="off_path";break;}
     car.Step(dt,keys,[](double,double){return true;});
     XY next{car.x,car.y};double delta=(next-p).length();
     controller.metres+=delta;p=next;
     timeout=delta<.00001?timeout+1:0;
     if(timeout>30){outcome="stalled";break;}
    }
    std::lock_guard<std::mutex> lock(guard);
    if(!local&&!controller.arrived)++failures;
    out<<j<<','<<row.id<<','<<outcome<<','<<controller.edge<<','<<p.x<<','<<p.y<<','<<controller.remaining<<','
       <<controller.peak<<','<<controller.metres<<','<<controller.duration<<','<<(goal-p).length()<<'\n';
    if((j-from)%250==0)out.flush();
   }
  };
  for(int j=0;j<workers;j++)pool.emplace_back(worker);
  for(auto& w:pool)w.join();
  LANE_CHECK(out.good());
  std::cout<<"Kinematic only. Failures "<<failures<<std::endl;
  return failures?1:0;
 }
};
int main(int argc,char** argv){
 if(argc<3)return 2;
 Plan p;p.folder=argv[2];p.load();
 if(std::string(argv[1])=="turnarounds"){p.read();p.compareReversals();return 0;}
 if(std::string(argv[1])=="topology"){p.status();return 0;}
 if(std::string(argv[1])=="prepare"){p.choose();return 0;}
 if(std::string(argv[1])=="guidance"){p.read();p.compareGuidance();return 0;}
 if(std::string(argv[1])=="corridors"){p.read();p.compareThrough();return 0;}
 if(std::string(argv[1])=="models"){p.auditModels();return 0;}
 if(std::string(argv[1])=="bars"){p.read();p.auditBars();return 0;}
 if(std::string(argv[1])=="tangents"&&argc==5){p.read();p.sweepFits(argv[3],argv[4]);return 0;}
 if(std::string(argv[1])=="swing"&&argc==5){p.read();p.swingCases(argv[3],argv[4]);return 0;}
 if(std::string(argv[1])=="sweep"&&argc==5){p.read();p.sweepCorners(argv[3],argv[4]);return 0;}
 if(std::string(argv[1])=="bends"&&argc==5){p.read();p.compareCorners(argv[3],argv[4]);return 0;}
 if(std::string(argv[1])!="kinematics")return 2;
 p.read();int from=argc>3?std::stoi(argv[3]):0;
 int to=argc>4?std::stoi(argv[4]):int(p.rows.size());
 if(from<0||to<=from||to>int(p.rows.size()))return 2;
 return p.simulate(from,to,argc>5?std::clamp(std::stoi(argv[5]),1,8):4);
}
