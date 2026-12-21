#pragma once
#include "CityRoutes.h"

namespace SeoulPaint {
using SeoulRoads::XY;
struct Vertex { XY p,uv; };
struct Corner { XY p; double z; };
// Clip a convex paint polygon to one road triangle. Its final UVs are interpolated
// in the plane of the marking and its elevation comes from that exact triangle.
template<class Add> int clip(const Vertex (&quad)[4],Corner a,Corner b,Corner c,Add add){
 const double denom=(b.p-a.p).det(c.p-a.p);
 if(std::abs(denom)<1.e-6)return 0;
 const double winding=denom>0.?1.:-1.;
 Vertex tmp[2][12];
 std::copy(quad,quad+4,tmp[0]);
 Vertex* src=tmp[0];Vertex* dst=tmp[1];
 int n=4;
 const XY ring[]={a.p,b.p,c.p,a.p};
 for(int edge=0;edge<3;edge++){
  const XY base=ring[edge],delta=ring[edge+1]-base;
  auto side=[&](XY q){return winding*delta.det(q-base);};
  int out=0;
  Vertex last=src[n-1];double start=side(last.p);
  for(int j=0;j<n;j++){
   Vertex q=src[j];double end=side(q.p);
   if((start>=0)!=(end>=0)){
    double u=start/(start-end);
    dst[out++]={last.p+(q.p-last.p)*u,last.uv+(q.uv-last.uv)*u};
   }
   if(end>=0)dst[out++]=q;
   start=end;last=q;
  }
  if(out<3)return 0;
  n=out;std::swap(src,dst);
 }
 auto z=[&](XY p){
  const double u=(p-a.p).det(c.p-a.p)/denom;
  const double v=(b.p-a.p).det(p-a.p)/denom;
  return a.z+u*(b.z-a.z)+v*(c.z-a.z);
 };
 int faces=0;
 for(int i=2;i<n;i++){
  const Vertex tri[]={src[0],src[i-1],src[i]};
  if(std::abs((tri[1].p-tri[0].p).det(tri[2].p-tri[0].p))<.00004)continue;
  const double heights[]={z(tri[0].p),z(tri[1].p),z(tri[2].p)};
  add(tri,heights);++faces;
 }
 return faces;
}
}
