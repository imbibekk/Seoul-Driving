#include "StreetTangents.h"
#include "StreetAttention.h"
#include "Courier.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace Hongdae;
using V=StreetTangents::Vec;
struct Point {double X,Y,Z;};
static std::vector<uint8_t> bytes(const char* name){
 std::ifstream file(name,std::ios::binary);
 return {std::istreambuf_iterator<char>(file),{}};
}
int main(){
 StreetTangents basis;
 std::vector<V> scratch;
 std::vector<Point> pos,norm;
 // A quarter turn, a mirrored island and a collapsed UV face. A reversed
 // index order alone should not be confused with a mirrored UV.
 WalkCycle sample;
 sample.count=3;
 sample.triangles={0,1,2};
 pos={{3.,5.,8.},{3.,6.,8.},{2.,5.,8.}};
 norm.assign(3,{0.,0.,1.});
 for(int i=0;i<3;++i){
  sample.uv={0,0,1,0,0,float(1-i)};
  basis.bind(sample);
  size_t j=0;
  basis.pose(pos,norm,scratch,[&](V t,bool flip){
   assert(std::abs(t.dot(t)-1.)<1.e-9&&t.z==0.);
   if(i!=1)assert(std::abs(t.y-1.)<1.e-9);
   assert(flip==(i==2));
   ++j;
  });
  assert(j==3);
 }
 const auto walk=bytes("Content/StreetData/walk.bin"),courier=bytes("Content/StreetData/courier.bin");
 CourierSet actor;FootTraffic crowd;
 assert(crowd.load(walk.data(),walk.size())&&actor.load(courier.data(),courier.size()));
 size_t count=0,frames=0;
 auto vertex=[&](size_t i,double x,double y,double z,double nx,double ny,double nz){
  pos[i]={x*100.,y*100.,z*100.};
  V normal=V{nx,ny,nz}.unit({0.,0.,1.});
  norm[i]={normal.x,normal.y,normal.z};
 };
 auto prepare=[&](const WalkCycle& clip){
  basis.bind(clip);
  assert(basis.faces.size()>.98*clip.triangles.size()/3);
  pos.resize(clip.count);norm.resize(clip.count);
 };
 auto verify=[&](){
  size_t j=0;
  basis.pose(pos,norm,scratch,[&](V t,bool flip){
   const Point n=norm[j];
   assert(std::abs(t.dot(t)-1.)<1.e-8);
   assert(std::abs(t.dot({n.X,n.Y,n.Z}))<1.e-7);
   assert(flip==(basis.direction[j]<0));
   ++j;
  });
  assert(j==pos.size());count+=j;frames++;
 };
 for(size_t i=0;i<=crowd.clips.size();++i){
  bool guide=i==crowd.clips.size();
  const auto& clip=crowd.clips[guide?0:i];
  prepare(clip);
  for(int k=0;k<64;k++){
   double phase=k/64.,weight=guide?0.:std::min(1.,std::abs(k-33.)/9.);
   auto a=StreetAttention::pose(clip,phase,weight,i,k*.188,crowd.routes[0].at(phase*15.),guide);
   clip.sample(phase,[&](size_t v,double x,double y,double z,double nx,double ny,double nz){
    a.apply(clip.rest(v),x,y,z,nx,ny,nz);vertex(v,x,y,z,nx,ny,nz);
   },weight);verify();
  }
 }
 prepare(actor.clips[0]);
 for(int k=0;k<64;k++)for(double blend:{0.,.5,1.}){
  actor.pose(0,k/64.,std::min(1.,k/21.),blend,vertex);verify();
 }
 std::cout<<count<<" moving tangents checked across "<<frames<<" walking, reading and courier poses\n";
}
