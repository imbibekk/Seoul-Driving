#include "SeoulSeasons.h"
#include <fstream>
#include <iostream>
#include <cassert>
using namespace SeoulSeasons;
int main(){
 std::ifstream f("Content/Metro/depth.bin",std::ios::binary);
 uint32_t header[2];assert(f.read(reinterpret_cast<char*>(header),8));
 assert(header[0]==0x53454131&&header[1]==8784);
 Frame grid;
 int hours=0;
 for(int i=0;i<8784;i++){
  assert(f.read(reinterpret_cast<char*>(&grid),sizeof(grid)));
  for(int j=0;j<24;j++){
   double dx=(126.7+.1*(j%6)-126.977)*111320*std::cos(37.574*.0174532925199433);
   double dy=(37.574-37.4-.1*(j/6))*111320;
   assert(std::abs(grid.depth(dx,dy)*1000-grid.mm[j])<1.e-6);
  }
  assert(grid.mm[0]==grid.mm[1]);
  assert(grid.depth(-1e6,1e6)==grid.mm[0]*.001);
  double snow=grid.depth(0,0);
  assert(frost(snow)>=0&&frost(snow)<=1);
  if(snow>.001)hours++;
  if(i==1263)assert(snow>.09&&frost(snow)==1.);
  if(i==4095)assert(snow==0.);
  for(int j=0;j<11;j++){
   auto r=Leaves::at(i,j);
   for(double v:{r.cover,r.flower,r.age,r.gold})assert(v>=0&&v<=1);
   if(j==5)assert(r.cover==1.&&r.flower==0.&&r.gold==0.);
   if(i==1236&&j!=5)assert(r.cover==0.);
   if(i==4095)assert(r.cover==1.);
  }
 }
 assert(Leaves::at(2320,3).flower>.98&&Leaves::at(3133,4).flower>.98);
 assert(Leaves::at(7453,0).gold>.85&&Leaves::at(7192,9).gold>.85);
 assert(hours>0&&hours<4320&&f.peek()==std::char_traits<char>::eof());
 std::cout<<"Depth grid 210816 samples checked, 96624 species-hour checks. Centre over 1 mm for "<<hours<<" hours.\n";
}
