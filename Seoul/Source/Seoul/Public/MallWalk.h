#pragma once
#include "StreetMotion.h"
namespace Hongdae {
struct MallWalk {
 struct Stop {double x,y,u,v,pitch;};
 static constexpr Stop stops[]{
  {18.17,-34.2,10.3,-40.54,2.12903056},
  {25.77,-34.87,22.18,-41.45,-1.79190752}
 };
 int current=-1;
 double next(Motion& pawn){
  current=(current+1)%2;
  const auto& p=stops[current];
  pawn=Motion{};
  pawn.walking=true;pawn.x=p.x;pawn.y=p.y;
  pawn.heading=std::atan2(p.v-p.y,p.u-p.x);
  return p.pitch;
 }
 // Stay on the level landing. The descent is only a scenic mesh.
 static bool well(double x,double y){return x>19.54&&x<25.43&&y< -40.28&&y> -48.4;}
};
}
