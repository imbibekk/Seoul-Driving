#pragma once
#include "CityRoutes.h"
#include <unordered_set>

// Directed edge states keep two turn approaches to the same junction distinct.
// An edge is only usable when the source geometry and access check both passed.
namespace SeoulPilot {
using SeoulRoads::Network;
using SeoulRoads::XY;
using SeoulRoads::Fix;
using SeoulRoads::Path;
constexpr XY campus{-3533.,1541.6};
constexpr XY palace{17.1,-71.};
inline uint64_t pairId(int a,int b){return (uint64_t(uint32_t(a))<<32)|uint32_t(b);}
// Compare the ordered, directed road sequence in Unreal with the exported plan.
inline uint64_t itineraryKey(const std::vector<int>& path){
 uint64_t code=14695981039346656037ULL;
 for(int k:path)code=(code^uint64_t(k))*1099511628211ULL;
 return code;
}
enum Key : uint8_t {Excluded=1, WrongWay=2, Major=4, Local=8, Through=16, Unverified=32, NoStart=64, Clearance=128};

struct Rules {
 // Filled after applying the city road classes. No changes to access or turns.
 std::vector<uint8_t> motorApproach;
 struct Band{
  double begin,end,delta;
  // Optional measured transition length in a short alley. Binary
  // records use the original long approach unless the fit is updated.
  double blend=0.;
 };
 std::unordered_map<int,std::vector<Band>> bands;
 struct Sequence{bool only;std::vector<uint64_t> via,to;};
 std::unordered_map<uint64_t,double> cornerShift;
 // Advance an offset before the short entry to a compound bend. The
 // clearance fit is keyed by directed movement, never by an origin or a car.
 std::unordered_map<uint64_t,double> cornerLead;
 // Some very tight turns need different approach and departure tangents.
 std::unordered_map<uint64_t,std::pair<double,double>> cornerFit;
 std::unordered_map<int,std::pair<double,double>> throughLane;
 std::unordered_set<int> throughApproach;
 struct JunctionGuide{int out;XY approach,exit;};
 std::unordered_map<int,std::vector<JunctionGuide>> guidance;
 // Bit i means that variant i+1 intersects a measured obstruction. Cruise
 // traffic merges to the feasible lane before this segment. No restrictions
 // on routing, turn costs or player spawn selection are derived from this.
 std::vector<uint8_t> trafficMasks;
 // Straight road widenings where a blocked variant has to merge
 // before its centre shifts across multiple lanes at the joint.
 std::unordered_set<uint64_t> mergeGuides;
 bool mergeRequired(int id,unsigned lane)const{
  return lane>=1&&lane<=6&&id>=0&&size_t(id)<trafficMasks.size()&&(trafficMasks[id]&(1u<<(lane-1)));
 }
 std::vector<uint8_t> properties;
 std::unordered_set<uint64_t> banned;
 std::unordered_map<uint64_t,std::vector<Sequence>> chains;
 // These pairs of carriageways straddle a measured intersection. The
 // table never grants or denies access. Costs apply only to a short
 // reversal through the same junction, not an ordinary left or a block.
 std::unordered_map<int,std::vector<std::pair<int,int>>> turnbacks;
 template<class Next> double turnbackCost(const Network& net,int a,int b,Next next)const{
  auto found=turnbacks.find(a);
  if(found==turnbacks.end())return 0.;
  const auto u=net.dir(a),v=net.dir(b);
  if(u.dot(v)>.80||u.det(v)>-.45)return 0.;
  double length=0.;
  for(int k=b,hops=0;k>=0&&length<=46.&&hops<14;k=next(k),++hops){
   const auto& link=net.links[k];
   if(link.flags&(2|32|64|128))return 0.;
   if(k!=b){
    for(auto [edge,weight]:found->second)if(edge==k)return weight;
   }
   length+=link.len;
  }
  return 0.;
 }
 #include "PilotChannel.inl"
 bool load(const Network& net,const uint8_t* bytes,size_t size){
  if(!bytes||size<20)return false;
  size_t pos=0;
  auto u32=[&](){uint32_t v;std::memcpy(&v,bytes+pos,4);pos+=4;return v;};
  auto u64=[&](){uint64_t v;std::memcpy(&v,bytes+pos,8);pos+=8;return v;};
  auto magic=u32(),n=u32(),m=u32(),c=u32(),bandsCount=u32();
  if((magic!=0x32524C50&&magic!=0x33524C50&&magic!=0x34524C50&&magic!=0x35524C50&&magic!=0x36524C50&&magic!=0x37524C50&&magic!=0x38524C50&&magic!=0x39524C50&&magic!=0x41524C50)||n!=net.links.size()||m>200000||c>10000||bandsCount>600000||size<20u+n+8u*m+16u*bandsCount)return false;
  Rules next;
  next.properties.assign(bytes+pos,bytes+pos+n);pos+=n;
  for(uint32_t i=0;i<m;i++){
   auto a=u32(),b=u32();
   if(a>=n||b>=n||net.links[a].b!=net.links[b].a)return false;
   next.banned.insert(pairId(int(a),int(b)));
  }
  for(uint32_t i=0;i<c;i++){
   if(size-pos<16)return false;
   auto only=u32(),f=u32(),v=u32(),t=u32();
   if(only>1||!f||!v||!t||f>32||v>64||t>32||size-pos<8u*(f+v+t))return false;
   std::vector<uint64_t> from;
   Sequence r{only==1,{},{}};
   for(uint32_t j=0;j<f;j++)from.push_back(u64());
   for(uint32_t j=0;j<v;j++)r.via.push_back(u64());
   for(uint32_t j=0;j<t;j++)r.to.push_back(u64());
   for(auto w:from)next.chains[w].push_back(r);
  }
  if(size-pos<16u*bandsCount)return false;
  auto real=[&](){float v;std::memcpy(&v,bytes+pos,4);pos+=4;return double(v);};
  for(uint32_t i=0;i<bandsCount;i++){
   int k=int(u32());double a=real(),b=real(),amount=real();
   if(k<0||k>=int(n)||!(a>=0&&b>a&&b<=net.links[k].len+.01&&std::abs(amount)<=net.links[k].width))return false;
   next.bands[k].push_back({a,b,amount});
  }
  if(magic>=0x33524C50){
   if(size-pos<4)return false;
   uint32_t count=u32();
   if(count>200000||size-pos<(magic>=0x35524C50?16u:12u)*count)return false;
   for(uint32_t j=0;j<count;++j){
    uint32_t a=u32(),b=u32();double offset=real();
    if(a>=n||b>=n||net.links[a].b!=net.links[b].a||!(std::abs(offset)<=2.11)||
       !next.cornerShift.emplace(pairId(int(a),int(b)),offset).second)return false;
    if(magic>=0x35524C50){
     double lead=real();
     if(!(lead>=0.&&lead<=10.))return false;
     if(lead>0.){
      if(std::abs(offset)>1.4||lead<1.||net.links[a].len>8.||
         net.dir(a).dot(net.dir(b))>.73||((net.links[a].flags|net.links[b].flags)&
           (Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag|2)))return false;
      next.cornerLead.emplace(pairId(int(a),int(b)),lead);
     }
    }
   }
  }
  if(magic>=0x34524C50){
   if(size-pos<4)return false;
   uint32_t count=u32();
   if(count>50000||size-pos<24u*count)return false;
   auto usable=[&](uint32_t k,XY point){
    if(k>=n||!(std::abs(point.x)<40000.&&std::abs(point.y)<40000.))return false;
    const auto& link=net.links[k];
    if(link.flags&(Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag|2))return false;
    auto d=point-net.nodes[link.a].p,u=net.dir(k);
    double x=d.dot(u),y=u.det(d);
    return x>=-1.52&&x<=link.len+1.52&&std::abs(y)<=link.width*.5-1.22&&((link.flags&8)||y>=1.22);
   };
   std::unordered_set<uint64_t> movements;
   for(uint32_t j=0;j<count;++j){
    auto k=u32(),h=u32();XY f{real(),real()},g{real(),real()};
    if(k==h||!usable(k,f)||!usable(h,g)||!movements.insert(pairId(k,h)).second)return false;
    next.guidance[int(k)].push_back({int(h),f,g});
   }
  }
  if(magic>=0x38524C50){
   if(size-pos<4)return false;
   uint32_t count=u32();
   if(count<1||count>50000||size-pos<16u*count)return false;
   for(uint32_t i=0;i<count;++i){
    uint32_t a=u32(),b=u32();
    double entry=real(),exit=real();
    if(a>=n||b>=n||net.links[a].b!=net.links[b].a||
       ((net.links[a].flags|net.links[b].flags)&(2|32|64|128))||
       net.dir(a).dot(net.dir(b))>.65||!(std::abs(entry)<=1.66&&std::abs(exit)<=1.66)||
       !(std::abs(entry)+std::abs(exit)>.01)||next.cornerShift.count(pairId(a,b))||
       !next.cornerFit.emplace(pairId(a,b),std::make_pair(entry,exit)).second)return false;
   }
  }
  if(magic>=0x37524C50){
   if(size-pos<4)return false;
   uint32_t count=u32();
   if(count<1||count>50000||size-pos<12u*count)return false;
   uint64_t last=0;
   auto suitable=[&](uint32_t k){
    return k<n&&net.links[k].lanes>=2&&(net.links[k].flags&(2|8|32|64|128))==8;
   };
   for(uint32_t i=0;i<count;++i){
    auto a=u32(),b=u32(),weight=u32();
    if(!suitable(a)||!suitable(b)||a==b||weight<20||weight>240||
       (i&&last>=pairId(a,b)))return false;
    XY delta=net.nodes[net.links[b].a].p-net.nodes[net.links[a].b].p;
    const auto u=net.dir(a);
    if(!(u.dot(net.dir(b))<=-.939&&u.det(delta)>=-35.05&&u.det(delta)<=-4.95&&
         std::abs(u.dot(delta))<=17.05))return false;
    last=pairId(a,b);
    next.turnbacks[int(a)].emplace_back(int(b),int(weight));
   }
  }
  if(magic>=0x36524C50){
   if(size-pos<8)return false;
   uint32_t allowed=u32(),choices=u32();
   if(allowed>n||!choices||choices>allowed||size-pos<4u*allowed+12u*choices)return false;
   for(uint32_t i=0;i<allowed;i++){
    uint32_t k=u32();if(k>=n)return false;
    const auto& link=net.links[k];
    if(link.lanes!=4||!(link.width>=11.59&&link.width<=16.01)||
       (link.flags&(2|8|32|64|128))||!next.throughApproach.insert(int(k)).second)return false;
   }
   for(uint32_t i=0;i<choices;i++){
    uint32_t k=u32();double lo=real(),hi=real();
    if(!next.throughApproach.count(int(k))||!(lo>=0.&&hi-lo>=7.5&&hi<=net.links[k].len+.01)||
       !next.throughLane.emplace(int(k),std::make_pair(lo,hi)).second)return false;
   }
  }
  if(magic>=0x39524C50&&!next.loadChannels(net,size,pos,u32))return false;
  if(magic>=0x41524C50&&!next.loadLeft(net,size,pos,u32))return false;
  if(pos!=size)return false;
  *this=std::move(next);return true;
 }
 #include "PilotGuidance.inl"
 #include "PilotCorridor.inl"
 #include "PilotLane.inl"
 bool accepts(const Network& net,int id)const{
  return id>=0&&id<int(properties.size())&&net.activeLink(id)&&!(properties[id]&(Excluded|WrongWay|Unverified|Clearance))&&
         !(net.links[id].flags&Network::busOnlyFlag);
 }
 bool turn(const Network& net,int a,int b)const{
  if(!net.movement(a,b)||banned.count(pairId(a,b)))return false;
  // A point reversal at the end of a segment is not a modeled U-turn bay.
  return net.links[a].a!=net.links[b].b&&net.dir(a).dot(net.dir(b))>-.57;
 }
 // Check consecutive OSM ways, skipping subdivisions of the same way.
 template<class Next> bool legalSuffix(const Network& net,int a,int b,Next next)const{
  auto first=net.links[a].way;
  if(net.links[b].way==first)return true;
  auto it=chains.find(first);
  if(it==chains.end())return true;
  for(const Sequence& r:it->second){
   size_t j=0;int k=b;
   while(j<r.via.size()&&k>=0&&net.links[k].way==r.via[j]){
    do{k=next(k);}while(k>=0&&net.links[k].way==r.via[j]);
    ++j;
   }
   if(k<0)continue;
   if(j!=r.via.size()){if(r.only&&j)return false;continue;}
   bool matches=std::find(r.to.begin(),r.to.end(),net.links[k].way)!=r.to.end();
   if(matches!=r.only)return false;
  }
  return true;
 }
};

// One reverse traversal plans thousands of independent, forward-only drives.
// Explicit edge costs favor continuous public through roads over alleys.
struct Destination {
 const Network& net;
 const Rules& rules;
 Fix end;
 std::vector<int> following;
 std::vector<double> seconds;
 std::vector<int> firstIn,moreIn;
 const Destination* sharedIndex=nullptr;
 Destination(const Network& n,const Rules& r,const Destination* shared=nullptr):net(n),rules(r),sharedIndex(shared){}
 bool reachable(int id)const{return id>=0&&id<int(following.size())&&following[id]!=-2;}
 double running(int id)const{
  const auto& e=net.links[id];
  double factor=(rules.properties[id]&Local)?1.60:(rules.properties[id]&Major)?.97:1.08;
  // These one-way connectors have no opposing traffic. Respect their
  // speed caps and let the controller slow for curvature.
  if(e.width<6.5&&rules.channelLinks.count(id))return factor/std::min(e.speed,11.11);
  // One or two motorway lanes can be narrow despite having no opposing traffic.
  if(id<int(rules.motorApproach.size())&&rules.motorApproach[id])return factor/std::min(e.speed,17.);
  // At Jongno the median bus strip and local turn pockets do not
  // increase through capacity. The national inventory records two
  // continuous general lanes at ARS 01015. Do not lure cross-city
  // trips onto the bus corridor when its pavement is widened.
  const double general=Network::jongro(e.way)?std::min(6.4,e.width):e.width;
  if(general<4.6)factor*=2.1;
  else if(general<6.5)factor*=1.25;
  return factor/std::min(e.speed,17.);
 }
 // Two turns across a very short connector can be a map representation
 // of a U-turn. Require room for the actual turning diameter. This is a
 // feasibility check for this vehicle and does not mark a street illegal.
 bool fits(int a,int b)const{
  XY u=net.dir(a),v=net.dir(b);
  if(u.dot(v)>.57)return true;
  double span=0.;
  for(int k=b;k>=0&&span<11.4;k=following[k]){
   if(k!=b&&u.dot(net.dir(k))<-.72){
    XY p=net.laneAt(a,net.links[a].len);
    XY q=net.laneAt(k,0.);
    if(std::abs(u.det(q-p))<10.2)return false;
   }
   span+=net.links[k].len;
  }
  return true;
 }
 double turnCost(int a,int b)const{
  auto& e=net.links[a];auto& h=net.links[b];
  double dot=net.dir(a).dot(net.dir(b));
  double corner=dot<-.38?19.:dot<.32?6.:dot<.80?2.:0.;
  double width=std::abs(net.lateral(a)-net.lateral(b));
  // The width jump at the fork and rejoin is a change from the entire
  // carriageway to a curb lane, not a crossing of all its inner lanes.
  // Keep ordinary lane changes and every actual turn subject to cost.
  if(width>1.6&&(rules.channelLinks.count(a)||rules.channelLinks.count(b)))width=1.6;
  return corner+(rules.advisoryLeft.count(pairId(a,b))?105.:0.)+(net.nodes[e.b].signal>=0?1.85:0.)+(e.way!=h.way?.16:0.)+
   (dot>.81?std::max(0.,width-1.6)*1.8:0.)+(dot<.43&&std::min(e.len,h.len)<3.2?2.1:0.);
 }
 void index(){
  firstIn.assign(net.nodes.size(),-1);moreIn.assign(net.links.size(),-1);
  for(int i=0;i<int(net.links.size());i++)if(rules.accepts(net,i)){
   int k=net.links[i].b;moreIn[i]=firstIn[k];firstIn[k]=i;
  }
 }
 bool plan(Fix goal,int stopAt=-1){
  if(!rules.accepts(net,goal.id)||goal.s<0.||goal.s>net.links[goal.id].len+.01)return false;
  end=goal;
  if(!sharedIndex&&firstIn.empty())index();
  const Destination& indexSource=sharedIndex?*sharedIndex:*this;
  if(indexSource.firstIn.size()!=net.nodes.size()||indexSource.moreIn.size()!=net.links.size())return false;
  following.assign(net.links.size(),-2);seconds.assign(net.links.size(),1.e18);
  struct Entry{double cost;int at;bool operator<(const Entry& b)const{
   return cost==b.cost?at>b.at:cost>b.cost;
  }};
  std::priority_queue<Entry> q;
  // Exact binary time quanta make nearly equal route costs repeatable across
  // release and editor math modes. Node IDs break ties in the heap.
  auto ticks=[](double value){return std::round(value*1024.)/1024.;};
  seconds[end.id]=ticks(end.s*running(end.id));following[end.id]=-1;q.push({seconds[end.id],end.id});
  while(!q.empty()){
   auto [cost,b]=q.top();q.pop();
   if(cost>seconds[b])continue;
   if(b==stopAt)break;
   int vertex=net.links[b].a;
   for(int a=indexSource.firstIn[vertex];a>=0;a=indexSource.moreIn[a]){
    if(seconds[a]<=cost||!rules.turn(net,a,b))continue;
    double preference=rules.turnbackCost(net,a,b,[&](int k){return following[k];});
    preference+=rules.channelCost(net,a,b,[&](int k){return following[k];});
    double time=cost+ticks(net.links[a].len*running(a)+turnCost(a,b)+preference);
    if(time>=seconds[a]||!fits(a,b)||!rules.legalSuffix(net,a,b,[&](int k){return following[k];}))continue;
    seconds[a]=time;following[a]=b;q.push({time,a});
   }
  }
  return stopAt<0||reachable(stopAt);
 }
 Fix snap(XY p,double radius,XY forward={},double z=-5000.,bool surfaceOnly=false)const{
  Fix hit;
  net.around(p,radius,[&](int id){
   if(!rules.accepts(net,id)||(surfaceOnly&&(rules.properties[id]&NoStart)))return;
   auto& e=net.links[id];XY u=net.dir(id);
   double dot=forward.dot(u);
   if(forward.size2()>.5&&dot<.12)return;
   double s=std::clamp((p-net.nodes[e.a].p).dot(u),0.,e.len);
   double gap=(p-net.laneAt(id,s)).length();
   double dz=z<-1000?0.:std::abs(net.zAt(id,s)-z);
   if(gap>radius||dz>3.1)return;
   double score=gap+6.*(1.-dot)+dz*2.35+std::max(0.,4.6-e.width);
   if(score<hit.score)hit={id,s,score};
  });
  return hit;
 }
 std::vector<int> route(Fix begin)const{
  std::vector<int> path;
  if(!reachable(begin.id)||(begin.id==end.id&&begin.s>end.s))return path;
  for(int i=begin.id;i>=0;i=following[i]){
   if(path.size()>25000)return {};
   path.push_back(i);
  }
  return path;
 }
 // Keep parked starts and their front bumpers clear of the first
 // stop line. Follow short continuations across way and tile splits.
 double departureLimit(int id)const{
  double length=0.;
  for(int j=id,steps=0;steps<32&&j>=0&&following[j]>=0&&length<Network::maxHoldMetres+4.;j=following[j],++steps){
   const auto& e=net.links[j];length+=e.len;
   if(net.nodes[e.b].signal>=0){
    double distance=net.queueBar(j);
    if(auto it=net.stopBars.find(j);it!=net.stopBars.end()){
     for(int k=id,probe=0;k>=0&&probe<=steps;k=following[k],++probe)
      if(k==it->second.upstream){distance=it->second.setback;break;}
    }
    return length-distance-3.75;
   }
  }
  return net.links[id].len;
 }
 // Score departure lanes independently of trip length. A distant fast road must
 // never win just because it is closer to the destination.
 template<class Filter> Fix departure(XY p,double maxRange,Filter permit,XY facing={})const{
  Fix best;
  for(double radius:{36.,95.,250.,625.,1550.,4000.,8500.,15000.}){
   radius=std::min(radius,maxRange);
   net.around(p,radius,[&](int id){
    const auto& e=net.links[id];
    if(!reachable(id)||!permit(id)||(rules.properties[id]&NoStart)||e.flags&(Network::coveredFlag|2))return;
    XY u=net.dir(id);
    if(facing.size2()>.5&&u.dot(facing)<.55)return;
    double s=std::clamp((p-net.nodes[e.a].p).dot(u),std::min(2.,e.len*.25),e.len-std::min(7.,e.len*.36));
    if(following[id]>=0){
     int next=following[id];XY v=net.dir(next);
     double angle=std::atan2(u.det(v),u.dot(v));
     if(angle>.57){
      double cut=(net.lateral(next)-net.lateral(id)*u.dot(v))/std::sin(angle);
      double approach=cut+5.75*std::tan(angle*.5)+3.;
      if(e.len>approach+1.5)s=std::min(s,e.len-approach);
      else if(approach>e.len+4.)return;
     }
    }
    if((net.nodes[e.a].p-p).length()>radius+e.len+8.)return;
    if(following[id]>=0){
     s=std::min(s,departureLimit(id));
     if(s<std::min(1.,e.len*.15))return;
    }
    if(id==end.id&&s>end.s)return;
    double d=(p-rules.position(net,id,s)).length();
    if(d>radius||d>best.score) return;
    double penalty=(rules.bands.count(id)?6.:0.)+std::max(0.,6.8-e.width)*3.+std::max(0.,8.-(e.len-s))*.56;
    if(following[id]>=0&&e.len-s<8.&&u.dot(net.dir(following[id]))<.5)penalty+=9.;
    if(rules.properties[id]&Local)penalty+=3.;
    double score=d+penalty+.002*std::max(0.,seconds[id]-s*running(id));
    if(score<best.score)best={id,s,score};
   });
   if(best.id>=0||radius>=maxRange)break;
  }
  return best;
 }
};
} // namespace SeoulPilot
