// Exercise the exact floor and bay code and serialized layout used by MetroDriver.
#include "StreetFrontage.h"
#include <cassert>
#include <cstdio>
#include <iostream>
int main(){
 Front::Profile p{};
 int count=0,kind[6]={};
 while(std::fread(&p,1,sizeof(p),stdin)==sizeof(p)){
  assert(p.valid());count++;kind[p.family]++;
  assert((p.pattern(false,false)&7)==p.family);
  assert(p.pattern(true,true)==p.pattern(false,false)+96);
  for(bool shop:{false,true})for(double h:{2.8,5.6,9.4,17.,61.5,243.6}){
   int floors=int(h/3.1);
   double w=1.3+double(p.seed%1639)/17.;
   auto a=Front::fit(p,w,h,floors,shop);
   auto meter=Front::servicePier(p,a,h,178,0,shop);
   assert(!Front::servicePier(p,a,h,0,3,shop).width);
   if(meter.width){
    assert(!shop&&!p.apartments&&p.family>=2&&h>=4.3&&h<24.);
    assert(std::abs(meter.x+w*.5-a.bay)<1.e-6&&meter.x<=-1.88);
    assert(meter.width>=.339&&meter.width<=.45&&meter.width+.149<a.bay-a.pane);
   }
   assert(a.bay>1.29&&a.count>=1&&a.levels>=1&&a.storey>=2.2);
   assert(std::abs(a.origin+a.levels*a.storey-h)<1e-6);
   assert(std::abs(a.bay*a.count-w)<1e-6);
   assert(a.pane<a.bay&&a.pane>0.&&a.sill*2<a.storey);
   const double decoded=double(p.glassByte())/255.*2.55;
   assert(std::abs(decoded*a.bay-a.pane)<1.e-6);
   assert(a.lobby==(h>=5.6&&shop));
  }
 }
 assert(count==708822);
 for(int k:kind)assert(k>0);
 std::cout<<count<<" decoded profiles, "<<12*count<<" floor and trim checks passed\n";
}
