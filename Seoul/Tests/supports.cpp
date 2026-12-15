#include "UrbanSpan.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main(){
 std::vector<unsigned char> raster(1024*1024*4);
 for(int i=0;i<1024*1024;i++)raster[4*i]=raster[4*i+3]=255;
 auto site=[&](double offset){return UrbanSpan::clear(raster.data(),500.2+offset,500.2);};
 auto choose=[&](){return UrbanSpan::place(12.,7.,site);};
 assert(choose().count==1 && choose().offsets[0]==0.);
 assert(!UrbanSpan::place(12.,3.6,site).count);
 assert(!site(-511.)&&!site(510.));
 auto cell=[&](int x,int y,int k)->unsigned char&{return raster[4*((512+y)*1024+512+x)+k];};
 cell(1,-1,1)=1;assert(!site(0));cell(1,-1,1)=0;
 cell(-1,1,0)=18;assert(!site(0));cell(-1,1,0)=255;
 for(int x=-17;x<=17;x++)cell(x,0,3)=std::max(0,std::abs(x)-4)*16;
 auto pair=choose();
 assert(pair.count==2&&pair.offsets[0]==-7.5&&pair.offsets[1]==8.);
 assert(!UrbanSpan::place(12.,5.,site).count);
 for(int x=0;x<=17;x++)cell(x,0,0)=0;
 assert(choose().count==1&&choose().offsets[0]==-7.5);
 for(int x=-17;x<0;x++)cell(x,0,1)=1;
 assert(!choose().count);
 assert(!UrbanSpan::place(12.,7.,[](double y){return y>12.;}).count);
 puts("Support clearance passed for open ground, roads, buildings, water, tile edges and low decks.");
}
