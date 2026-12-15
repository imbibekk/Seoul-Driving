void bikeAngle(double angle,double high,double range,double along=.0){
 double yaw=car.heading+angle;
 V eye=pos(here()+P(cos(yaw),sin(yaw))*range,lastZ+high);
 V target=pos(here()+P(cos(car.heading),sin(car.heading))*along,lastZ+.901);
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());
 owner->Eye->SetFieldOfView(54.f);
}
#if WITH_EDITOR
// Optional contact sheet for photographing a dock where a tree hides the broadside view.
void bikeAngles(double dt){
 int number=0;FParse::Value(FCommandLine::Get(),TEXT("BikeAngles="),number);
 if(!stage){
  int id=dockNumber(number);
  if(!startBike(id)){UE_LOG(LogTemp,Error,TEXT("BIKE_FAIL angles %d"),number);stage=9;FPlatformMisc::RequestExit(false);return;}
  illuminate(0);cycleCam=2;cycleFrame(0);hide=true;
  for(int k=0;k<43;k++){pedal(1./24.,true,false,0.);bustle(1./24.);footfall(1./24.);}
  planted=0;cycleFrame(0);stage=1;clock=0.;
 }
 if(shot>=8){
  UE_LOG(LogTemp,Display,TEXT("BIKE_ANGLES %d %s"),number,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 double side=((docks[rental].start-docks[rental].centre)|docks[rental].side())>0.?1.:-1.;
 double angle=(shot<4?side:-side)*(.79+.56*(shot%4));
 bikeAngle(angle,1.18+.19*(shot%2),4.13);
 clock+=FMath::Min(dt,.05);if(clock<.29)return;
 shutter(review/FString::Printf(TEXT("Angle_%02d.png"),shot));shot++;clock=0;
}
#endif
void bikeTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
#if WITH_EDITOR
 int number=0;
 if(FParse::Value(FCommandLine::Get(),TEXT("BikeAngles="),number)){bikeAngles(dt);return;}
#endif
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("BIKE_FAIL %d %d %s"),shot,stage,why);stage=9;FPlatformMisc::RequestExit(false);};
 constexpr int filmSites[]={12,6,15,21,23};
 if(shot>=(cycleFilm?5:25)){
  if(cycleFilm&&(frame!=840||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("pcm"));return;}
  UE_LOG(LogTemp,Display,TEXT("BIKE_OK %d %d %s"),shot,frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int district=cycleFilm?filmSites[shot]:shot;
 auto& d=docks[cycleStops[district]];
 double side=((d.start-d.centre)|d.side())>0.?1.:-1.;
 if(!stage){
  if(!startBike(cycleStops[district])){fail(TEXT("start"));return;}
  illuminate(cycleFilm?(shot==4?2:shot==1?1:0):0);cycleCam=2;cycleFrame(0);
  if(!nearbyRacks.Contains(rental)||!hero->IsVisible()||!cycleParts[1]->IsVisible()||!racks[1]->GetInstanceCount()||dockNumber(d.id)!=rental){fail(TEXT("assets"));return;}
  bikeAngle(side*1.13,1.31,4.43);
  clock=0.;stage=1;return;
 }
 clock+=dt;if(stage==1&&clock<.53)return;
 constexpr double t=1./24.;
 if(cycleFilm){
  stage=2;int j=frame%168;
  if(j==18)cycleSound.ring();
  cycleCam=j<82?2:j<120?1:0;
  pedal(t,j>=24&&j<112,j>=141,0.);cycleFrame(t);
  if(j<82)bikeAngle(side*(.87+j*.0169),1.48-.007*j,4.36-.011*j);
  int16 samples[1000];streetSound(samples,1000,0,false);
  pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(j==167){
   UE_LOG(LogTemp,Display,TEXT("BIKE_FILM %d %d %.3f"),district,d.id,bicycle.metres);
   if(!leaveBike(false)){fail(TEXT("film exit"));return;}stage=0;shot++;
  }
  return;
 }
 if(clock<.16)return;
 auto take=[&](const TCHAR* tag){shutter(review/FString::Printf(TEXT("%s_%02d.png"),tag,shot));clock=0.;stage++;};
 if(stage==1){take(TEXT("Dock"));return;}
 if(stage==2){
  for(int k=0;k<43;k++){pedal(t,true,false,0);bustle(t);footfall(t);planted=1.-FMath::SmoothStep(.15,1.24,bicycle.speed);}
  cycleFrame(0);bikeAngle(side*1.71,.91,3.92);
  UE_LOG(LogTemp,Display,TEXT("BIKE_RUN %d %d %.4f %.4f %.4f"),district,d.id,bicycle.metres,bicycle.speed,bicycle.crank);
  if(bicycle.metres<1.2||bicycle.front==0.||bicycle.crank==0.){fail(TEXT("pedal"));return;}
  take(TEXT("Pedal"));return;
 }
 if(stage==3){
  cycleCam=1;cycleFrame(0);
  if(hero->IsVisible()||!cycleParts[0]->IsVisible()){fail(TEXT("rider"));return;}
  take(TEXT("Road"));return;
 }
 if(stage==4){
  double prev=bicycle.crank;
  for(int k=0;k<29;k++)pedal(t,false,true,0.);
  if(bicycle.speed>.001||bicycle.crank!=prev){fail(TEXT("brake"));return;}
  planted=1.;cycleCam=0;cycleFrame(0);hide=false;take(TEXT("Ride"));return;
 }
 if(!leaveBike(true)||rental>=0||car.walking||cycleParts[0]->IsVisible()||!owner->CarBody->IsVisible()){fail(TEXT("return"));return;}
 UE_LOG(LogTemp,Display,TEXT("BIKE_RETURN %d %d %.3f"),district,d.id,bicycle.metres);
 shot++;stage=0;
}
