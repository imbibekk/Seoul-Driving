int taxiFails=0;
Hongdae::Input taxiPilot(bool live){
 Hongdae::Input k;
 double left=gps.length()-gpsS;
 XY look=gps.at(gpsS+FMath::Max(5.,car.speed*.86)).p-xy(here());
 double aim=std::remainder(atan2(look.y,look.x)-car.heading,2.*PI);
 k.turn=FMath::Clamp(atan2(2*car.wheelbase*sin(aim),look.length())/.52,-1.,1.);
 double pace=FMath::Min(8.1,SeoulRoads::safeVelocity(left,2.,3.1));
 for(auto cue:gps.cues)if(cue.s>gpsS-6.&&cue.s<gpsS+14.)pace=FMath::Min(pace,4.7);
 if(live){
  for(auto red:gps.stops)if(red.s>gpsS&&red.s<gpsS+40.){
   if(SeoulRoads::lamp(signalClock,red.group,red.phase)!=SeoulRoads::Lamp::Green)
    pace=FMath::Min(pace,SeoulRoads::safeVelocity(red.s-gpsS,5.2,3.2));
   break;
  }
  P facing(cos(car.heading),sin(car.heading));
  for(auto& other:traffic)if(other.live&&FMath::Abs(other.z-lastZ)<2.){
   P d=other.point-here();
   if((d|facing)>0&&FMath::Abs(cross(facing,d))<2.23)pace=FMath::Min(pace,SeoulRoads::safeVelocity(d|facing,6.,3.2));
  }
 }
 if(left<3.)pace=0;
 k.drive=FMath::Clamp((pace-car.speed)*.88,0.,1.);k.brake=car.speed>pace+.5||(pace<.1&&car.speed>.01);
 return k;
}
#include "MetroTaxiFilm.inl"
void taxiTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 if(taxiFilm){taxiRecord();return;}
 if(stage==0){
  taxiBoard();shot=0;stage=1;assistLimit=false;
 }
 if(stage==1&&shot<75){
  fareId=shot;taxi.band=shot%3;
  bool ok=taxiStart();int idle=0;double travelled=0;
  if(ok)for(int j=0;j<11800&&taxi.state!=SeoulTaxi::Receipt;j++){
   Hongdae::Input input;
   if(taxi.state==SeoulTaxi::Trip||taxi.state==SeoulTaxi::Pickup){
    if(!taxiStop())input=taxiPilot(false);
    if(car.speed<.01)idle++;else idle=0;
    if(idle>32)break;
   }
   taxiMove(.075,input);
   travelled+=car.speed*.075;
   if(travelled>80){stream(here());travelled=0;}
  }
  if(!ok||taxi.state!=SeoulTaxi::Receipt){
   int legId=routing()?gps.at(gpsS).id:-1;
   UE_LOG(LogTemp,Display,TEXT("TAXI_FAIL %d leg %d stage %d progress %.2f/%.2f"),shot,legId,int(taxi.state),gpsS,gps.length());taxiFails++;
  }else UE_LOG(LogTemp,Display,TEXT("TAXI_RIDE %d %.2f %.1f %d %d"),shot,taxi.furthest,taxi.duration,taxi.amount(),taxi.rating());
  shot++;return;
 }
 if(shot<100){
  if(stage==1){
   fareId=(shot-75)*3;taxi.band=(shot-75)%3;
   if(!taxiStart()){taxiFails++;shot++;return;}
   stage=2;clock=0;return;
  }
  clock+=dt;
  if(clock<.36)return;
  if(stage==2){
   for(int i=0;i<120&&gpsS<18.;i++){taxiMove(.05,taxiPilot(false));}
   for(int i=0;i<9;i++)taxiWorld(.05);
   stage=3;clock=0;return;
  }
  shutter(review/FString::Printf(TEXT("Pickup_%02d.png"),shot-75));stage=1;shot++;return;
 }
 taxiLeave();UE_LOG(LogTemp,Display,TEXT("TAXI_OK %d %d %s"),taxi.completed,taxiFails,*review);
 stage=9;FPlatformMisc::RequestExit(false);
}
