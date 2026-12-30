#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <queue>
#include <unordered_map>
#include <vector>
#include <utility>

namespace SeoulRoads {
struct XY{
 double x=0,y=0;
 XY operator+(XY p)const{return {x+p.x,y+p.y};}
 XY operator-(XY p)const{return {x-p.x,y-p.y};}
 XY operator*(double v)const{return {x*v,y*v};}
 XY right()const{return {-y,x};}
 double dot(XY p)const{return x*p.x+y*p.y;}
 double det(XY p)const{return x*p.y-y*p.x;}
 double size2()const{return x*x+y*y;}
 double length()const{return std::sqrt(size2());}
 XY unit()const{return *this*(1./std::max(1.e-9,length()));}
};
#include "SeochoSplit.inl"
#include "ItaewonSplit.inl"
// Stop distances are from the vehicle reference point in metres.
inline constexpr double DriverStop=2.52;
inline constexpr double MotorStop=4.98;
// Long landings at Seocho-daero, Saimdang-ro, Hyoryeong-ro and Gwangpyeong-ro.
// Mesh segments have no OSM key. Match both endpoints, in either order.
inline bool longLanding(XY a,XY b){
 constexpr XY endpoints[][2]={
  {{4000.,8960.25},{3922.67,8700.54}},{{3905.76,8705.71},{3995.04,9000.}},
  {{3898.53,8622.38},{3807.76,8331.36}},{{3729.63,8116.31},{3892.96,8661.9}},
  {{4197.94,9616.58},{4089.71,9258.77}},{{4094.89,9324.76},{4183.10,9622.56}},
  {{11341.96,9519.37},{11108.27,9610.19}}
 };
 for(const auto& axis:endpoints){
  auto near=[&](XY x,XY y){return (axis[0]-x).size2()<.01&&(axis[1]-y).size2()<.01;};
  if(near(a,b)||near(b,a))return true;
 }
 return false;
}
inline double expressHeight(double ground,double rise,double fall,double at,double length){
 auto tie=[](double d){double u=std::clamp(d/115.,0.,1.);return 1.-u*u*(3.-2.*u);};
 return ground+std::max(0.,rise)*tie(at)+std::max(0.,fall)*tie(length-at);
}
struct Node{XY p;double z;int start,n,signal;};
struct Link{int a,b;double width,speed,len;int flags,lanes;uint64_t way;};
struct Cross{XY p,axis;int observed;};
struct Fix{int id=-1;double s=0,score=1.e20;};
struct Sample{XY p;double z=0,s=0;int id=0;};
struct Stop{double s=0;int group=0,phase=0,mark=-1;};
struct Cue{double s=0,angle=0;};
struct Path{
 std::vector<Sample> track;
 std::vector<Stop> stops;
 std::vector<Cue> cues;
 double length()const{return track.empty()?0:track.back().s;}
 void add(XY p,double z,int id){
  double d=track.empty()?0:(p-track.back().p).length();
  if(d<.03&&!track.empty())return;
  track.push_back({p,z,length()+d,id});
 }
 size_t upper(double s)const{
  return size_t(std::upper_bound(track.begin(),track.end(),s,[](double v,const Sample& b){
   return v<b.s;
  })-track.begin());
 }
 Sample between(double s,size_t next)const{
  if(!next)return track.empty()?Sample{}:track.front();
  if(next>=track.size())return track.back();
  const auto& a=track[next-1];
  const auto& b=track[next];
  double u=(s-a.s)/(b.s-a.s);
  return {a.p+(b.p-a.p)*u,a.z+u*(b.z-a.z),s,b.id};
 }
 Sample at(double s)const{return between(s,upper(s));}
 // A short-lived index for sampling a single vehicle path repeatedly.
 // Keep the first point strictly after s, exactly as at() does. A new
 // scan can start half way along a path. Never cache mutable state on
 // the shared path itself or reuse an iterator after a route is edited.
 Sample scan(double s,size_t& next)const{
  if(!next||next>track.size())next=upper(s);
  else{
   while(next<track.size()&&track[next].s<=s)++next;
   while(next&&track[next-1].s>s)--next;
  }
  return between(s,next);
 }
 XY bearing(double s,size_t& next)const{
  auto back=scan(s-1.65,next);
  auto front=scan(s+1.65,next);
  return (front.p-back.p).unit();
 }
 XY heading(double s)const{return (at(s+1.65).p-at(s-1.65).p).unit();}
 Fix nearest(XY p,double minS=0,double maxS=1.e10)const{
  Fix f;
  if(track.size()<2)return f;
  auto lo=std::lower_bound(track.begin()+1,track.end(),minS,[](const Sample& q,double s){return q.s<s;});
  for(int i=int(lo-track.begin());i<int(track.size());i++){
   const auto& a=track[i-1];const auto& b=track[i];if(b.s<minS)continue;if(a.s>maxS)break;
   XY v=b.p-a.p;
   double u=std::clamp(v.dot(p-a.p)/v.size2(),0.,1.);
   double ds=(a.p+v*u-p).size2();
   if(ds<f.score)f={i,a.s+(b.s-a.s)*u,ds};
  }
  return f;
 }
};
// Coordinated paired phases. The amber and clearance intervals never overlap green on the cross street.
enum class Lamp{Red,Amber,Green};
inline Lamp lamp(double seconds,int group,int phase){
 double h=std::fmod(seconds+double((group*17)%30)+15.*phase,30.);
 return h<11.8?Lamp::Green:h<14.?Lamp::Amber:Lamp::Red;
}
// Local survey strips follow the game grid. Positive Y is south. Lane
// counts may be fractional within tapers. Traffic keeps through lanes
// continuous from the outside edge when a turn pocket opens on the left.
struct Section {
 double x,north,divider,south,westCount,eastCount;
 double outside(bool east)const{return east?south:north;}
 double count(bool east)const{return east?eastCount:westCount;}
 double track(bool east,int fromOutside)const{
  double edge=outside(east);
  return edge+(divider-edge)*(fromOutside+.5)/count(east);
 }
};
struct StreetSurvey {
 std::vector<Section> rows;
 std::vector<uint64_t> ways;
 bool spans(uint64_t way)const{
  return !rows.empty()&&std::find(ways.begin(),ways.end(),way)!=ways.end();
 }
 XY adjust(XY raw,bool east,int track)const{
  if(rows.size()<2||raw.x<rows.front().x||raw.x>rows.back().x)return raw;
  auto j=std::lower_bound(rows.begin()+1,rows.end(),raw.x,[](auto& r,double x){return r.x<x;});
  const auto& a=*(j-1);
  double t=(raw.x-a.x)/(j->x-a.x);
  double y=(1.-t)*a.track(east,track)+t*j->track(east,track);
  // Blend over the seam where this section meets the unadjusted map.
  double blend=std::min({1.,(raw.x-rows.front().x)/12.,(rows.back().x-raw.x)/12.});
  return {raw.x,raw.y+(y-raw.y)*blend};
 }
};
class Network{
 static int key(int x,int y){return 4096*x+y;}
 static int cell(double v){return int(std::floor(v/80.));}
 std::unordered_map<int,std::vector<int>> bins;
 public:
 StreetSurvey survey;
 bool separateSeocho=false,separateItaewon=false;
 // Only active on the measured approach before a divided carriageway
 // splits. The road centre shifts without moving the shared junction IDs.
 struct ThroughLane {double from,to;};
 int throughStart=std::numeric_limits<int>::max();
 std::vector<ThroughLane> throughOffsets;
 double centreShift(int id,double t)const{
  if(id<throughStart||id-throughStart>=int(throughOffsets.size()))return 0.;
  const auto& row=throughOffsets[id-throughStart];
  return row.from+std::clamp(t,0.,1.)*(row.to-row.from);
 }
 std::vector<Node> nodes;
 std::vector<Link> links;
 std::vector<Cross> lights;
 #include "CityConnections.inl"
 XY dir(int id)const{const auto& e=links[id];return (nodes[e.b].p-nodes[e.a].p)*(1./e.len);}
 int phase(int group,XY u)const{return std::abs(lights[group].axis.dot(u))<.7071;}
 static bool jongro(uint64_t way){
  return way==517641017||way==517641011||way==220027347||way==1533106754;
 }
 double lateral(int id,unsigned lane=0)const{
  const auto& e=links[id];
  if(e.flags&8){
   int n=std::min(e.lanes,std::max(1,int(e.width/2.77)));
   int j=std::clamp((n-1)/2+int(lane%3)-1,0,n-1);
   if(!lane)j=n/2;
   // The median lane carries buses at Jongno 3-ga.
   if(n>=3&&jongro(e.way)){
    // Reserve the platform edge on the narrower sections. The bus
    // shelter can occupy part of the nominal middle track as well.
    if(n==3)j=2;
    else if(lane)j=1+int(lane%unsigned(n-1));
   }
   return e.width*((j+.5)/n-.5);
  }
  if(e.lanes==1&&(e.flags&(gradedFlag|sharedFlag)))return 0.;
  if(e.width<4.5)return e.width*.2;
  int n=std::max(1,std::min(e.lanes/2,int(e.width/5.75)));
  int j=lane?int(lane%unsigned(n)):n/2;
  return (j+.5)*e.width/(2*n);
 }
 XY laneAt(int id,double s,unsigned lane=0)const{
  const Link& e=links[id];
  if(separateSeocho)if(const int side=SeochoSplit::arm(id)){
   const double t=std::clamp(s/e.len,0.,1.);
   return SeochoSplit::centre(SeochoSplit::extent(side)*(side>0?t:1.-t),side);
  }
  double offset=lateral(id,lane);
  if(separateItaewon)if(const int arm=ItaewonSplit::side(id))
   return ItaewonSplit::guide(nodes[e.a].p+dir(id)*s,arm,offset);
  if(extra.first&&id>=extra.first){
   const auto& fade=extra.easing[id-extra.first];
   offset*=fade.first+(fade.second-fade.first)*std::clamp(s/e.len,0.,1.);
  }
  if(const auto* road=profileFor(id)){
   const bool along=road->approach==id;
   offset=along?road->line(s,offset,true):-road->line(road->length-s,-offset,true);
  }
  if(id>=throughStart)offset+=centreShift(id,s/e.len);
  XY f=dir(id),raw=nodes[e.a].p+f*s+f.right()*offset;
  // The inside westbound surface lane passes the outer lip before
  // its original centre-line junction. The 1.44 m offset overlaps the
  // 12.5 m cut at that endpoint. Keep the car's full width on asphalt.
  if(separateSeocho&&id==401969&&e.way==SeochoSplit::way){
   const auto n=SeochoSplit::axis().right();
   return raw+n*std::min(0.,-14.03-(raw-SeochoSplit::fork).dot(n));
  }
  if(!survey.spans(e.way))return raw;
  int track=std::clamp(int((.5-lateral(id,lane)/e.width)*3),0,2);
  return survey.adjust(raw,f.x>0.,track);
 }
 double zAt(int id,double s)const{
  const auto& e=links[id];
  double t=std::clamp(s/e.len,0.,1.);
  if(id>=firstSurfaceGrade||(e.flags&gradedFlag)||((e.flags&2)&&e.len>245.)){
   auto it=approachGrades.find(id);
   if(it!=approachGrades.end())return profileAt(it->second,t);
  }
  return nodes[e.a].z+(nodes[e.b].z-nodes[e.a].z)*t;
 }
 bool load(const uint8_t* bytes,size_t size){
  if(size<16)return false;
  size_t pos=0;auto read=[&]<class T>(T& v){std::memcpy(&v,bytes+pos,sizeof(T));pos+=sizeof(T);};
  auto i=[&](){int v;read(v);return v;};auto f=[&](){float v;read(v);return double(v);};
  int code=i(),n=i(),m=i(),c=i();
  if(code!=0x52544531||n<1||m<1||c<1||n>1000000||m>2000000||c>100000||
     size!=16u+20u*n+28u*m+16u*c)return false;
  nodes.clear();links.clear();bins.clear();lights.clear();extra=Extension{};
  nodes.reserve(n);links.reserve(m);lights.reserve(c);
  int next=0;
  for(int a=0;a<n;a++){
   Node v{{f(),f()},f(),next,i(),i()};
   if(!std::isfinite(v.p.size2()+v.z)||v.p.length()>40000.||v.n<1||v.n>128||v.signal< -1||v.signal>=c)return false;
   next+=v.n;nodes.push_back(v);
  }
  if(next!=m)return false;
  for(int a=0;a<n;a++)for(int j=0;j<nodes[a].n;j++){
   int b=i();double w=f(),speed=f();int flags=i(),lanes=i();uint64_t way;read(way);
   if(b<0||b>=n||b==a||!(w>=3.15&&w<=36&&speed>=3.49&&speed<=21.01)||lanes<1||lanes>8)return false;
   XY d=nodes[b].p-nodes[a].p;double len=d.length();if(len<.09||len>1500)return false;
   int id=int(links.size());links.push_back({a,b,w,speed,len,flags,lanes,way});
   indexLink(id);
  }
  for(int j=0;j<c;j++){
   XY p{f(),f()};double phi=f();int observed=i();
   lights.push_back({p,{std::cos(phi),std::sin(phi)},observed});
  }
  return pos==size;
 }
 template<class Visit> void around(XY p,double radius,Visit visit)const{
  for(int x=cell(p.x-radius-22);x<=cell(p.x+radius+22);x++)for(int y=cell(p.y-radius-22);y<=cell(p.y+radius+22);y++){
   auto it=bins.find(key(x,y));if(it!=bins.end())for(int id:it->second)visit(id);
  }
 }
 Fix snap(XY p,XY forward={},double radius=125,double z=-5000,bool driving=false)const{
  Fix best;
  around(p,radius,[&](int id){
   const auto& e=links[id];if(!directionOpen(id)||(driving&&(e.flags&busOnlyFlag)))return;XY u=dir(id);
   double s=std::clamp((p-nodes[e.a].p).dot(u),0.,e.len);
   double dist=(laneAt(id,s)-p).length();if(dist>radius)return;
   // A road directly above or below the car cannot be its start lane.
   if(driving&&z>=-1000.&&(e.flags&gradedFlag)&&std::abs(zAt(id,s)-z)>2.55)return;
   double score=dist+5.*(1.-forward.dot(u))+(z<-1000?0.:2.3*std::abs(zAt(id,s)-z))+(e.width<4.6?2.5:0.);
   if(score<best.score)best={id,s,score};
  });
  return best;
 }
 // Time-weighted A*. An edge's travel time is always at least length/21.
 std::vector<int> connect(Fix a,Fix b,bool driving=false)const{
  if(a.id<0||b.id<0||a.id>=int(links.size())||b.id>=int(links.size()))return {};
  if(driving&&((links[a.id].flags|links[b.id].flags)&busOnlyFlag))return {};
  if(!directionOpen(a.id)||!directionOpen(b.id))return {};
  if(a.id==b.id&&a.s<=b.s)return {a.id};
  int start=arrival(a.id),goal=links[b.id].a,end=-1;
  std::vector<double> cost(nodes.size()+extra.arrivalKeys.size(),1.e18);
  std::vector<int> prev(cost.size(),-1),parent(cost.size(),-1);
  struct Entry{double value,g;int at;bool operator<(const Entry& q)const{return value>q.value;}};
  std::priority_queue<Entry> q;
  cost[start]=0;q.push({0,0,start});
  while(!q.empty()){
   auto cur=q.top();q.pop();int k=cur.at;
   if(cur.g>cost[k])continue;
   int last=prev[k]<0?a.id:prev[k],node=links[last].b;
   if(node==goal&&movement(last,b.id)){end=k;break;}
   XY v=dir(last);const auto& from=nodes[node];
   outgoing(node,[&](int id){
    if(!movement(last,id)||(driving&&(links[id].flags&busOnlyFlag)))return;
    const auto& e=links[id];
    double dot=v.dot(dir(id));
    double next=cost[k]+e.len/e.speed*(e.width<5.?1.64:1.)+(dot<-.72?26.:dot<.71?3.:0.)+(from.signal>=0?1.65:0.);
    int state=arrival(id);
    if(next>=cost[state])return;
    prev[state]=id;parent[state]=k;cost[state]=next;
    q.push({next+(nodes[e.b].p-nodes[goal].p).length()/21.,next,state});
   });
  }
  if(end<0)return {};
  std::vector<int> out{b.id};
  for(int k=end;k!=start;k=parent[k])out.push_back(prev[k]);
  out.push_back(a.id);std::reverse(out.begin(),out.end());return out;
 }
 static bool cruiseWidth(const Link& road){
  return road.width>=5.25||((road.flags&(gradedFlag|8))&&road.width>=3.1);
 }
 std::vector<int> cruise(int id,unsigned seed,double limit)const{
  return cruise(id,seed,limit,[](int,int){return true;});
 }
 template<class Allowed> std::vector<int> cruise(int id,unsigned seed,double limit,Allowed allow,bool through=false)const{
  std::vector<int> path{id};double length=0;
  // Through traffic needs a real exit. Resolve a stalled choice before a
  // car enters a ring, while the route is still being planned. A blocked
  // branch on one decision must not forbid a different incoming turn.
  std::vector<std::pair<int,int>> rejected;
  auto rnd=[&](){seed=seed*1664525u+1013904223u;return (seed>>8)/16777216.;};
  for(int t=0;t<550&&length<limit;t++){
   const auto& e=links[id];
   int best=-1;double bestScore=-100;double wander=rnd()<.24?2.75:.48;
   outgoing(e.b,[&](int ix){
    const auto& h=links[ix];double turn=dir(id).dot(dir(ix));
    if((h.flags&busOnlyFlag)||h.b==e.a||turn<-.61||!cruiseWidth(h)||!movement(id,ix)||!allow(id,ix))return;
    double score=turn*1.53+(e.way==h.way?.5:0.)-(std::abs(h.width-e.width)*.049)+rnd()*wander;
    if(through){
     if(std::find(rejected.begin(),rejected.end(),std::make_pair(id,ix))!=rejected.end())return;
     if(h.b==links[path.front()].a)return;
     for(int prior:path)if(links[prior].b==h.b)return;
    }
    if(score>bestScore){bestScore=score;best=ix;}
   });
   if(best<0){
    if(!through||path.size()<2||rejected.size()>=96)break;
    length-=links[id].len;path.pop_back();
    rejected.emplace_back(path.back(),id);id=path.back();continue;
   }
   id=best;path.push_back(id);length+=links[id].len;
  }
  return path;
 }
 Path trace(const std::vector<int>& ids,double begin,double end,unsigned lane=0)const{
  Path path;if(ids.empty())return path;
  double previous=begin;
  int linkIndex=0;
  auto trackAt=[&](int id,double s){
   const XY p=laneAt(id,s,lane);
   if(separateItaewon){
    if(id==298095&&linkIndex+1<int(ids.size())&&ids[linkIndex+1]==298134)return ItaewonSplit::approach(p,1);
    if(id==298133&&linkIndex>0&&ids[linkIndex-1]==299242)return ItaewonSplit::approach(p,-1);
   }
   return p;
  };
  auto add=[&](int id,double s){
   // Densify measured profiles before path interpolation. On a long
   // link a straight line between the portals misses the bottom of a cut.
   if(survey.spans(links[id].way)||approachGrades.count(id)||profileFor(id)||(separateSeocho&&SeochoSplit::arm(id))||
      (separateItaewon&&(ItaewonSplit::side(id)||id==298095||id==298133)))
    for(double d=previous+3.;d<s-1.;d+=3.)path.add(trackAt(id,d),zAt(id,d),id);
   path.add(trackAt(id,s),zAt(id,s),id);
  };
  add(ids.front(),begin);
  for(int j=1;j<int(ids.size());j++){
   int i=ids[j-1],k=ids[j];const Link& e=links[i];const Link& h=links[k];
   XY u=dir(i),v=dir(k);
   double angle=std::atan2(u.det(v),u.dot(v));
   double reach=std::clamp(2.3+std::abs(angle)*4.+std::abs(lateral(i,lane)-lateral(k,lane)),2.3,11.);
   double before=std::min(reach,(e.len-(j==1?begin:0.))*.44),after=std::min(reach,(j+1==int(ids.size())?end:h.len)*.44);
   linkIndex=j-1;XY a=trackAt(i,e.len-before);
   linkIndex=j;XY b=trackAt(k,after);
   XY c=(a+u*before+b-v*after)*.5;
   double za=zAt(i,e.len-before),zb=zAt(k,after);
   linkIndex=j-1;add(i,e.len-before);linkIndex=j;previous=after;
   int group=nodes[e.b].signal;
   if(group>=0&&(path.stops.empty()||group!=path.stops.back().group||path.length()-path.stops.back().s>100.)){
    // A measured stripe may lie several short links before this pole.
    // A different branch joining after the painted approach does not inherit it.
    double setback=queueBar(i);int source=-1;
    if(auto found=stopBars.find(i);found!=stopBars.end()){
     const auto& line=found->second;
     for(int l=j-1;l>=std::max(0,j-24);--l)if(ids[l]==line.upstream){
      setback=line.setback;source=line.mark;break;
     }
    }
    double s=path.length()+before-setback;
    if(!path.stops.empty()&&s<path.stops.back().s){s=path.length()+before-basicBar(i);source=-1;}
    if(s>.15)path.stops.push_back({s,group,phase(group,u),source});
   }
   if(std::abs(angle)>.58&&e.way!=h.way)path.cues.push_back({path.length()+before,angle});
   int steps=std::abs(angle)<.06?2:std::clamp(int(before+after),4,15);
   for(int step=1;step<=steps;step++){
    double t=double(step)/steps,r=1.-t;
    path.add(a*(r*r)+c*(2*r*t)+b*(t*t),za+t*(zb-za),t<.5?i:k);
   }
  }
  add(ids.back(),end);
  // Nearby signal groups can occupy different corners of the same junction.
  if(!std::is_sorted(path.stops.begin(),path.stops.end(),[](const auto& a,const auto& b){return a.s<b.s;}))
   std::stable_sort(path.stops.begin(),path.stops.end(),[](const auto& a,const auto& b){return a.s<b.s;});
  // Two neighbouring poles can project onto the same stop line. A
  // width or T-Data estimate does not create a second stop within one vehicle length
  // of a measured bar on this approach. Keep both distinct painted bars.
  if(!stopBars.empty()&&path.stops.size()>1){
   size_t out=0;
   for(const auto& candidate:path.stops){
    if(out&&candidate.s-path.stops[out-1].s<4.8){
     auto& first=path.stops[out-1];
     if(candidate.mark!=first.mark&&(candidate.mark<0||first.mark<0)&&
        path.at(first.s).id==path.at(candidate.s).id&&
        path.heading(first.s).dot(path.heading(candidate.s))>.976){
      if(candidate.mark>=0||(candidate.mark< -1&&first.mark==-1))first=candidate;
      continue;
     }
    }
    path.stops[out++]=candidate;
   }
   path.stops.resize(out);
  }
  return path;
 }
};
inline double safeVelocity(double gap,double stop,double decel=3.85){
 return std::sqrt(std::max(0.,2.*decel*(gap-stop)));
}
inline double approach(double v,double goal,double dt){
 return std::max(0.,v+std::clamp(goal-v,-6.8*dt,2.32*dt));
}
}
