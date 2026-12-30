#pragma once
#include "CityRoutes.h"
#include "PilotCrests.inl"
#include <array>
#include <unordered_set>

// Elevation, render sections and ground clipping for real grade separations.
// The same metre-space stations drive the physics, camera and road mesh.
namespace RoadLevels {
using SeoulRoads::XY;
enum Kind {Open,Viaduct,Arch,Underpass,Rail};
// n is the lateral extrusion vector. It includes the local width taper
// around the inside corners of two single-lane junctions.
struct Station{XY p,n;double z=0,s=0;};
struct Strip{
 uint64_t way=0;
 int kind=0,name=0,lanes=0,limit=0;
 bool one=false;
 double half=0,edge=0;
 std::vector<Station> samples;
 int onGradeStart=0,onGradeEnd=0;
 // Segments are numbered by their far endpoint. Zero is never a span.
 bool apron(int k)const{
  return k>0&&k<int(samples.size())&&((onGradeStart>0&&k<=onGradeStart)||
     (onGradeEnd>0&&k>=int(samples.size())-onGradeEnd));
 }
 bool covered()const{return kind>=Arch;}
 bool localLane()const{return kind==Open&&!one&&lanes==1;}
 double headroom()const{return kind==Underpass?(way==1137552050ULL?4.67:3.30):kind==Rail?4.42:4.67;}
};
// Clip a scenery triangle against the six planes of a finite tunnel
// cell. This also catches a vertical wall with its base and top both
// outside the passage, and large surfaces with no vertices inside it.
struct TestPoint {XY p;double z;};
inline bool crossesBore(const Strip& strip,int k,const TestPoint tri[3],TestPoint& hit){
 if(!strip.covered())return false;
 const auto& a=strip.samples[k-1];const auto& b=strip.samples[k];
 const double cap=std::min(3.77,strip.headroom()-.5),width=strip.half-.17;
 const double lo=std::min(a.z,b.z)+.137+.2,hi=std::max(a.z,b.z)+.137+cap;
 if((tri[0].z<lo&&tri[1].z<lo&&tri[2].z<lo)||
    (tri[0].z>hi&&tri[1].z>hi&&tri[2].z>hi))return false;
 auto d=b.p-a.p;
 TestPoint points[2][12];
 int size=3,src=0;
 for(int i=0;i<3;++i)points[0][i]=tri[i];
 auto clip=[&](auto side){
  const auto* in=points[src];auto* out=points[1-src];
  int n=0;
  auto tail=in[size-1];double last=side(tail);
  for(int i=0;i<size;++i){
   auto tip=in[i];double next=side(tip);
   if((last<0.)!=(next<0.)){
    double t=last/(last-next);
    out[n++]={tail.p+(tip.p-tail.p)*t,tail.z+(tip.z-tail.z)*t};
   }
   if(next>=0.)out[n++]=tip;
   last=next;tail=tip;
  }
  size=n;src=1-src;
  return size>0;
 };
 if(!clip([&](TestPoint p){return (p.p-a.p).det(a.n);})||
    !clip([&](TestPoint p){return (b.p-p.p).det(b.n);}))return false;
 for(double sign:{-1.,1.}){
  XY start=a.p+a.n*(sign*width);
  XY side=b.p+b.n*(sign*width)-start;
  if(!clip([&](TestPoint p){return sign*(p.p-start).det(side);}))return false;
 }
 auto height=[&](TestPoint p){return p.z-.137-a.z-(b.z-a.z)*(p.p-a.p).dot(d)/d.size2();};
 if(!clip([&](TestPoint p){return height(p)-.20;})||
    !clip([&](TestPoint p){return cap-height(p);}))return false;
 hit={{0.,0.},0.};
 for(int i=0;i<size;++i){
  hit.p=hit.p+points[src][i].p*(1./size);
  hit.z+=points[src][i].z/size;
 }
 return true;
}
struct Interval{int road,first,last;XY a,b;uint64_t way;};
struct Tile{
 std::vector<Interval> ranges;
 std::unordered_set<int> cut;
 std::vector<std::array<float,9>> faces;
 std::vector<std::array<float,8>> sides;
 std::vector<std::pair<int,int>> spans;
 const Interval* replaced(int index,int segment)const{
  for(const auto& r:ranges)if(index==r.road&&r.first<=segment&&segment<=r.last)return &r;
  return nullptr;
 }
};
struct Hit{
 const Strip* road=nullptr;
 int strip=-1,index=-1;
 double distance=1.e8,level=0,station=0,lateral=0,half=0;
 bool inside(double r=0.)const{return road&&distance+r<=half+.12;}
};
struct Map{
 std::vector<Strip> strips;
 std::unordered_map<int,Tile> tiles;
 std::unordered_map<int,std::vector<std::pair<int,int>>> bins;
 static int id(int x,int y){return x*4096+y;}
 static int bin(double v){return int(std::floor(v/24.));}
 const Tile* tile(int x,int y)const{
  auto it=tiles.find(id(x,y));return it==tiles.end()?nullptr:&it->second;
 }
 // The same XY may locate a person in a tunnel or on the path above.
 // A fresh spawn chooses a mapped surface. Subsequent movement must
 // connect vertically to the last point occupied by this actor.
 static bool linkedUpper(double previous,double floor,bool initial=false){
  return std::isfinite(floor)&&(initial||std::abs(previous-floor)<=.85);
 }
 // Height of a verified upper path. A shallow raster alone can put a
 // forest trail on the tunnel asphalt. Keep the grade-separated levels
 // explicit and blend back into the DEM across the approaches only.
 struct Cap { double level,base; };
 Cap roofAt(int i,XY point,double ground)const{
  Cap raw{ground,ground-.18};
  if(i<=0||size_t(i)>=strips.size())return raw;
  const Strip& strip=strips[i];
  if(strip.kind!=Rail||strip.samples.size()<2)return raw;
  const double extent=strip.edge+26.;
  double best=extent*extent,station=0.;
  for(size_t j=1;j<strip.samples.size();++j){
   const auto& a=strip.samples[j-1];const auto& b=strip.samples[j];
   XY d=b.p-a.p;
   double u=std::clamp((point-a.p).dot(d)/d.size2(),0.,1.);
   double error=(point-a.p-d*u).size2();
   if(error>=best)continue;
   station=a.z+(b.z-a.z)*u;best=error;
  }
  double shoulder=std::sqrt(best)-strip.edge;
  if(shoulder>=25.)return raw;
  // Account for asphalt, the soffit, slab, fittings and a thin soil bed.
  double target=station+.137+strip.headroom()+1.085;
  double blend=std::clamp((25.-shoulder)/23.75,0.,1.);
  blend=blend*blend*(3.-2.*blend);
  double z=ground+std::max(0.,target-ground)*blend;
  return {z,shoulder<.82?std::max(ground-.18,target-.30):ground-.18};
 }
 // The river mask smooths the bank around Olympic-daero. Preserve its
 // dry terrain vertices over the buried Hwagok section, including the
 // neighbouring corner of a 10 m ground triangle, never the water itself.
 double bankAboveBore(XY p,double ground,double lowered)const{
  if(lowered>=ground||p.x< -10576.||p.x> -10442.||p.y<830.||p.y>914.||
     strips.size()<=160||strips[160].way!=204146817ULL)return lowered;
  const auto& s=strips[160];
  for(size_t j=1;j<s.samples.size();++j){
   const auto& a=s.samples[j-1];const auto& b=s.samples[j];
   auto d=b.p-a.p;
   double t=std::clamp((p-a.p).dot(d)/d.size2(),0.,1.);
   if((p-a.p-d*t).size2()>(s.edge+14.15)*(s.edge+14.15))continue;
   double roof=a.z+t*(b.z-a.z)+.137+s.headroom();
   if(ground>roof+.12&&lowered<roof+.79)return ground;
  }
  return lowered;
 }
 // The source DEM has 50 m pixels. Where a level bridge or portal
 // returns to it, retain the common centre height and ease the crossfall
 // into the hill. No changes inside the bore or on a different road level.
 struct Landing { XY centre,out; double level,grade,width; bool wideTie; };
 std::vector<Landing> landings;
 std::unordered_map<int,std::vector<int>> landingIndex;
 template<class Ground> void prepareLandings(Ground ground){
  landings.clear();landingIndex.clear();
  for(const auto& r:strips)for(bool last:{false,true}){
   auto& cap=last?r.samples.back():r.samples.front();
   auto& near=last?r.samples[r.samples.size()-2]:r.samples[1];
   XY out=(cap.p-near.p).unit();
   if(std::abs(ground(cap.p)-cap.z)>.02)continue;
   double grade=std::clamp((ground(cap.p+out*7.)-cap.z)/7.,-.095,.095);
   double mismatch=0.;
   for(double sign:{-1.,1.}){
    XY p=cap.p+cap.n*(sign*r.half);
    mismatch=std::max(mismatch,std::abs(ground(p)-cap.z));
   }
   if(mismatch<.18)continue;
   double span=r.edge+15.;
   for(int x=bin(cap.p.x-span);x<=bin(cap.p.x+span);++x)
    for(int y=bin(cap.p.y-span);y<=bin(cap.p.y+span);++y)
     landingIndex[id(x,y)].push_back(int(landings.size()));
   // Both six-lane portals sit across the DEM gradient. A crossfall
   // of up to 1.6 m within the road polygon is terrain bleed.
   bool wideTie=r.way==554727794ULL||r.way==200887837ULL;
   landings.push_back({cap.p,out,cap.z,grade,r.edge,wideTie});
  }
 }
 bool closeToLanding(XY p)const{
  return !landings.empty()&&landingIndex.count(id(bin(p.x),bin(p.y)));
 }
 bool bankFit=false;
 // South bank at Hangang Bridge. The 50 m DEM crosses the water's
 // edge, Olympic-daero and the higher Yangnyeong-ro landing in one cell.
 // Model the lower shelf only under the verified bridge spans.
 static double embankment(XY p,double current){
  if(p.x<=-1990.||p.x>=-1650.||p.y<=6530.||p.y>=6760.)return current;
  const double x=p.x+1821.067,y=p.y-6672.436;
  const double along=x*.924+y*.382,bank=y*.924-x*.382;
  auto ramp=[](double v){v=std::clamp(v,0.,1.);return v*v*(3.-2.*v);};
  double share=ramp((143.-std::abs(along))/65.)*ramp((15.-bank)/9.)*ramp((bank+72.)/30.);
  return current+share*std::min(0.,-34.8-current);
 }
 // On the Sinjeong-ro slip lane the 50 m elevation grid follows the hillside rather
 // than the short curved on-ramp. Join the actual two end levels along
 // the rendered 68 m centerline, blending out over the verge. This is
 // a modeled grade, not a surveyed longitudinal profile.
 static double sinjeongEntry(XY p,double z){
  if(p.x< -13059.||p.x> -12990.||p.y<7519.||p.y>7584.)return z;
  static constexpr XY line[]={{-13048.89,7574.},{-13042.77,7563.34},{-13037.08,7554.11},
                              {-13030.23,7546.28},{-13021.94,7540.36},{-13010.35,7533.97},{-13000.,7529.02}};
  double best=81.,run=0.,at=0.;
  for(int j=1;j<=6;j++){
   XY a=line[j-1],d=line[j]-a;
   double t=std::clamp((p-a).dot(d)/d.size2(),0.,1.),len=d.length();
   double dist=(p-a-d*t).size2();
   if(dist<best){best=dist;at=run+t*len;}
   run+=len;
  }
  if(best>=81.)return z;
  auto smooth=[](double t){t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);};
  double u=at/run;
  double h=2.465556+7.39986*(.81*u+.19*smooth(u));
  double w=smooth((9.-std::sqrt(best))/7.35);
  w*=smooth(at/5.)*smooth((run-at)/6.);
  return z+w*(h-z);
 }
 double joinTerrain(XY p,double raw)const{
  if(bankFit)raw=embankment(p,raw);
  auto finish=[&](double z){return bankFit?sinjeongEntry(p,z):z;};
  if(landings.empty())return finish(raw);
  auto found=landingIndex.find(id(bin(p.x),bin(p.y)));
  if(found==landingIndex.end())return finish(raw);
  double result=raw,best=0.;
  for(int k:found->second){
   const auto& h=landings[k];
   XY d=p-h.centre;
   double along=h.out.dot(d),offset=std::abs(h.out.det(d));
   double extent=std::max({0.,-along/3.,along/(h.wideTie?19.:11.),(offset-h.width)/5.});
   if(extent>=1.)continue;
   double weight=1.-extent*extent*(3.-2.*extent);
   double target=h.level+along*h.grade;
   // Fade out before adjacent high ground. A hard cutoff would create
   // a second step at the edge of the fitted surface.
   double fade=std::clamp((std::abs(target-raw)-(h.wideTie?2.15:.72))/.54,0.,1.);
   weight*=1.-fade*fade*(3.-2.*fade);
   if(weight<=best)continue;
   result=raw+(target-raw)*weight;
   best=weight;
  }
  return finish(result);
 }
 // Scheduled services carry a surveyed XY polyline and no vertical
 // samples. A road trench can otherwise let a car appear directly under
 // the bus, then trap both when it returns to the surface. Accept a
 // complete aligned ribbon between two terrain ties only. An isolated
 // nearby segment or the crossing street on the roof is insufficient.
 Hit servicePavement(XY p,XY u)const{
  Hit best;
  auto row=bins.find(id(bin(p.x),bin(p.y)));
  if(row==bins.end())return {};
  double score=1.e8,minLevel=1.e8,maxLevel=-1.e8;
  for(const auto& [i,k]:row->second){
   const auto& r=strips[i];
   if(r.kind==Viaduct||r.localLane()||r.half<1.5)continue;
   const auto& a=r.samples[k-1];const auto& b=r.samples[k];
   XY d=b.p-a.p;
   double along=(p-a.p).dot(d)/d.size2();
   if(along<-.02||along>1.02)continue;
   double t=std::clamp(along,0.,1.);
   double parallel=u.dot(d.unit());
   if((r.one?parallel:std::abs(parallel))<.958)continue;
   double dist=(p-a.p-d*t).length();
   if(dist+1.23>r.half+.08)continue;
   double height=a.z+(b.z-a.z)*t;
   // Reject parallel pavements with different vertical assignments.
   minLevel=std::min(minLevel,height);
   maxLevel=std::max(maxLevel,height);
   if(maxLevel-minLevel>.42)return {};
   double rank=dist/r.half+8.*(1.-std::abs(parallel));
   if(rank>=score)continue;
   score=rank;best={&r,i,k,dist,height,a.s+(b.s-a.s)*t,0.,r.half};
  }
  return best;
 }
 struct ServiceSection{int begin,end;double depth,span;};
 template<class Ground> std::vector<ServiceSection> fitService(SeoulRoads::Path& service,
                                                             double start,double end,Ground ground)const{
  std::vector<ServiceSection> report;
  auto& q=service.track;
  // This routine is for raw transit paths. It must never replace the
  // height on a navigated route or retain an earlier transit adjustment.
  for(auto& v:q)if(v.id!=0)return {};
  for(auto& v:q)v.z=0.;
  std::vector<double> offsets(q.size());
  int begin=-1;
  double last=0.,deepest=0.;
  auto finish=[&](int k){
   if(begin<0)return;
   double span=q[k].s-q[begin].s;
   if(span>=17.&&deepest>.22&&std::abs(offsets[begin])<.46&&std::abs(offsets[k])<.46){
    bool valid=true;
    for(int h=begin;h<=k;h++){
     if((std::abs(q[h].s-start)<5.5||std::abs(q[h].s-end)<5.5)&&std::abs(offsets[h])>.24)valid=false;
    }
    if(valid){
     // The terrain datum can vary across several lanes at a portal.
     // Bring the outer lane back to the exact unsplit surface smoothly.
     for(int h=begin;h<=k;h++){
      auto fade=[](double ds){double f=std::max(0.,1.-ds/6.);return f*f*(3.-2.*f);};
      q[h].z=offsets[h]-offsets[begin]*fade(q[h].s-q[begin].s)-offsets[k]*fade(q[k].s-q[h].s);
     }
     report.push_back({begin,k,deepest,span});
    }
   }
   begin=-1;deepest=0.;
  };
  for(int j=0;j<int(q.size());j++){
   auto& v=q[j];
   if(!bins.count(id(bin(v.p.x),bin(v.p.y)))){finish(j-1);continue;}
   auto hit=servicePavement(v.p,(q[std::min(j+1,int(q.size())-1)].p-q[std::max(0,j-1)].p).unit());
   if(!hit.road){finish(j-1);continue;}
   if(begin>=0){
    double ds=v.s-q[j-1].s;
    if(ds>4.||std::abs(hit.level-last)>.148*ds+.025)finish(j-1);
   }
   if(begin<0)begin=j;
   last=hit.level;offsets[j]=last-ground(v.p);
   deepest=std::max(deepest,std::abs(offsets[j]));
  }
  finish(int(q.size())-1);
  return report;
 }
 // Pick by last height as well as lateral position. A street across a
 // tunnel roof or below a flyover never becomes a ramp by proximity.
 Hit find(XY p,double height,double slack=.45,double tolerance=1.08,double fit=0.)const{
  Hit best;
  auto found=bins.find(id(bin(p.x),bin(p.y)));
  if(found==bins.end())return best;
  double score=1.e9;
  for(const auto& [i,k]:found->second){
   const auto& r=strips[i];
   auto& a=r.samples[k-1];auto& b=r.samples[k];
   XY d=b.p-a.p;double along=(p-a.p).dot(d)/d.size2(),t=std::clamp(along,0.,1.);
   double level=a.z+(b.z-a.z)*t;
   double dz=std::abs(level-height);
   if(dz>tolerance)continue;
   XY local=p-a.p-d*t;
   double scale=r.localLane()?(1.-t)*a.n.length()+t*b.n.length():1.;
   double half=r.half*scale;
   if(local.size2()>(half+slack)*(half+slack))continue;
   // Do not grow a square or circular road into a nearby cross street.
   // Test the full strip's end planes. Testing just its first and last
   // segments lets the penultimate segment catch the bumper past the seam.
   const auto& first=r.samples.front();const auto& last=r.samples.back();
   if(a.s<r.edge+slack&&(p-first.p).det(first.n)<-.24)continue;
   if(last.s-b.s<r.edge+slack&&(p-last.p).det(last.n)>.24)continue;
   double dist=local.length();
   if(fit>0.&&dist+fit>half+.12)continue;
   // Where a side road fans into the main lane, prefer the pavement with
   // room for the vehicle. The closest centreline alone can be misleading.
   double rank=dist/half+dz*.76+std::max(0.,1.-(half-dist))*2.8;
   if(rank>=score)continue;
   score=rank;
   best={&r,i,k,dist,level,a.s+(b.s-a.s)*t,local.dot(a.n)/scale,half};
  }
  return best;
 }
 // Tree coordinates and terrain heights are independent datasets. Keep
 // mapped trees above a buried tube. Reject roots inside the lining and
 // crowns that would intersect the carriageway or the visible ceiling.
 bool clipsBore(XY p,double root,double reach,double height)const{
  auto found=bins.find(id(bin(p.x),bin(p.y)));
  if(found==bins.end())return false;
  for(auto [i,k]:found->second){
   const auto& r=strips[i];
   if(!r.covered())continue;
   const auto& a=r.samples[k-1];const auto& b=r.samples[k];
   XY delta=b.p-a.p;
   double t=std::clamp((p-a.p).dot(delta)/delta.size2(),0.,1.);
   double z=a.z+(b.z-a.z)*t+.137;
   if(root>=z+r.headroom()+.21||root+height<z)continue;
   double extent=r.edge+std::clamp(reach,.2,4.);
   if((p-a.p-delta*t).size2()<=extent*extent)return true;
  }
  return false;
 }
 // A car cannot enter a trench laterally at the higher street elevation.
 // Leave other layers (including the covered ceiling) independently usable.
 bool aboveCut(XY p,double height,double r)const{
  auto found=bins.find(id(bin(p.x),bin(p.y)));
  if(found==bins.end())return false;
  for(const auto& [i,k]:found->second){
   const auto& strip=strips[i];if(strip.kind!=Open||strip.apron(k))continue;
   const auto& a=strip.samples[k-1];const auto& b=strip.samples[k];
   XY d=b.p-a.p;
   double u=(p-a.p).dot(d)/d.size2();
   if(u<0||u>1||std::abs(height-(a.z+(b.z-a.z)*u))<.87)continue;
   double edge=strip.localLane()?strip.edge*(a.n.length()*(1.-u)+b.n.length()*u):strip.edge;
   if((p-a.p-d*u).size2()<(edge+r)*(edge+r))return true;
  }
  return false;
 }
 // Pin each corrected station to the corresponding directed link, deck
 // sample and original height. A partial or stale file cannot change either.
 bool loadForks(SeoulRoads::Network& net,const uint8_t* bytes,size_t size){
  if(!bytes||size<8)return false;
  size_t at=0;
  auto read=[&]<class T>(T& v){std::memcpy(&v,bytes+at,sizeof(T));at+=sizeof(T);};
  int magic,count;read(magic);read(count);
  if(magic!=0x31464b50||count<1||count>100)return false;
  struct Update{Strip* lane;int first,last;std::vector<std::pair<int,double>> values;};
  std::vector<Update> updates;
  std::unordered_set<uint64_t> seen;
  for(int i=0;i<count;i++){
   if(size-at<20)return false;
   uint64_t way;int n,first,last;read(way);read(n);read(first);read(last);
   if(!way||!seen.insert(way).second||n<6||n>4096||size-at<24u*n||
      first<0||first>=n-2||last<=first+1||last>=n||((first==0)==(last==n-1)))return false;
   Strip* road=nullptr;
   for(auto& r:strips)if(r.way==way){
    if(road||r.kind!=Viaduct||r.samples.size()!=size_t(n)||r.onGradeStart||r.onGradeEnd)return false;
    road=&r;
   }
   if(!road)return false;
   Update row{road,first,last,{}};
   int expected=-1;
   for(int j=0;j<n;j++){
    int node,edge;float x,y,prior,level;
    read(node);read(edge);read(x);read(y);read(prior);read(level);
    if(node<0||node>=int(net.nodes.size())||(j&&node!=expected))return false;
    const auto& position=net.nodes[node];const auto& sample=road->samples[j];
    if(!((XY{x,y}-position.p).length()<.004&&(position.p-sample.p).length()<.004&&
         std::abs(position.z-prior)<.004&&std::abs(sample.z-prior)<.004&&std::abs(level-prior)<5.))return false;
    if((!j||j==n-1)&&std::abs(level-prior)>.001)return false;
    if(j&&std::abs(row.values.back().second-level)>.115*(sample.s-road->samples[j-1].s))return false;
    row.values.emplace_back(node,level);
    if(j==n-1){if(edge!=-1)return false;continue;}
    if(edge<0||edge>=int(net.links.size()))return false;
    const auto& arc=net.links[edge];
    if(arc.way!=way||arc.a!=node||(arc.flags&(2|64))!=(2|64)||arc.lanes!=road->lanes)return false;
    expected=arc.b;
   }
   updates.push_back(std::move(row));
  }
  if(at!=size)return false;
  for(auto& row:updates){
   auto& r=*row.lane;
   r.onGradeStart=row.first;
   r.onGradeEnd=int(row.values.size())-1-row.last;
   for(size_t j=1;j+1<row.values.size();j++){
    auto [node,level]=row.values[j];
    net.nodes[node].z=r.samples[j].z=level;
   }
  }
  return true;
 }
 bool load(const uint8_t* bytes,size_t size){
  Map candidate;
  if(!candidate.parse(bytes,size))return false;
  *this=std::move(candidate);return true;
 }
 // Independently generated openings may share tiles, never a cut cell.
 // Parse the complete overlay before mutating the loaded street surfaces.
 bool augment(const uint8_t* bytes,size_t size,bool includesApproaches=false){
  Map layer;
  if(strips.empty()||!layer.parse(bytes,size,!includesApproaches))return false;
  for(const auto& [key,src]:layer.tiles){
   auto old=tiles.find(key);
   if(old==tiles.end())continue;
   for(int k:src.cut)if(old->second.cut.count(k))return false;
   for(const auto& incoming:src.ranges)for(const auto& existing:old->second.ranges)
    if(incoming.road==existing.road&&incoming.first<=existing.last&&existing.first<=incoming.last)return false;
  }
  int start=int(strips.size());
  strips.insert(strips.end(),layer.strips.begin(),layer.strips.end());
  for(const auto& [key,src]:layer.tiles){
   auto& dst=tiles[key];
   dst.ranges.insert(dst.ranges.end(),src.ranges.begin(),src.ranges.end());
   dst.cut.insert(src.cut.begin(),src.cut.end());
   dst.faces.insert(dst.faces.end(),src.faces.begin(),src.faces.end());
   dst.sides.insert(dst.sides.end(),src.sides.begin(),src.sides.end());
   for(auto [j,k]:src.spans)dst.spans.emplace_back(j+start,k);
  }
  for(const auto& [key,rows]:layer.bins){
   auto& dst=bins[key];for(auto [j,k]:rows)dst.emplace_back(j+start,k);
  }
  return true;
 }
 // Regrade a known approach in place. Preserve the way and every node ID.
 // A shared surface street may touch an endpoint, but must not be dragged
 // into a cutting by a new grade on a different way.
 bool gradeApproach(SeoulRoads::Network& net,uint64_t way)const{
  const Strip* road=nullptr;
  for(const auto& strip:strips)if(strip.way==way&&strip.kind==Open){
   if(road)return false;
   road=&strip;
  }
  if(!road)return false;
  std::unordered_map<int,double> heights;
  std::vector<int> selected;
  for(int k=0;k<int(net.links.size());k++){
   const auto& link=net.links[k];
   if(link.way!=way)continue;
   if((link.flags&(2|32|64|128))||link.lanes!=road->lanes||std::abs(link.width-road->half*2.)>.02)return false;
   selected.push_back(k);
   for(int node:{link.a,link.b})if(!heights.count(node)){
    const auto& source=net.nodes[node];double delta=.045*.045;
    for(const auto& v:road->samples){
     double distance=(source.p-v.p).size2();
     if(distance<delta){delta=distance;heights[node]=v.z;}
    }
    if(!heights.count(node)||std::abs(source.z-heights[node])>18.)return false;
   }
  }
  if(selected.empty())return false;
  for(const auto& link:net.links)if(link.way!=way)
   for(int node:{link.a,link.b})if(heights.count(node)&&std::abs(net.nodes[node].z-heights[node])>.03)return false;
  for(auto [node,height]:heights)net.nodes[node].z=height;
  for(int k:selected)net.links[k].flags|=SeoulRoads::Network::gradedFlag;
  return true;
 }
private:
 bool parse(const uint8_t* bytes,size_t size,bool supplement=false){
  if(!bytes||size<16||size>8000000u)return false;
  size_t at=0;
  auto take=[&]<class T>(T& v){std::memcpy(&v,bytes+at,sizeof(T));at+=sizeof(T);};
  auto i=[&](){int v;take(v);return v;};
  auto f=[&](){float v;take(v);return double(v);};
  int magic=i(),paths=i(),intervals=i(),maps=i();
  // Extended lower approaches occupy 131 terrain tiles. Keep the
  // per-tile size limits and bound the city-wide packet separately.
  if(magic!=0x47524432||paths<1||paths>500||(supplement?intervals!=0:intervals<1)||intervals>5000||maps<1||maps>256)return false;
  for(int j=0;j<paths;j++){
   if(at+40>size)return false;
   Strip r;take(r.way);r.kind=i();r.name=i();r.lanes=i();r.limit=i();int one=i(),rows=i();
   r.one=one!=0;r.half=f();r.edge=f();
   if(!r.way||r.kind<0||r.kind>Rail||r.name<0||r.name>5||r.lanes<1||r.lanes>8||r.limit<10||r.limit>100||
     one<0||one>1||!(r.half>(r.localLane()?1.28:1.49)&&r.half<=18&&r.edge>r.half&&r.edge<=22.)||rows<2||rows>2000||at+24u*rows>size)return false;
   for(int k=0;k<rows;k++){
    Station v{{f(),f()},{f(),f()},f(),f()};
    if(!std::isfinite(v.p.size2()+v.n.size2()+v.z+v.s)||v.p.length()>40000.||std::abs(v.z)>900.||
       (r.localLane()?(v.n.length()<.999||v.n.length()>1.361):std::abs(v.n.length()-1.)>.002)||(!k&&v.s!=0.))return false;
    if(k){
     const auto& a=r.samples.back();
     double ds=v.s-a.s;
     if(ds<.08||ds>12.||std::abs(ds-(v.p-a.p).length())>.018||std::abs(v.z-a.z)>(r.localLane()?.19:.13)*ds)return false;
     XY centre=(a.p+v.p)*.5;
     tiles[id(int(std::floor(centre.x/1000.)),int(std::floor(centre.y/1000.)))].spans.emplace_back(j,k);
     double rad=r.edge+ds+4.;
     for(int x=bin(centre.x-rad);x<=bin(centre.x+rad);x++)for(int y=bin(centre.y-rad);y<=bin(centre.y+rad);y++)
      bins[id(x,y)].emplace_back(j,k);
    }
    r.samples.push_back(v);
   }
   strips.push_back(std::move(r));
  }
  for(int k=0;k<intervals;k++){
   if(at+44>size)return false;
   int x=i(),y=i();Interval r{i(),i(),i(),{f(),f()},{f(),f()},0};take(r.way);
   if(!r.way||x< -60||x>60||y< -60||y>60||r.road<0||r.first<1||r.last<r.first||
      !std::isfinite(r.a.size2()+r.b.size2()))return false;
   tiles[id(x,y)].ranges.push_back(r);
  }
  for(int j=0;j<maps;j++){
   if(at+20>size)return false;
   int x=i(),y=i(),cells=i(),faces=i(),walls=i();
   if(x< -60||x>60||y< -60||y>60||cells<0||cells>10000||faces<0||faces>100000||walls<0||walls>100000||
       at+4u*cells+36u*faces+32u*walls>size)return false;
   auto& box=tiles[id(x,y)];
   for(int k=0;k<cells;k++){
    int cell=i();if(cell<0||cell>=10000||!box.cut.insert(cell).second)return false;
   }
   box.faces.resize(faces);box.sides.resize(walls);
   for(auto& a:box.faces)for(auto& q:a){take(q);if(!std::isfinite(q)||std::abs(q)>40000)return false;}
   for(auto& a:box.sides)for(auto& q:a){take(q);if(!std::isfinite(q)||std::abs(q)>40000)return false;}
  }
  return at==size;
 }
};
} // namespace RoadLevels
