#include "CityShift.h"
#include "Courier.h"
#include <cstdio>
#include <cassert>
#include <fstream>
#include <vector>
using namespace NightShift;
std::vector<uint8_t> load(const char* path){
 std::ifstream f(path,std::ios::binary);assert(f);
 return {std::istreambuf_iterator<char>(f),{}};
}
int main(){
 Ledger records;
 for(int id=0;id<75;id++){
  Work task;task.start(id);
  assert(!task.use(7.,true)&&!task.use(1.,false)&&task.parcel());
  assert(task.use(1.,true));assert(!task.use(1.,true));
  task.tick(.6,records);assert(!task.parcel());
  task.tick(.6,records);assert(task.step==Step::Moving);
  task.tick(43.4,records);assert(!task.use(3.,true));
  task.tick(.1,records);assert(task.use(.9,true));assert(!task.parcel());
  task.tick(.62,records);assert(task.parcel());
  task.tick(.62,records);
  assert(task.fastest&&task.step==Step::Done&&records.best[id]==4350);
  assert(!records.record(id,44)&&!records.record(id,43.5)&&records.record(id,41.27));
  assert(!records.record(id,-4.)&&!records.record(id,INFINITY));
  assert(records.finished()==id+1&&records.district(id/3)==id%3+1);
 }
 auto data=load("Content/StreetData/courier.bin");
 Hongdae::CourierSet actor;assert(actor.load(data.data(),data.size()));
 auto raw=load("Content/StreetData/handoff.bin");
 Hongdae::WalkReader reader{raw.data(),raw.size()};Hongdae::WalkCycle sleeve;
 assert(sleeve.read(reader)&&!reader.left&&sleeve.uv==actor.clips[0].uv&&sleeve.triangles==actor.clips[0].triangles);
 int contact=0;
 for(int n=0;n<=64;n++){
  double floor=3.,wrist=-1.;
  sleeve.sample(n/64.,[&](uint32_t v,double x,double y,double z,double a,double b,double c){
   assert(std::isfinite(x+y+z+a+b+c));floor=std::min(floor,z);
   if(sleeve.rest(v)<.45)assert(std::abs(sleeve.rest(v)-z)<.001);
   wrist=std::max(wrist,x);
   if(n==32&&std::hypot(x-.519,y-.144)<.068&&std::abs(z-1.26)<.08)contact++;
  });
  assert(std::abs(floor)<.001&&wrist<.64);
 }
 assert(contact>12);
 printf("All 75 job transitions, time records, 65 handoff poses and %d vertices near the handle checked\n",contact);
}
