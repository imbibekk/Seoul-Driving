#pragma once
#include "FootTraffic.h"
#include <array>
#include <vector>

// Footwear is built in centimetres, in the actor's +X forward, +Y right frame.
// No skeleton is needed. Use the sole vertices in the existing indexed poses
// to recover the basis of each shoe even when two poses are blended.
namespace SeoulShoes {
struct Point {
 double x=0,y=0,z=0;
 Point operator+(Point b)const{return {x+b.x,y+b.y,z+b.z};}
 Point operator-(Point b)const{return {x-b.x,y-b.y,z-b.z};}
 Point operator*(double a)const{return {x*a,y*a,z*a};}
 double dot(Point b)const{return x*b.x+y*b.y+z*b.z;}
 Point cross(Point b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
 double norm()const{return std::sqrt(dot(*this));}
 Point unit()const{return *this*(1./std::max(.00000001,norm()));}
 double ground(double grade,double bank)const{return z-x*grade-y*bank;}
};
struct Pose {
 Point centre,u,v,n;
 double base=0,correction=0;
 Point direction(Point p)const{return u*p.x+v*p.y+n*p.z;}
 Point at(Point p)const{return centre+direction(p);}
};
struct Binding {
 struct Source {uint32_t id;double a,b;};
 struct Cuff {uint32_t id;double weight;};
 std::vector<Source> samples;
 std::vector<Cuff> cuff;
 double dx=0,dy=0,dz=0,length=0,width=0;
 bool bind(const Hongdae::WalkCycle& clip,int side){
  samples.clear();cuff.clear();
  auto rest=[&](uint32_t i){
   auto ptr=clip.xyz.data()+3*((clip.frames-1)*clip.count+i);
   return Point{ptr[0]/120.,ptr[1]/120.,ptr[2]/120.};
  };
  Point mid;
  for(uint32_t i=0;i<clip.count;++i){
   auto q=rest(i);if(q.y*side<=0||q.z>=13.)continue;
   double blend=std::clamp((q.z-7.6)/5.4,0.,1.);
   cuff.push_back({i,1.-blend*blend*(3.-2.*blend)});
   if(q.z>=2.6)continue;
   mid=mid+q;samples.push_back({i,0,0});
  }
  if(samples.size()<32)return false;
  mid=mid*(1./samples.size());
  double xx=0,xy=0,yy=0;
  for(auto item:samples){
   auto d=rest(item.id)-mid;
   xx+=d.x*d.x;xy+=d.x*d.y;yy+=d.y*d.y;
  }
  // Principal axis of the footprint. The toe points forward in the bind pose.
  const double angle=.5*std::atan2(2.*xy,xx-yy);
  Point x{std::cos(angle),std::sin(angle),0},y{-x.y,x.x,0};
  double l=100,r=-100,h=100,t=-100,aa=0,bb=0;
  for(auto& item:samples){
   auto d=rest(item.id)-mid;
   item.a=x.dot(d);item.b=y.dot(d);
   l=std::min(l,item.b);r=std::max(r,item.b);h=std::min(h,item.a);t=std::max(t,item.a);
   aa+=item.a*item.a;bb+=item.b*item.b;
  }
  dx=(h+t)*.5;dy=(l+r)*.5;dz=-mid.z;
  length=t-h;width=r-l;
  if(length<22||length>33||width<8||width>14)return false;
  for(auto& item:samples){item.a/=aa;item.b/=bb;}
  return true;
 }
 template<class Read> Pose solve(Read point,double grade,double bank)const{
  Point a,b,origin;
  double floorZ=1.e6;
  for(auto item:samples){
   auto p=point(item.id);a=a+p*item.a;b=b+p*item.b;origin=origin+p;
   floorZ=std::min(floorZ,p.ground(grade,bank));
  }
  Point u=a.unit(),n=u.cross(b).unit(),v=n.cross(u);
  return {origin*(1./samples.size())+u*dx+v*dy+n*dz,u,v,n,floorZ,0};
 }
 // Keep the continuous trouser surface. Draw the old unstructured toe into
 // the last, with a smooth taper into the untouched fabric at the cuff.
 template<class Read,class Write> void dress(const Pose& f,Read get,Write put)const{
  for(auto item:cuff){
   Point old=get(item.id),d=old-f.centre;
   Point liner=f.at({-.224*length+std::clamp(.55*(d.dot(f.u)+.224*length),-3.,6.9),
    std::clamp(.63*d.dot(f.v),-width*.26,width*.26),std::clamp(d.dot(f.n),4.,12.3)});
   put(item.id,old+(liner-old)*item.weight);
  }
 }
};
struct Vertex{Point p,n;uint32_t rgb;double s,t;};
struct Colour {
 uint32_t quarter,trim,sole,cord,foxing,grip;
};
constexpr Colour swatches[]={
 {0x26303a,0x6c797f,0xd9d3c4,0xd5c8ab,0xbc672f,0x302e2a},
 {0xeee6d7,0xb9b3a7,0xdad3c1,0xfff5da,0x275345,0x63462f},
 {0x602e32,0x391e25,0xd8c9b6,0xd89665,0xebb887,0x371f1c},
 {0x232429,0x38393b,0x333130,0x65615a,0x827967,0x1c1b1e},
 {0x344438,0x22292a,0x95836c,0xfba746,0xadb58c,0x242323},
 {0x1e3657,0x304969,0xdbd3bf,0xebe9d9,0x86bcd0,0x262935},
 {0x8e7152,0x604936,0x44362b,0xd8be89,0xe1ba80,0x272321},
 {0x9e9c99,0x6c6f76,0xf0e8cf,0xf0e8d9,0x8a3d47,0x303336}
};
struct Shoe {
 int piece=0;
 std::vector<Vertex> verts;
 std::vector<int> indices;
 std::vector<Point> underside;
 void face(int a,int b,int c,Point normal){
  auto e=verts[b].p-verts[a].p,d=verts[c].p-verts[a].p;
  if(e.cross(d).dot(normal)>0)std::swap(b,c);
  indices.insert(indices.end(),{a,b,c});
 }
 template<class Surface>void patch(int nx,int ny,Surface surface,uint32_t ink,Point outward){
  const int first=int(verts.size());
  for(int j=0;j<=ny;++j)for(int i=0;i<=nx;++i){
   double a=double(i)/nx,b=double(j)/ny;
   auto at=surface(a,b);
   auto u=surface(std::min(a+.002,1.),b)-surface(std::max(a-.002,0.),b);
   auto v=surface(a,std::min(b+.002,1.))-surface(a,std::max(b-.002,0.));
   auto n=u.cross(v).unit();if(n.dot(outward)<0)n=n*(-1.);
   if(n.norm()<.5)n=outward;
   verts.push_back({at,n,ink,a+2.*piece,b});
   if(i&&j){int q=first+j*(nx+1)+i;face(q-nx-2,q-nx-1,q,n);face(q-nx-2,q,q-1,n);}
  }
 }
 void build(const Binding& rig,int seed,int side){
  verts.clear();indices.clear();underside.clear();
  const auto c=swatches[seed%8];
  const bool boot=seed%8==6||seed%8==4;
  const bool runner=seed%8==0||seed%8==5||seed%8==7;
  const double height=rig.length/28.,width=rig.width*.515;
  const double rise=boot?1.68:runner?.49:0.;
  auto pulse=[](double t){return std::exp(-t*t);};
  // Each channel gives the width, toe spring, stack and upper profile
  // of the last. A cushioned heel and flared ball lead to a rounded toe.
  auto half=[&](double t){
   double taper=std::min(1.,std::min((t+.003)*7.2,(1.004-t)*5.26));
   return width*std::sqrt(taper*(2.-taper))*(.882-.09*pulse((t-.39)*6.)+.132*pulse((t-.698)*6.));
  };
  auto spring=[&](double t){return .91*pulse((t-1.044)*9.)+.41*pulse(t*16.)+.22*pulse((t-.37)*14.);};
  auto stack=[&](double t){return (runner?3.34:boot?3.04:2.5)-.72*t;};
  auto crown=[&](double t){return 2.89+(4.25+rise)*pulse((t-.24)*3.3)+.98*pulse((t-.45)*6.)-1.89*pulse((t-1.021)*8.7);};
  auto shape=[&](double t,double lateral,double z){
   return Point{rig.length*(t-.5),half(t)*lateral+.035*side*width*std::sin(t*6.2831853),height*(z+spring(t))};
  };
  auto skin=[&](double t,double v,double gap=0.){
   double theta=1.57079632679*v;
   return shape(t,std::sin(theta)*(.966-.16*pulse((t-.25)*4.)*(1.-v*v)+.019*gap),stack(t)+crown(t)*std::cos(theta)+.105*gap);
  };
  for(int i=0;i<=24;++i)for(int k:{-1,1})underside.push_back(shape(i/24.,k*.95,0));
  piece=0;
  patch(24,2,[&](double t,double v){return shape(t,(v*2.-1.)*.95,0);},c.grip,{0,0,-1});
  for(int k:{-1,1}){
   const Point outward{0,double(k),0};
   piece=1;
   auto band=[&](double low,double high,double inside,double outside,uint32_t tint){
    patch(24,1,[&](double t,double v){return shape(t,k*(inside+v*(outside-inside)),stack(t)*(low+v*(high-low)));},tint,outward);
   };
   band(0,.19,.95,1.012,c.grip);
   band(.19,.84,1.012,1.026,c.sole);
   band(.84,.92,1.026,1.015,runner?c.foxing:c.trim);
   band(.92,1.,1.015,.96,c.sole);
   piece=2;
   patch(24,6,[&](double t,double v){return skin(t,v*k);},c.quarter,{0.,k*.74,.67});
   // Heel stabiliser, toe guard, side yoke and a pair of stitched eyestays.
   piece=3;
   patch(10,5,[&](double a,double b){return skin(a*(.175+.117*b),k*(.27+.73*b),1.83);},c.trim,outward);
   patch(11,7,[&](double a,double b){return skin(1.-a*(.087+.199*b*b),k*b,1.91);},c.trim,{0.,k*.65,.76});
   patch(4,2,[&](double a,double b){return skin(.28+.276*a+.062*b,k*(.236+.154*b),1.64);},c.trim,outward);
   for(int m=0;m<(runner?2:1);++m){
    patch(4,2,[&](double a,double b){return skin(.256+.275*a+.082*m+.075*b,k*(.53+.29*a-.08*b),1.9);},c.foxing,outward);
   }
   piece=5;
   for(int rib=0;rib<(boot?13:8);rib++){
    patch(1,1,[&](double a,double b){return shape(.054+rib*(boot?.071:.122)+a*(boot?.034:.021),k*1.019,.029+b*(boot?.84:.46));},c.grip,outward);
   }
  }
  // Rounded rear and toe closures with a contrasting heel tab.
  for(int k:{-1,1}){
   double t=k>0?1.:0.;
   Point outward{double(k),0,0};
   patch(1,1,[&](double a,double b){return shape(t,(2.*a-1.)*1.02,b*stack(t));},c.sole,outward);
   patch(6,1,[&](double a,double b){Point top=skin(t,a*2.-1.,.94);return top+Point{0,0,(1.-b)*(height*(spring(t)+stack(t))-top.z)};},k<0?c.foxing:c.trim,outward);
  }
  piece=3;
  patch(4,4,[&](double t,double v){return skin(.235+.396*t,.51*(v-.5),1.12);},c.trim,{0,0,1});
  patch(2,1,[&](double t,double v){return skin(.259+.058*t,.33*(v-.5),2.);},c.foxing,{0,0,1});
  piece=4;
  for(int j=0;j<5;++j)for(int k:{-1,1}){
   patch(6,2,[&](double a,double b){return skin(.328+.054*j+.051*a+.017*b,k*.604*(a-.5),3.12+.566*k+.513*std::sin(3.14159*b));},c.cord,{0,0,1});
  }
 }
 void contact(Pose& f,double slope,double bank)const{
  double bottom=1.e6;
  for(auto p:underside)bottom=std::min(bottom,f.at(p).ground(slope,bank));
  f.correction=f.base-bottom;f.centre.z+=f.correction;
 }
};
}
