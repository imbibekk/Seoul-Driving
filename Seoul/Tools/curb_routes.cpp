// Run from the project root with the uncompressed lanes.bin payload.
// Prefer marked lanes on the same side as the door. Disallow elevated and tunnel sections.
#include "CityRoutes.h"
#include <fstream>
#include <cstdio>
using namespace SeoulRoads;
#define TEXT(x) x
struct StopSite{int x,y,b,i,e,k;double a,d,u,v,w;const char* name;};
static const StopSite sites[]={
#include "../Source/Seoul/Private/CoffeePlaces.inl"
 {-6,2,230,-1,17,25,-5050.025,2502.725,-.66085,-.75052,9.,"무신사 개러지"}
};
int main(int argc,char** argv){
 if(argc!=2)return 1;
 std::ifstream in(argv[1],std::ios::binary);
 std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});
 Network n;if(!n.load(bytes.data(),bytes.size()))return 2;
 for(auto site:sites){
  XY normal{site.v,-site.u},door{site.a,site.d},at=door+normal*2.85;
  std::vector<Fix> options;
  n.around(at,80.,[&](int i){
   auto& e=n.links[i];if(e.len<1.||e.width>21.||(e.flags&3))return;
   XY u=n.dir(i);double s=std::clamp((at-n.nodes[e.a].p).dot(u),.2,e.len-.2);
   XY p=n.laneAt(i,s);double near=(p-at).length();
   if((p-door).dot(normal)<.9||near>68.)return;
   double score=near+std::max(0.,3.4-(p-door).length())*2.+std::max(0.,(p-at).dot(u.right()))*2.;
   options.push_back({i,s,score});
  });
  std::sort(options.begin(),options.end(),[](auto x,auto y){return x.score<y.score;});
  double best=1e8;Fix start,finish;Path chosen;
  for(int k=0;k<std::min(6,int(options.size()));++k){
   auto b=options[k];if(b.score*5>best)break;
   XY end=n.laneAt(b.id,b.s);
   for(int j=0;j<16;j++){
    double angle=j*.392699;
    XY target=site.k==25?XY{-4888.,2134.}:end+XY{cos(angle),sin(angle)}*(280.+site.k%5*41.);
    if(site.k==25&&j>0)target=end+XY{cos(angle),sin(angle)}*402.;
    auto a=n.snap(target);if(a.id<0)continue;
    auto ids=n.connect(a,b);
    if(ids.size()<2)continue;
    auto p=n.trace(ids,a.s,b.s);
    if(p.length()<195.||p.length()>820.)continue;
    double cost=b.score*5.+fabs(p.length()-432.)*.041+fabs(double(p.cues.size())-2.)*3.+p.stops.size()*2;
    if(site.k==25&&!j)cost-=38.;
    for(int id:ids)if(n.links[id].flags&3)cost+=300.;
    for(auto& c:p.cues)if(fabs(c.angle)>2.31)cost+=94.;
    if(cost<best){best=cost;start=a;finish=b;chosen=p;}
   }
  }
  if(finish.id<0){fprintf(stderr,"No access %d\n",site.k);return 3;}
  XY last=chosen.track.back().p;
  printf(" {%d, %.7f, %d, %.7f, %.3f}, // %02d %s\n",start.id,start.s,finish.id,finish.s,chosen.length(),site.k+1,site.name);
  fprintf(stderr,"%d %.0fm  walk %.1f   %d signals   score %.1f\n",site.k+1,chosen.length(),(last-door).length(),int(chosen.stops.size()),best);
 }
}
