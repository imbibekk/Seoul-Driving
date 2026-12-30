#include "ElevatedRail.h"
#include <cassert>
#include <cstdio>
#include <vector>
template<class T>T readValue(FILE* f){
 T value;assert(fread(&value,sizeof(value),1,f)==1);return value;
}
int main(){
 using namespace ElevatedRail;
 FILE* f=fopen("Content/Metro/rail.bin","rb");assert(f);
 auto n=[&](){return readValue<int>(f);};auto v=[&](){return readValue<float>(f);};
 assert(n()==0x5241494c&&n()==3);
 int trials=0;double sum=0;
 for(int line=0;line<3;line++){
  assert(n()==(line==2?4:2));int samples=n(),stops=n(),supports=n();assert(samples>0);
  fseek(f,12*samples,SEEK_CUR);
  std::vector<double> stations;
  for(int i=0;i<stops;i++){stations.push_back(v());int chars=n();assert(chars>0);fseek(f,4*chars,SEEK_CUR);}
  fseek(f,12*supports,SEEK_CUR);
  for(int way:{1,-1})for(int i=way==1?0:stops-1;i+way>=0&&i+way<stops;i+=way){
   Run run(std::abs(stations[i+way]-stations[i]));
   assert(run.length>750&&run.length<1900);sum+=run.length;
   for(double hz:{8.,12.,24.,30.,60.,120.}){
    double old=0,last=0;bool opened=false,closed=false;
    for(double seconds=0;seconds<=stopTime+run.duration+2.;seconds+=1./hz){
     auto q=run.at(seconds-stopTime);
     double gap=door(seconds);assert(gap>=0&&gap<=1);
     if(gap>=.999)opened=true;
     if(opened&&gap==0)closed=true;
     assert(q.distance>=old-1e-8&&q.velocity<=limit+.001);
     assert(std::abs(q.velocity-last)*hz<acceleration+.0001);
     if(q.velocity>0)assert(closed&&gap==0);
     for(int j=1;j<cars;j++){
      double a=centre(stations[i]+way*q.distance,way,j);
      double b=centre(stations[i]+way*q.distance,way,j-1);
      assert(std::abs(way*(b-a)-spacing)<1e-5);
     }
     last=q.velocity;old=q.distance;
    }
    assert(std::abs(old-run.length)<.001&&last<.001&&closed);trials++;
   }
  }
 }
 assert(trials==120);fclose(f);
 // Approach speed and hidden tails on both sides of every continuation.
 for(double distance:{84.,217.,413.,548.,1033.,1315.}){
  Approach approach(distance);
  for(double hz:{8.,12.,24.,30.,60.,120.}){
   double last=0.,speed=0.;
   for(int j=0;j<=std::ceil(hz*approach.duration);j++){
    auto value=approach.at(j/hz);
    assert(value.velocity>=speed&&value.velocity<=14.441&&value.distance>=last);
    assert((value.velocity-speed)*hz<=acceleration+.0001);
    assert((value.distance-last)*hz<=14.441);
    last=value.distance;speed=value.velocity;
   }
   assert(std::abs(last-distance-Approach::tail)<1.e-6);
   double rear=centre(last,1,cars-1)-.5*spacing;
   assert(rear>=distance+9.99);
  }
 }
 for(int way:{-1,1}){
  Run campus(985.06,90.);
  assert(std::abs(campus.duration-90.)<.001&&campus.cruise<=limit);
  for(double hz:{8.,12.,24.,30.,60.,120.}){
   double previous=0.;
   for(int j=1;j<=int(hz*90);j++){
    auto q=campus.at(j/hz);
    double at=way*q.distance;
    assert((at-previous)*way>=0.&&(at-previous)*way*hz<=limit+.001);
    previous=at;
   }
   assert(std::abs(previous*way-985.06)<.001);
   trials++;
  }
 }
 assert(trials==132);sum+=2.*985.06;
 printf("%d motion trials, %.1f m over both directions. Acceleration limits, stop position, six cars and door cycle checked.\n",trials,sum);
}
