#pragma once
#include "FootTraffic.h"

namespace Hongdae {
// The clip's UVs are fixed. Precompute the linear coefficients of dP/dU
// weighted by UV area. Pose positions enter only in the multiply-adds.
// Never weld positions across a UV seam. Mirrored charts need the sign of
// cross(N,T) relative to dP/dV, even when the world-space pose rotates.
struct StreetTangents {
 struct Face {
  uint16_t a,b,c;
  float left,right;
 };
 std::vector<Face> faces;
 std::vector<int8_t> direction;
 void bind(const WalkCycle& clip){
  faces.clear();
  faces.reserve(clip.triangles.size()/3);
  direction.assign(clip.count,1);
  std::vector<float> dominant(clip.count,0.f);
  for(size_t j=0;j<clip.triangles.size();j+=3){
   auto a=clip.triangles[j],b=clip.triangles[j+1],c=clip.triangles[j+2];
   auto& uv=clip.uv;
   float du=uv[2*b]-uv[2*a],dv=uv[2*b+1]-uv[2*a+1];
   float eu=uv[2*c]-uv[2*a],ev=uv[2*c+1]-uv[2*a+1];
   float det=du*ev-dv*eu;
   if(!std::isfinite(det)||std::abs(det)<1.e-12f)continue;
   int8_t sign=det<0.f?-1:1;
   for(auto i:{a,b,c}){
    if(std::abs(det)>dominant[i]){
     dominant[i]=std::abs(det);
     direction[i]=sign;
    }
   }
   faces.push_back({a,b,c,sign*ev,-sign*dv});
  }
 }
 struct Vec {
  double x,y,z;
  void add(Vec v){x+=v.x;y+=v.y;z+=v.z;}
  double dot(Vec v)const{return x*v.x+y*v.y+z*v.z;}
  Vec unit(Vec fallback)const{
   const double d=dot(*this);
   if(!(d>1.e-26))return fallback;
   double inv=1./std::sqrt(d);
   return {x*inv,y*inv,z*inv};
  }
 };
 // Accept either UE vectors or the plain XYZ records in the portable test.
 // Normals are unit length on entry. Scratch is owned by the driver.
 template<class Buffer,class Output>
 void pose(const Buffer& positions,const Buffer& normals,std::vector<Vec>& scratch,Output write)const{
  scratch.assign(direction.size(),{0.,0.,0.});
  for(const auto& f:faces){
   auto& a=positions[f.a];auto& b=positions[f.b];auto& c=positions[f.c];
   const Vec t{(b.X-a.X)*f.left+(c.X-a.X)*f.right,
               (b.Y-a.Y)*f.left+(c.Y-a.Y)*f.right,
               (b.Z-a.Z)*f.left+(c.Z-a.Z)*f.right};
   scratch[f.a].add(t);scratch[f.b].add(t);scratch[f.c].add(t);
  }
  for(size_t i=0;i<direction.size();++i){
   const auto& n=normals[i];
   Vec t=scratch[i];
   const double p=t.dot({n.X,n.Y,n.Z});
   t.x-=p*n.X;t.y-=p*n.Y;t.z-=p*n.Z;
   if(!(t.dot(t)>1.e-26)){
    t=std::abs(n.Z)<.8?Vec{-n.Y,n.X,0.}:Vec{n.Z,0.,-n.X};
   }
   write(t.unit({1.,0.,0.}),direction[i]<0);
  }
 }
};
}
