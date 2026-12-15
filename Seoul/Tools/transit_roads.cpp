#include <zlib.h>
// Connect only successive stops on the same recorded trip. The road shape between them is inferred.
#include "CityRoutes.h"
#include <fstream>
#include <iostream>
#include <map>
#include <iterator>
using namespace SeoulRoads;
using namespace std;
struct Halt {int route,num,seq,node;XY p,h; Fix road;};
Network net;
double lane(int id){return net.links[id].width*.5-1.72;}
XY pt(int id,double s){auto v=net.dir(id);return net.nodes[net.links[id].a].p+v*s+v.right()*lane(id);}
Fix snap(XY p,XY heading){
 Fix f;
 net.around(p,22,[&](int id){
  auto e=net.links[id];
  if(e.width<6.05||e.flags&2||e.len<1.5)return;
  auto h=net.dir(id);if(h.dot(heading)<.24)return;
  auto r=p-net.nodes[e.a].p;double s=clamp(r.dot(h),0.,e.len);
  double gap=(pt(id,s)+h.right()*2.4-p).length();if(gap>14.5)return;
  double score=gap+6.5*(1.-h.dot(heading))+max(0.,9.-e.width)*.59+max(0.,5.-min(s,e.len-s))*.079;
  if(score<f.score)f={id,s,score};
 });
 return f;
}
int main(int argc,char**argv){
 if(argc!=4)return 1;
 ifstream file(argv[1],ios::binary);uint32_t sz=0;file.read((char*)&sz,4);if(!sz||sz>32000000)return 2;vector<uint8_t> packed((istreambuf_iterator<char>(file)),{}),mem(sz);uLongf raw=sz;if(uncompress(mem.data(),&raw,packed.data(),packed.size())!=Z_OK||raw!=sz)return 2;
 if(!net.load(mem.data(),mem.size()))return 2;
 ifstream in(argv[2]);Halt row{},a{};ofstream out(argv[3],ios::binary);int arcs=0,attempts=0;
 auto put=[&](auto x){static_assert(sizeof(x)==4);out.write((char*)&x,4);};
 while(in>>row.route>>row.num>>row.seq>>row.node>>row.p.x>>row.p.y>>row.h.x>>row.h.y){
  row.road=snap(row.p,row.h.unit());Halt b=row;
  // Keep the current stop on all early exits.
  Halt start=a;a=b;
  if(start.route!=b.route||start.seq+1!=b.seq||start.road.id<0||b.road.id<0)continue;
  double chord=(start.p-b.p).length();if(chord<94||chord>1400)continue;
  attempts++;
  auto ids=net.connect(start.road,b.road);if(ids.empty())continue;
  Path base;auto u=net.dir(ids.front()),v=net.dir(ids.back());
  auto home=pt(ids.front(),start.road.s),end=pt(ids.back(),b.road.s);
  base.add(home-u*40.,0,ids.front());base.add(home,0,ids.front());
  bool ok=true;
  for(int i=1;i<int(ids.size());i++){
   int p=ids[i-1],q=ids[i];auto h=net.dir(p),k=net.dir(q);
   auto e=net.links[p];
   if(e.width<5.55||e.flags&2||h.dot(k)<-.25){ok=false;break;}
   auto prev=pt(p,e.len),next=pt(q,0);
   if((prev-next).length()>7.5){ok=false;break;}
   base.add((prev+next)*.5,0,q);
  }
  if(!ok)continue;
  base.add(end,0,ids.back());double mid=base.length()-40.;
  if(mid>chord*1.58+32||mid<82.)continue;
  base.add(end+v*39.,0,ids.back());
  // Reconstruct continuous curb lanes. Blend the last 18 m of each approach into the stop heading.
  Path smooth;
  for(double s=-30.;s<mid+34.;s+=1.75){
   XY p{};
   for(int j=-5;j<=5;j++)p=p+base.at(40.+s+j*1.8).p*((6.-abs(j))/36.);
   double k=clamp((min(s,mid-s)-6.)/20.,0.,1.);k=k*k*(3.-2.*k);
   auto line=s<mid*.5?home+u*s:end+v*(s-mid);
   p=p*k+line*(1.-k);
   smooth.add(p,0,base.at(40+s).id);
  }
  double A=smooth.nearest(home-u*4.56).s,B=smooth.nearest(end-v*4.56).s;
  double bend=0.;
  for(double d=2.;d<smooth.length()-2.;d+=1.3){
   double cosine=smooth.heading(d-1.75).dot(smooth.heading(d+1.75));
   bend=max(bend,1.-cosine);
  }
  if(bend>.085||A<20.||B<=A+70||B>smooth.length()-30.)continue;
  vector<Stop> lights;
  for(int id:ids){
   auto &e=net.links[id];int group=net.nodes[e.b].signal;
   if(group<0||net.nodes[e.a].signal==group)continue;
   double d=smooth.nearest(pt(id,e.len)).s;
   if(d<A+13.||d>B-11.||(!lights.empty()&&d-lights.back().s<18.))continue;
   lights.push_back({d,group,net.phase(group,net.dir(id))});
  }
  put(b.route);put(b.num);put(start.seq);put(start.node);put(b.node);put(float(A));put(float(B));
  put(int(smooth.track.size()));put(int(lights.size()));
  for(const auto& t:smooth.track){put(float(t.p.x));put(float(t.p.y));}
  for(const auto& t:lights){put(float(t.s));put(t.group);put(t.phase);}
  arcs++;
 }
 cerr<<attempts<<" candidates, "<<arcs<<" road paths\n";
}
