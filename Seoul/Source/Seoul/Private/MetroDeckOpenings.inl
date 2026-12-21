// Additional junctions where a slab edge crosses a connected, traversable
// lane. Provenance and limits are in Tools/pilot_deck_turns.py. Work in the
// original mesh stations so that upper and lower rails have identical gaps.
#pragma once
namespace SeoulOpenings {
struct Cut{
 int x,y,mesh,leg,side;
 double lo,hi,length,ax,ay,bx,by;
};
#include "MetroDeckOpeningsData.inl"
inline constexpr int total=int(sizeof(clips)/sizeof(clips[0]));
inline int find(int x,int y,int mesh,int leg){
 int a=0,b=total;
 while(a<b){
  int k=a+(b-a)/2;
  const auto& c=clips[k];
  if(c.x!=x?c.x<x:c.y!=y?c.y<y:c.mesh!=mesh?c.mesh<mesh:c.leg<leg)a=k+1;
  else b=k;
 }
 if(a==total)return -1;
 const auto& c=clips[a];
 return c.x==x&&c.y==y&&c.mesh==mesh&&c.leg==leg?a:-1;
}
inline bool same(const Cut& a,const Cut& b){
 return a.x==b.x&&a.y==b.y&&a.mesh==b.mesh&&a.leg==b.leg;
}
inline bool fits(int index,double len,double ax,double ay,double bx,double by){
 if(index<0)return true;
 const auto& a=clips[index];
 return std::abs(a.length-len)<.07&&std::abs(a.ax-ax)<.027&&std::abs(a.ay-ay)<.027&&
        std::abs(a.bx-bx)<.027&&std::abs(a.by-by)<.027;
}
template<class Draw>
inline void remain(int index,double sign,double lo,double hi,Draw draw){
 if(index<0){draw(lo,hi);return;}
 for(int k=index;k<total&&same(clips[index],clips[k]);++k){
  const auto& c=clips[k];
  if(sign!=c.side||lo>=c.hi||hi<=c.lo)continue;
  if(c.lo-lo>.0001)draw(lo,c.lo);
  lo=c.hi;
  if(lo>=hi)return;
 }
 if(hi-lo>.0001)draw(lo,hi);
}
}
