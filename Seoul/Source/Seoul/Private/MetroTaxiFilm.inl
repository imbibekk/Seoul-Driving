void taxiRecord(){
 constexpr double delta=1./24.;
 if(stage==0){
  taxiBoard();fareId=36;taxi.band=0;
  int32 pick=36;FParse::Value(FCommandLine::Get(),TEXT("Fare="),pick);
  fareId=FMath::Clamp(int(pick),0,74);stage=1;clock=0;assistLimit=false;
 }
 if(stage==1){
  clock+=delta;if(clock<.625)return;
  if(frame>=48){
   if(!taxiStart()){UE_LOG(LogTemp,Error,TEXT("TAXI_FAIL start"));stage=9;FPlatformMisc::RequestExit(false);return;}
   stage=2;clock=0;signalClock=0;
  }
 }
 Hongdae::Input input;
 if(stage==2){
  if(taxi.state==SeoulTaxi::Trip||taxi.state==SeoulTaxi::Pickup){
   if(!taxiStop())input=taxiPilot(true);
  }
  taxiMove(delta,input);
  bool seat=taxi.state==SeoulTaxi::Trip&&taxi.duration>10.&&taxi.duration<18.;
  if(first&&!seat)hideCab();
  first=cabRequested=seat;
  orbit=taxi.state==SeoulTaxi::Boarding?-.45*sin(PI*taxi.animation):taxi.state==SeoulTaxi::Leaving?-.42*taxi.animation:0.;
  taxiWorld(delta);
  if(taxi.state==SeoulTaxi::Receipt)stage=3;
  if(frame%120==0)UE_LOG(LogTemp,Display,TEXT("TAXI_MOVIE %d %d %.2f of %.2f"),frame,int(taxi.state),gpsS,gps.length());
 }
 if(stage==3)clock+=delta;
 if(clock>2.&&stage==3){
  if(FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
   UE_LOG(LogTemp,Display,TEXT("TAXI_FILM_OK %d %d %d %s"),frame,fareId,taxi.amount(),*review);
  }
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 if(frame>=1920){UE_LOG(LogTemp,Error,TEXT("TAXI_FAIL film timeout"));stage=9;FPlatformMisc::RequestExit(false);return;}
 int16 samples[1000];streetSound(samples,1000,input.drive,input.brake);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
}
