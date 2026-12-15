#pragma once
#include "StreetMotion.h"

namespace Hongdae {
// Reuse the three street review positions with the in-game walking lens.
struct TreeWalk {
 struct Stop {double x,y,focusX,focusY,pitch;};
 static constexpr Stop stops[]={
  {-21.4,3.39,-2.17,1.34,4.91313534},
  {29.25,91.57,48.9,96.95,3.96856384},
  {60.9,4.36,20.3,1.12,3.3359992}
 };
 int current=-1;
 double next(Motion& car) {
  current=(current+1)%3;
  const Stop& p=stops[current];
  car=Motion{};
  car.walking=true;car.x=p.x;car.y=p.y;
  car.heading=std::atan2(p.focusY-p.y,p.focusX-p.x);
  return p.pitch;
 }
};
}
