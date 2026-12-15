#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace SeoulSeasons {
struct Frame {
 uint16_t mm[24];
 double depth(double east,double south)const{
  // Same 37.574 N, 126.977 E flat-earth origin as the source city tiles.
  double lon=126.977+east/(111320.*std::cos(37.574*.0174532925199433));
  double lat=37.574-south/111320.;
  double x=std::clamp((lon-126.7)*10.,0.,5.),y=std::clamp((lat-37.4)*10.,0.,3.);
  int i=std::min(4,int(x)),j=std::min(2,int(y));
  x-=i;y-=j;
  auto sample=[&](int k){return mm[k*6+i]*(1.-x)+mm[k*6+i+1]*x;};
  return (sample(j)*(1.-y)+sample(j+1)*y)*.001;
 }
};
static_assert(sizeof(Frame)==48);
inline double fade(double a,double b,double v){
 double t=std::clamp((v-a)/(b-a),0.,1.);
 return t*t*(3.-2.*t);
}
inline double frost(double depth){return std::sqrt(std::clamp(depth/.085,0.,1.));}
struct Leaves {
 double cover,age,gold,flower;
 static Leaves at(int hour,int species){
  if(hour<0||species==5)return {1.,1.,0.,0.};
  double day=hour/24.+1.;
  double spring=species==3?88.:species==0?96.:species==9?93.:99.;
  double autumn=species==9?278.:species==0?293.:286.;
  // Calendar approximations. Registered species control timing and colour.
  double flower=species==3?fade(87,95,day)*(1.-fade(101,113,day)):
   species==4?fade(117,127,day)*(1.-fade(137,149,day)):
   species==8?fade(128,137,day)*(1.-fade(147,159,day)):
   species==7?.32*fade(182,201,day)*(1.-fade(244,263,day)):0.;
  double growth=fade(spring-8.,spring+15.,day);
  double shed=fade(autumn+20.,autumn+46.,day);
  return {std::max(flower,growth)*(1.-shed),fade(spring+3.,spring+51.,day),fade(autumn,autumn+20.,day),flower};
 }
};
}
