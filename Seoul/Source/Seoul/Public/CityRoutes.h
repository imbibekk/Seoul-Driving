#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <queue>
#include <unordered_map>
#include <vector>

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
struct Node{XY p;double z;int start,n,signal;};
struct Link{int a,b;double width,speed,len;int flags,lanes;uint64_t way;};
struct Cross{XY p,axis;int observed;};
struct Fix{int id=-1;double s=0,score=1.e20;};
struct Sample{XY p;double z=0,s=0;int id=0;};
struct Stop{double s=0;int group=0,phase=0;};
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
 Sample at(double s)const{
  if(track.empty())return {};
  if(s<0)return track.front();
  auto it=std::upper_bound(track.begin(),track.end(),s,[](double v,const Sample& b){return v<b.s;});
  if(it==track.end())return track.back();
  const auto& a=*(it-1);
  double u=(s-a.s)/(it->s-a.s);
  return {a.p+(it->p-a.p)*u,a.z+u*(it->z-a.z),s,it->id};
 }
 XY heading(double s)const{return (at(s+1.65).p-at(s-1.65).p).unit();}
 Fix nearest(XY p,double minS=0,double maxS=1.e10)const{
  Fix f;
  for(int i=1;i<int(track.size());i++){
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
class Network{
 static int key(int x,int y){return 4096*x+y;}
 static int cell(double v){return int(std::floor(v/80.));}
 std::unordered_map<int,std::vector<int>> bins;
 public:
 std::vector<Node> nodes;
 std::vector<Link> links;
 std::vector<Cross> lights;
 XY dir(int id)const{const auto& e=links[id];return (nodes[e.b].p-nodes[e.a].p)*(1./e.len);}
 int phase(int group,XY u)const{return std::abs(lights[group].axis.dot(u))<.7071;}
 double lateral(int id,unsigned lane=0)const{
  const auto& e=links[id];
  if(e.flags&8){
   int n=std::min(e.lanes,std::max(1,int(e.width/2.77)));
   int j=std::clamp((n-1)/2+int(lane%3)-1,0,n-1);
   if(!lane)j=n/2;
   return e.width*((j+.5)/n-.5);
  }
  if(e.width<4.5)return e.width*.2;
  int n=std::max(1,std::min(e.lanes/2,int(e.width/5.75)));
  int j=lane?int(lane%unsigned(n)):n/2;
  return (j+.5)*e.width/(2*n);
 }
 XY laneAt(int id,double s,unsigned lane=0)const{
  XY f=dir(id);return nodes[links[id].a].p+f*s+f.right()*lateral(id,lane);
 }
 double zAt(int id,double s)const{
  const auto& e=links[id];
  return nodes[e.a].z+(nodes[e.b].z-nodes[e.a].z)*std::clamp(s/e.len,0.,1.);
 }
 bool load(const uint8_t* bytes,size_t size){
  if(size<16)return false;
  size_t pos=0;auto read=[&]<class T>(T& v){std::memcpy(&v,bytes+pos,sizeof(T));pos+=sizeof(T);};
  auto i=[&](){int v;read(v);return v;};auto f=[&](){float v;read(v);return double(v);};
  int code=i(),n=i(),m=i(),c=i();
  if(code!=0x52544531||n<1||m<1||c<1||n>1000000||m>2000000||c>100000||
     size!=16u+20u*n+28u*m+16u*c)return false;
  nodes.clear();links.clear();bins.clear();lights.clear();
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
   int steps=std::max(1,int(std::ceil(len/36.)));int old=std::numeric_limits<int>::min();
   for(int k=0;k<=steps;k++){
    XY p=nodes[a].p+d*(double(k)/steps);int h=key(cell(p.x),cell(p.y));
    if(h!=old)bins[h].push_back(id);
    old=h;
   }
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
 Fix snap(XY p,XY forward={},double radius=125,double z=-5000)const{
  Fix best;
  around(p,radius,[&](int id){
   const auto& e=links[id];XY u=dir(id);
   double s=std::clamp((p-nodes[e.a].p).dot(u),0.,e.len);
   double dist=(laneAt(id,s)-p).length();if(dist>radius)return;
   double score=dist+5.*(1.-forward.dot(u))+(z<-1000?0.:2.3*std::abs(zAt(id,s)-z))+(e.width<4.6?2.5:0.);
   if(score<best.score)best={id,s,score};
  });
  return best;
 }
 // Time-weighted A*. An edge's travel time is always at least length/21.
 std::vector<int> connect(Fix a,Fix b)const{
  if(a.id<0||b.id<0)return {};
  if(a.id==b.id&&a.s<=b.s)return {a.id};
  int start=links[a.id].b,goal=links[b.id].a;
  std::vector<double> cost(nodes.size(),1.e18);std::vector<int> prev(nodes.size(),-1);
  struct Entry{double value,g;int at;bool operator<(const Entry& q)const{return value>q.value;}};
  std::priority_queue<Entry> q;
  cost[start]=0;q.push({0,0,start});
  while(!q.empty()){
   auto cur=q.top();q.pop();int k=cur.at;
   if(cur.g>cost[k])continue;
   if(k==goal)break;
   int last=prev[k]<0?a.id:prev[k];
   XY v=dir(last);const auto& from=nodes[k];
   for(int j=0;j<from.n;j++){
    int id=from.start+j;const auto& e=links[id];
    double dot=v.dot(dir(id));
    double g=cost[k]+e.len/e.speed*(e.width<5.?1.64:1.)+(dot<-.72?26.:dot<.71?3.:0.)+(from.signal>=0?1.65:0.);
    if(g>=cost[e.b])continue;
    prev[e.b]=id;cost[e.b]=g;q.push({g+(nodes[e.b].p-nodes[goal].p).length()/21.,g,e.b});
   }
  }
  std::vector<int> out{b.id};
  for(int k=goal;k!=start;){int via=prev[k];if(via<0)return {};out.push_back(via);k=links[via].a;}
  out.push_back(a.id);std::reverse(out.begin(),out.end());return out;
 }
 std::vector<int> cruise(int id,unsigned seed,double limit)const{
  std::vector<int> path{id};double length=0;
  auto rnd=[&](){seed=seed*1664525u+1013904223u;return (seed>>8)/16777216.;};
  for(int t=0;t<280&&length<limit;t++){
   const auto& e=links[id];const auto& n=nodes[e.b];
   int best=-1;double bestScore=-100;double wander=rnd()<.24?2.75:.48;
   for(int j=0;j<n.n;j++){
    int ix=n.start+j;const auto& h=links[ix];double turn=dir(id).dot(dir(ix));
    if(h.b==e.a||turn<-.61||h.width<5.25)continue;
    double score=turn*1.53+(e.way==h.way?.5:0.)-(std::abs(h.width-e.width)*.049)+rnd()*wander;
    if(score>bestScore){bestScore=score;best=ix;}
   }
   if(best<0)break;
   id=best;path.push_back(id);length+=links[id].len;
  }
  return path;
 }
 Path trace(const std::vector<int>& ids,double begin,double end,unsigned lane=0)const{
  Path path;if(ids.empty())return path;
  auto add=[&](int id,double s){path.add(laneAt(id,s,lane),zAt(id,s),id);};
  add(ids.front(),begin);
  for(int j=1;j<int(ids.size());j++){
   int i=ids[j-1],k=ids[j];const Link& e=links[i];const Link& h=links[k];
   XY u=dir(i),v=dir(k);
   double angle=std::atan2(u.det(v),u.dot(v));
   double reach=std::clamp(2.3+std::abs(angle)*4.+std::abs(lateral(i,lane)-lateral(k,lane)),2.3,11.);
   double before=std::min(reach,(e.len-(j==1?begin:0.))*.44),after=std::min(reach,(j+1==int(ids.size())?end:h.len)*.44);
   XY a=laneAt(i,e.len-before,lane),b=laneAt(k,after,lane);
   XY c=(a+u*before+b-v*after)*.5;
   double za=zAt(i,e.len-before),zb=zAt(k,after);
   add(i,e.len-before);
   int group=nodes[e.b].signal;
   if(group>=0&&(path.stops.empty()||group!=path.stops.back().group||path.length()-path.stops.back().s>100.)){
    double s=path.length()+before-std::min(13.,std::max(7.,e.width*.51+3.));
    if(s>.15)path.stops.push_back({s,group,phase(group,u)});
   }
   if(std::abs(angle)>.58&&e.way!=h.way)path.cues.push_back({path.length()+before,angle});
   int steps=std::abs(angle)<.06?2:std::clamp(int(before+after),4,15);
   for(int step=1;step<=steps;step++){
    double t=double(step)/steps,r=1.-t;
    path.add(a*(r*r)+c*(2*r*t)+b*(t*t),za+t*(zb-za),t<.5?i:k);
   }
  }
  add(ids.back(),end);return path;
 }
};
inline double safeVelocity(double gap,double stop,double decel=3.85){
 return std::sqrt(std::max(0.,2.*decel*(gap-stop)));
}
inline double approach(double v,double goal,double dt){
 return std::max(0.,v+std::clamp(goal-v,-6.8*dt,2.32*dt));
}
}
