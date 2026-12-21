// Standalone checks for source-id order, the arrow mesh and disallowed movements.
#include "LaneFixture.h"
#include "PilotPaint.h"
#include <limits>
using SeoulMark::Quad;

struct Extents{
 double low=1.,high=-1.,area=0.;
 int panels=0;
};
static Extents inspect(int code,double extent){
 Extents stamp;
 SeoulMark::symbol(code,extent,[&](const Quad& panel){
  auto a=panel[0],b=panel[1],c=panel[2],d=panel[3];
  double area=.5*((b-a).det(c-a)+(c-a).det(d-a));
  LANE_CHECK(std::isfinite(area)&&area>1.e-6);
  stamp.area+=area;
  ++stamp.panels;
  for(auto p:panel){
   LANE_CHECK(std::isfinite(p.x)&&std::abs(p.x)<=extent*.5+.00001);
   LANE_CHECK(std::isfinite(p.y)&&std::abs(p.y)<=.82);
   stamp.low=std::min(stamp.low,p.y);
   stamp.high=std::max(stamp.high,p.y);
  }
 });
 return stamp;
}
int main(){
 for(int code=-32;code<=32;++code){
  bool ok=(code>=1&&code<=10)||(code<0&&code>=-10&&code!=-7);
  LANE_CHECK(SeoulMark::valid(code)==ok);
  auto shortMark=inspect(code,4.),longMark=inspect(code,5.);
  LANE_CHECK((shortMark.panels>0)==ok&&shortMark.panels==longMark.panels);
  LANE_CHECK(std::abs(shortMark.area*.5-longMark.area*.4)<1.e-6);
  if(ok&&code<0)LANE_CHECK(longMark.panels==inspect(-code,5.).panels+3);
  LANE_CHECK(!inspect(code,3.99).panels&&!inspect(code,5.01).panels);
 }
 for(int s:{-1,1})for(int l:{2,3}){
  auto left=inspect(l*s,5.),right=inspect((l+2)*s,5.);
  LANE_CHECK(left.low<=-.75&&right.high>=.75);
  LANE_CHECK(std::abs(left.low+right.high)<.001&&std::abs(left.area-right.area)<.001);
 }
 LANE_CHECK(!inspect(1,std::numeric_limits<double>::quiet_NaN()).panels);
 Reader reader{file("PilotArrows.bin")};
 LANE_CHECK(reader.i()==0x31574f52);
 int total=reader.i(),denied=0;
 LANE_CHECK(total>0&&total<=350000&&reader.data.size()==8+40u*total);
 for(int i=0;i<total;++i){
  int x=reader.i(),y=reader.i(),mesh=reader.i(),row=reader.i(),mask=reader.i();
  XY centre{reader.f(),reader.f()},u{reader.f(),reader.f()};
  double length=reader.f();
  LANE_CHECK(x>=-60&&x<=60&&y>=-60&&y<=60);
  LANE_CHECK(row==i&&mesh>=0&&mesh<=100000&&SeoulMark::valid(mask));
  LANE_CHECK(std::abs(u.size2()-1.)<.001);
  LANE_CHECK(std::abs(centre.x-x*1000.-500.)<=513.&&std::abs(centre.y-y*1000.-500.)<=513.);
  LANE_CHECK(inspect(mask,length).panels>0);
  denied+=mask<0;
 }
 LANE_CHECK(reader.cursor==reader.data.size()&&denied>0);
 std::printf("Validated %d directional paint records including %d prohibitions.\n",total,denied);
}
