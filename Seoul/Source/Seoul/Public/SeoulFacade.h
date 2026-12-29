#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace Front {
struct Profile {
 std::uint8_t family,bay,glass,floor;
 std::uint16_t seed;
 std::uint8_t brick,landmark,r,g,b,apartments;
 bool valid()const{
  return family<6 && bay>=24 && bay<=50 && glass>=40 && glass<=90 && floor>=28 && floor<=44 && brick<=1 && landmark<=1 && apartments<=1;
 }
 // Keep the vertex attribute in percent. The material unpacks alpha
 // by multiplying the byte / 255 by 2.55, with 255 reserved for old meshes.
 std::uint8_t glassByte()const{return glass;}
 int pattern(bool lobby,bool end)const{return family+brick*8+apartments*16+int(lobby)*32+int(end)*64;}
 bool endWall(double length,double height,double diagonal)const{
  return apartments&&height>21&&diagonal>27&&length<.445*diagonal&&length<17.2;
 }
};
static_assert(sizeof(Profile)==12);
struct Layout{
 double origin,storey,bay,sill,pane;
 int levels,count;
 bool lobby;
};
inline Layout fit(const Profile& p,double length,double height,int reported,bool trade){
 bool lobby=trade&&height>=5.6;
 double origin=lobby?std::min(3.65,height-2.35):0.;
 double remain=height-origin;
 int levels=std::max(1,int(std::round(remain/(p.floor*.1))));
 if(reported>int(lobby)){
  double pitch=remain/(reported-int(lobby));
  if(pitch>=2.22&&pitch<=5.8)levels=reported-int(lobby);
 }
 int count=std::max(1,int(std::round(length/(p.bay*.1))));
 double h=remain/levels;
 double sill=p.family==0?.094*h:std::clamp(h*(p.family==1?.18:p.family==2?.222:p.family==3?.149:p.apartments?.119:.205),.315,.86);
 return {origin,h,length/count,sill,length/count*(p.glass*.01),levels,count,lobby};
}
}
