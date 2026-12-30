#pragma once
#include "CoveredAccess.h"

// Probe the independent collision boundary and the actual wall cutter at
// 5 cm intervals. Reject any plan which exposes the rest of the footprint.
static void accessTests(SeoulRoads::Network& net,const RoadLevels::Map& world){
 namespace V=SeoulRoads::Venezia;
 LANE_CHECK(V::bind(net));
 // Upper parking access is local to the podium. The lower through
 // lane has its own clearance envelope, even where the two coincide.
 for(const auto& bay:V::aisles){
  const auto dir=(bay.end-bay.start).unit();const SeoulRoads::XY right{-dir.y,dir.x};
  for(double s=0;s<=(bay.end-bay.start).length();s+=.05){
   const auto point=bay.start+dir*s;
   LANE_CHECK(V::upperBay(point,.92)&&V::upperBay(point+right*1.1,.91));
   LANE_CHECK(!V::upperBay(point+right*1.49,.91));
   LANE_CHECK(!V::openings(point-right*3.,point+right*3.,true).empty());
  }
 }
 LANE_CHECK(!V::upperBay({3909.46,367.88},.91));
 LANE_CHECK(!V::inside({3969.06,374.2},.91));
 LANE_CHECK(V::frontage({3969.06,374.2},{1.,0.},4.4,true));
 for(int k:V::links){
  auto& e=net.links[k];
  auto before=e;
  e.b=e.a;LANE_CHECK(!V::bind(net));e=before;
  e.flags^=8;LANE_CHECK(!V::bind(net));e=before;
  e.width+=.5;LANE_CHECK(!V::bind(net));e=before;
  e.way+=1;LANE_CHECK(!V::bind(net));e=before;
 }
 for(auto& lot:V::parcels){
  LANE_CHECK(V::parcel(lot.x,lot.y,lot.block)==&lot);
  LANE_CHECK(V::fits(lot,lot.vertices,lot.lo,lot.hi));
  LANE_CHECK(!V::fits(lot,lot.vertices-1,lot.lo,lot.hi));
  LANE_CHECK(!V::fits(lot,lot.vertices,lot.lo,lot.hi+XY{.05,0}));
 }
 LANE_CHECK(!V::parcel(3,0,94)&&!V::parcel(4,1,3));
 LANE_CHECK(!V::inside({0,0},.9)&&!V::inside(V::centre[1],-1.));
 double at=0;
 int slices=0;
 for(size_t i=1;i<std::size(V::centre);++i){
  auto a=V::centre[i-1],b=V::centre[i],d=b-a;
  int n=int(std::ceil(d.length()/.05));
  for(int j=0;j<=n;j++){
   auto p=a+d*(double(j)/n);
   auto normal=d.unit().right();
   LANE_CHECK(V::inside(p,.92)&&V::inside(p+normal*.9,.92)&&V::inside(p-normal*.9,.92));
   LANE_CHECK(!V::inside(p+normal*3.,.92)&&!V::inside(p-normal*3.,.92));
   for(double sign:{1.,-1.}){
    auto holes=V::openings(p-normal*(7.*sign),p+normal*(7.*sign));
    LANE_CHECK(holes.size()==1);
    LANE_CHECK(holes[0].first>.30&&holes[0].first<.35&&holes[0].second>.65&&holes[0].second<.7);
   }
   LANE_CHECK(V::frontage(p,normal,4.6));
   LANE_CHECK(!V::frontage(p+normal*7.,normal,4.6));
   slices++;
  }
  at+=d.length();
 }
 LANE_CHECK(std::abs(at-326.189)<.002&&V::openings({4100,0},{4100,450}).empty());
 const auto& main=world.strips.at(383);
 LANE_CHECK(main.way==V::LowerWay&&main.kind==RoadLevels::Open&&main.one&&main.lanes==1);
 LANE_CHECK(main.samples.size()==94&&std::abs(main.edge-V::Edge)<.002);
 for(auto& q:main.samples)LANE_CHECK(V::inside(q.p,.92));
 for(size_t j=1;j<main.samples.size();j++){
  auto a=main.samples[j-1].p,b=main.samples[j].p,m=(a+b)*.5,u=(b-a).unit();
  LANE_CHECK(V::inside(m,.92)&&V::inside(m-u*1.49,.85)&&V::inside(m+u*1.49,.85));
 }
 std::printf("Covered driveway %.3f m, %d slices, %zu road samples, 4 parcel identities.\n",at,slices,main.samples.size());
}

