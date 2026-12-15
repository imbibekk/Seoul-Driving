#include "StreetMedia.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
int main(int argc,char** argv){
 std::ofstream stream;
 if(argc>=2)stream.open(argv[1]);
 using Board=Hongdae::StreetMedia;
 if(argc>=4){
  std::ofstream light(argv[3]);
  for(auto& row:Board::spill)for(auto tone:row)
   light<<int(tone.red)<<" "<<int(tone.green)<<" "<<int(tone.blue)<<"\n";
  assert(light.good());
 }
 if(argc>=3){
  std::ofstream stops(argv[2]);
  for(const auto& q:Hongdae::StreetMedia::stops)
   stops<<q.x<<" "<<q.y<<" "<<q.u<<" "<<q.v<<" "<<q.pitch<<"\n";
  assert(stops.good());
 }
 for(int fps:{24,30,60,144}){
  Hongdae::StreetMedia clock;
  clock.advance(-1.);
  assert(clock.elapsed==0.);
  for(int k=0;k<fps*90;k++){
   for(int b=0;b<2;b++)assert(clock.slide(b)==(k+b*fps*3/2)/(3*fps)%3);
   assert(clock.slide(2)==(k*4+3*fps)/(12*fps)%3);
   assert(clock.slide(3)==clock.slide(2));
   if(stream.is_open()&&fps==24&&k<240)stream<<clock.slide(0)<<" "<<clock.slide(1)<<" "<<clock.slide(2)<<" "<<clock.slide(3)<<"\n";
   clock.advance(1./fps);
  }
  // Reproduce the sequence including a delayed PNG acknowledgement.
  for(int delay:{1,4,fps*2}){
   Board review;
   int step=0,stop=0,wait=0;
   std::set<std::string> names;
   for(int k=0;k<fps*128&&step<Board::captureCount;k++){
    review.advance(1./fps);
    if(wait){
     if(--wait==0&&++step<Board::captureCount&&stop!=Board::review[step].stop){
      review=Board{};stop=Board::review[step].stop;
     }
     continue;
    }
    int frames[4]={review.slide(0),review.slide(1),review.slide(2),review.slide(3)};
    if(!review.ready(step,stop,frames))continue;
    assert(!review.ready(step,stop+1,frames));
    assert(stop>=0&&stop<Board::stopCount);
    assert(names.insert(Board::review[step].file).second);
    frames[stop==0?1:3]=-1;
    assert(!review.ready(step,stop,frames));
    wait=delay;
   }
   assert(step==12&&names.size()==12&&stop==6);
  }
  clock.elapsed=0;clock.advance(1.);assert(clock.elapsed==.15);
 }
 std::cout<<"Four displays with two matched cues, ten complete loops and four frame rates passed\n";
}
