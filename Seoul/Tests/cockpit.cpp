// clang++ -std=c++17 Tests/cockpit.cpp -o /tmp/seat && /tmp/seat
#include "../Source/Seoul/Public/DriverInstruments.h"
#include "../Source/Seoul/Public/CitySound.h"
#include <cassert>
#include <iostream>
int main(){
 using namespace MotorSeat;
 for(double v:{-3.,0.,3.,7.,13.,19.,25.}) {
  Head h; SeoulAudio::Interior sound;
  int16_t block[1000];
  for(int i=0;i<240;i++){
   h.update(1./24.,v,.75,0,.57,1.14,false);
   sound.render(block,1000,v,.57,false,false,0,false,0.,0.,1.14);
   assert(h.phase==0&&!h.active&&std::abs(h.bounce())<=.00621&&std::abs(h.side)<=.023);
  }
  assert(std::abs(h.rpm-30*sound.freq)<.01);
 }
 assert(gear(-2.)==-1&&gear(0)==0&&gear(5.)==1&&gear(7.)==2&&gear(13.)==3&&gear(19.)==4);
 for(int hz:{24,30,60,120}){
  int last=-1;
  for(double rain:{0.,.2,.56,1.}){
   int cycles=0;Head h;double maxAngle=0;
   for(int i=0;i<hz*30;i++){
    double before=h.phase;
    h.update(1./hz,11.,.8,rain,.4,1.,i==0);
    if(h.phase<before)cycles++;
    assert(h.blade()>=0&&h.blade()<=78.);
    maxAngle=std::max(maxAngle,h.blade());
   }
   assert(cycles>last&&maxAngle>77.);
   if(rain==0)assert(cycles==1);
   last=cycles;
   for(int i=0;i<2*hz;i++)h.update(1./hz,0,0,0,0,1.,false);
   assert(!h.active&&h.blade()==0&&std::abs(h.pitch)<.001);
  }
 }
 std::cout<<"Reverse, four ratios, idle, RPM, suspension and wipers passed at 24 to 120 Hz\n";
}
