#pragma once
#include "CityRoutes.h"
#include <iterator>

// The service road at 400 Cheonggyecheon-ro is tagged covered=yes, layer=-1.
// It passes under the retail podium and three apartment footprints. Keep the
// buildings solid everywhere outside that corridor. None of these links is
// added to the public route planner.
namespace SeoulRoads::Venezia {
struct Parcel{int x,y,block,vertices;XY lo,hi;};
#include "VeneziaSite.inl"
static_assert(std::size(centre)==std::size(links)+1);
inline constexpr double Edge=2.19;      // Existing road strip, 1.92 m + 0.27 m margin.
inline constexpr double Ceiling=3.55;   // Modeled, not an observed clearance.
inline constexpr uint64_t LowerWay=782610161;

inline const Parcel* parcel(int x,int y,int id){
 if(y!=0||(x!=3&&x!=4))return nullptr;
 for(const auto& v:parcels)if(v.x==x&&v.y==y&&v.block==id)return &v;
 return nullptr;
}
inline bool fits(const Parcel& record,int count,XY lo,XY hi){
 return record.vertices==count&&(lo-record.lo).length()<.026&&(hi-record.hi).length()<.026;
}
// Two short parking aisles over the through lane, not part of it.
// Apply their doors to the retail podium only. No route is promoted
// to the public driving graph by the building cut.
struct Aisle {
 XY start,end;
 int first,last;
 bool contains(XY p,double radius)const{
  const XY d=end-start;
  const double t=std::clamp((p-start).dot(d)/d.size2(),0.,1.);
  return radius>=0.&&radius<Edge&&(p-start-d*t).size2()<=std::pow(Edge-radius,2);
 }
};
inline constexpr Aisle aisles[]={
 {{3968.25,362.26},{3969.87,386.02},457026,457030},
 {{3881.48,385.13},{3883.99,367.46},455836,457032}
};
inline bool upperBay(XY p,double radius){
 for(const auto& bay:aisles)if(bay.contains(p,radius))return true;
 return false;
}
inline bool bind(const Network& roads){
 for(const auto& bay:aisles){
  if(bay.last>=int(roads.links.size()))return false;
  const auto& a=roads.links[bay.first];const auto& e=roads.links[bay.last];
  if(a.way!=(bay.first==457026?909257146ULL:909257147ULL)||a.way!=e.way||
     a.lanes!=1||e.lanes!=1||!(a.flags&2)||!(e.flags&2)||
     (bay.start-roads.nodes[a.a].p).length()>.015||
     (bay.end-roads.nodes[e.b].p).length()>.015)return false;
 }
 for(size_t k=0;k<std::size(links);++k){
  int id=links[k];
  if(id<0||id>=int(roads.links.size()))return false;
  const auto& ar=roads.links[id];
  if(ar.a<0||ar.b<0||ar.a>=int(roads.nodes.size())||ar.b>=int(roads.nodes.size()))return false;
  if(ar.way!=(k<2?1185464660ULL:LowerWay)||ar.lanes!=1||
     ar.flags!=((k>=2&&k<9)?72:8)||!(std::abs(ar.width-3.84)<.01)||
     (k&&roads.links[links[k-1]].b!=ar.a)||
     !((roads.nodes[ar.a].p-centre[k]).length()<.015&&(roads.nodes[ar.b].p-centre[k+1]).length()<.015))return false;
 }
 return true;
}
inline bool inside(XY p,double radius){
 if(!(p.x>3763.&&p.x<4093.&&p.y>357.&&p.y<390.&&radius>=0.&&radius<Edge))return false;
 double room=Edge-radius;
 for(size_t j=1;j<std::size(centre);j++){
  auto a=centre[j-1],d=centre[j]-a;
  auto u=std::clamp((p-a).dot(d)/d.size2(),0.,1.);
  if((p-a-d*u).size2()<=room*room)return true;
 }
 return false;
}

// Intersect a facade with the swept road width. The end discs close
// the wedge between adjacent spans on the inside and outside of a bend.
using Cut=std::pair<double,double>;
inline std::vector<Cut> openings(XY a,XY b,bool parking=false){
 constexpr double radius=Edge+.035;
 std::vector<Cut> parts;
 auto ab=b-a;
 auto add=[&](double lo,double hi){
  lo=std::max(lo,0.);hi=std::min(hi,1.);
  if(hi>lo+1.e-8)parts.emplace_back(lo,hi);
 };
 if(ab.size2()<1.e-8)return {};
 auto path=[&](const auto& contour){
 for(size_t j=0;j<std::size(contour);++j){
  auto p=a-contour[j];
  double foot=-ab.dot(p)/ab.size2();
  double r=radius*radius-(p+ab*foot).size2();
  if(r>0.){
   double ds=std::sqrt(r/ab.size2());
   add(foot-ds,foot+ds);
  }
  if(!j)continue;
  auto v=contour[j-1]-contour[j],axis=v.unit();
  double lo=0.,hi=1.;
  auto clip=[&](double x,double slope,double mn,double mx){
   if(std::abs(slope)<1.e-9)return x>=mn&&x<=mx;
   double t=(mn-x)/slope,u=(mx-x)/slope;
   lo=std::max(lo,std::min(t,u));hi=std::min(hi,std::max(t,u));
   return lo<hi;
  };
  if(clip(axis.dot(p),axis.dot(ab),0.,v.length())&&
     clip(axis.det(p),axis.det(ab),-radius,radius))add(lo,hi);
 }
 };
 path(centre);
 if(parking)for(const auto& bay:aisles){
  const XY approach[]={bay.start,bay.end};
  path(approach);
 }
 std::sort(parts.begin(),parts.end());
 std::vector<Cut> result;
 for(auto part:parts){
  if(result.empty()||part.first>result.back().second+1.e-6)result.push_back(part);
  else result.back().second=std::max(part.second,result.back().second);
 }
 return result;
}
// Frontage signs, windows and awnings are a different mesh from the
// parcel wall. Intersect the entire 1.1 m extrusion, not just the anchor.
// A projected bay is thinner than the swept diameter, so if a road
// touches the inside, one of these four sides must also be touched.
inline bool frontage(XY p,XY axis,double width,bool parking=false){
 auto front=XY{axis.y,-axis.x}*1.10;
 auto l=p-axis*(width*.5+.045),r=p+axis*(width*.5+.045);
 return !openings(l,r,parking).empty()||!openings(l+front,r+front,parking).empty()||
        !openings(l,l+front,parking).empty()||!openings(r,r+front,parking).empty();
}
} // namespace SeoulRoads::Venezia

