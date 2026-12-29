bool cabFilm=false,cabReview=false;
void checkCab(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("COCKPIT_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 bool early=FParse::Param(FCommandLine::Get(),TEXT("CabQuick"));
 int end=cabFilm||early?4:29;
 if(shot>=end){
  first=false;camera(0);
  if(cabVisible||panels[0]->IsVisible()||!owner->CarBody->IsVisible()){fail(TEXT("chase"));return;}
  if(cabFilm&&(frame!=576||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("audio"));return;}
  UE_LOG(LogTemp,Display,TEXT("COCKPIT_OK %d %s"),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const int parts[]={0,3,4,7};
 const double t=1./24.;
 if(!stage){
  if(shot<4){
   if(!takeTrip(parts[shot])){fail(TEXT("trip"));return;}
  }else {
   if(!jump(stops[shot-4].point,shot-4)){fail(TEXT("district"));return;}
   illuminate((shot-4)%3);
  }
  if(!selectCar(shot%4,(shot+4)%8)){fail(TEXT("fleet"));return;}
  first=cabRequested=hide=true;car.steer=0;orbit=tilt=0;
  parkedStart=here();stage=1;clock=0;camera(0);
  if(!cabVisible||owner->CarBody->IsVisible()){fail(TEXT("seat"));return;}
 }
 clock+=dt;
 if(stage==1&&(clock<1.2||rearFrames<20)){bustle(t);footfall(t);camera(t);rainField(t);leafFall(t);return;}
 if(stage==1){
  if(!wingFrames||wingGlass==backGlass||wingGlass->TextureTarget==backGlass->TextureTarget||
     FVector::Dist(wingGlass->GetComponentLocation(),backGlass->GetComponentLocation())<100.){fail(TEXT("mirror baseline"));return;}
  for(int j=0;j<4;j++){
   TArray<FColor> rgba;
   auto* resource=owner->SeatScreens[j]->GameThread_GetRenderTargetResource();
   if(!resource->ReadPixels(rgba)||!rgba.Num()){fail(TEXT("readback"));return;}
   int hi=0,lo=255;
   for(auto& px:rgba){hi=FMath::Max(hi,int(px.G));lo=FMath::Min(lo,int(px.G));}
   UE_LOG(LogTemp,Display,TEXT("COCKPIT_FEED %d %d range %d %d crc %08x"),shot,j,lo,hi,FCrc::MemCrc32(rgba.GetData(),rgba.Num()*4));
   if(hi-lo<6){fail(TEXT("flat feed"));return;}
  }
  stage=2;
 }
 if(cabFilm){
  int j=frame%144;Hongdae::Input keys;
  if(j<83)keys.drive=.49;else if(j>115)keys.brake=true;
  keys.turn=j<16?.19:j<40?-.083:j<59?.043:0.;
  orbit=.098*sin(j*PI/144.);
  drive(t,keys);stream(here());cycleYear();bustle(t);footfall(t);camera(t);rainField(t);leafFall(t);
  int16 samples[1000];streetSound(samples,1000,keys.drive,keys.brake);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(frame%144==0){
   UE_LOG(LogTemp,Display,TEXT("COCKPIT_DRIVE %d %.2f"),shot,(here()-parkedStart).Size());
   shot++;stage=0;
  }
 }else{
  if(shot==1)driverHead.phase=.276;
  if(shot==2){car.steer=.29;orbit=.18;tilt=-.097;}
  if(shot==3)orbit=-.22;
  camera(t);rainField(t);leafFall(t);
  UE_LOG(LogTemp,Display,TEXT("COCKPIT_VIEW %d car %d rear %d map %d sweep %.1f"),shot,personal.model,rearFrames,mapFrames,driverHead.blade());
  shutter(review/FString::Printf(TEXT("Seat_%02d.png"),shot));shot++;stage=0;
 }
}
