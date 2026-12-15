#include "TrailDeck.h"
#include "TrailStride.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace SeoulTrail;
void loadSet(Hongdae::CourierSet& out,const char* file){
 std::ifstream in(file,std::ios::binary);
 std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)),{});
 assert(out.load(data.data(),data.size()));
}
int main(){
 assert(!use(12.,2.,.31)&&use(13.,2.,-.31)&&!use(14.,4.,.35));
 for(double g:{-.43,-.13,.125,.21,.39}){
  auto start=deck(0.,20.,-g,g,0.,1.);
  auto mid=deck(10.,20.,-g,g,0.,1.);
  assert(std::abs(start.left+g-.115)<1.e-8&&start.blend==0.);
  assert(std::abs(std::abs(mid.right-mid.left)-.03)<1.e-8);
  for(int j=0;j<=40;j++){
   double t=j/40.;
   assert(std::abs(contact(t,t,1.,2.,4.,3.)-(1.+3.*t))<1.e-8);
   assert(std::abs(contact(t,0.,1.,2.,4.,3.)-(1.+t))<1.e-8);
   assert(std::abs(contact(t,1.,1.,2.,4.,3.)-(3.+t))<1.e-8);
  }
 }
 HillStride hillside;Hongdae::CourierSet flat;
 loadSet(flat,"Content/StreetData/courier.bin");loadSet(hillside.uphill,"Content/StreetData/ascent.bin");
 loadSet(hillside.downhill,"Content/StreetData/descent.bin");assert(hillside.compatible(flat));
 int n=0;double worst=0;
 for(double grade:{-.46,-.39,-.31,-.12,0.,.09,.21,.39,.46})for(double bank:{-.015,0.,.015})
 for(int mode=0;mode<4;mode++)for(int j=0;j<64;j++){
  double t=j/64.,amount=mode==0?0.:mode==1?.45:1.,running=mode==3?1.:mode==1?.5:0.;
  double ph=fmod(t,.5),s=ph>.29?sin(3.141592653589793*(ph-.29)/.21):0.;
  double lowest=10.;
  for(int section=0;section<2;section++){
   unsigned count=0;
   hillside.pose(flat,section,t,amount,running,grade,bank,[&](unsigned i,double x,double y,double z,double nx,double ny,double nz){
    assert(i==count++&&std::isfinite(x+y+z+nx+ny+nz));
    lowest=std::min(lowest,z-x*grade-y*bank);
   });
   assert(count==flat.clips[section*2].count);
  }
  worst=std::max(worst,std::abs(lowest-.033*s*s*running*amount));++n;
 }
 std::cout<<n<<" poses, max plane error "<<worst<<" m"<<std::endl;
 assert(worst<.001);
}
