 // The same sample generator serves the packaged game and the fixed-step capture.
 SeoulAudio::Interior cabin;
 bool muted=false,film=false;
 TArray<uint8> pcm;
 double trafficMix()const{
  double sum=0;
  for(auto& m:traffic)if(m.live)sum+=.4/(1.+(m.point-here()).SizeSquared()*.015);
  return FMath::Min(1.,sum);
 }
 double wetWiperSound()const{return dateIndex>=0&&archive[dateIndex].wet()?1050.:690.;}
 double windscreenLP=0,wiperLP=0;
 bool lastPulse=false;
 int relayAge=1500;
 uint32 bladeSeed=49213;
 void streetSound(int16* dest,int count,double pedal,bool brake){
  if(onBoat){riverAudio(dest,count);return;}
  if(rental>=0){
   cabin.render(dest,count,0.,0.,false,true,trafficMix(),false);
   cycleSound.mix(dest,count,bicycle,cycleCam==1?1.:.84);
   rainfall.mix(dest,count,dateIndex>=0?&archive[dateIndex]:nullptr,false);
   return;
  }
  auto q=SejongWalk::local(car.x,car.y);
  double room=car.walking&&q.u>0&&q.u<SejongWalk::width&&q.d<14.3?FMath::SmoothStep(-.8,3.1,q.d):0.;
  if(car.walking)if(auto* site=nearCoffee(here()))room=FMath::SmoothStep(.0,1.93,site->local(here()).Y);
  if(car.walking&&namsanActive&&!priorWater&&Techno::contains(here(),0.)){
   const P foyer=Techno::local(here());
   room=FMath::SmoothStep(0.,2.45,FMath::Min(foyer.X,foyer.Y));
  }
  double rotor=passage.slot>=0?sin(passage.angle):0.;
  cabin.render(dest,count,car.speed,pedal,brake,car.walking,trafficMix(),map||aerial,room,rotor,car.walking?1.:CityFleet::tuning[personal.model].pitch);
  espressoSound(dest,count);coachAudio(dest,count);shiftChime(dest,count);trackAudio(dest,count);
  rainfall.mix(dest,count,dateIndex>=0?&archive[dateIndex]:nullptr,!car.walking||room>.1||onTrain||riding);
  sidewalkAudio.mix(dest,count,(map||aerial)?0.:car.walking&&!riding&&!onTrain?1.:.19);
  bool pulse=blinker.output()!=0;
  if(pulse!=lastPulse){lastPulse=pulse;relayAge=0;}
  for(int i=0;i<count&&relayAge<1500;i++,relayAge++){
   double t=relayAge/24000.,w=t*(pulse?6900.:5030.);
   double click=exp(-135.*t)*(sin(w)+.57*sin(2.74*w))+.33*exp(-320.*t)*sin(5.3*w);
   dest[i]=int16(FMath::Clamp(dest[i]+click*(cabVisible?2600.:1600.),-32767.,32767.));
  }
  if(cabVisible)for(int i=0;i<count;i++){
   bladeSeed=bladeSeed*1664525u+1013904223u;
   wiperLP+=.16*((bladeSeed>>8)/8388608.-1.-wiperLP);
   windscreenLP+=.41*(dest[i]-windscreenLP);
   dest[i]=int16(FMath::Clamp(windscreenLP+driverHead.swish*wiperLP*wetWiperSound(),-32767.,32767.));
  }
 }
 #include "MetroStreetMix.inl"
 void audio(double pedal,bool brake){
  USoundWaveProcedural* sound=owner->Sound;
  if(!sound)return;
  int16 samples[2048];
  for(int i=0;i<4&&sound->GetAvailableAudioByteCount()<12288;i++){
   stereoStreet(samples,1024,pedal,brake);
   sound->QueueAudio(reinterpret_cast<uint8*>(samples),sizeof(samples));
  }
 }
 void startAudio(){
  if(checking)return;
  owner->Sound=NewObject<USoundWaveProcedural>(owner);
  auto* wave=owner->Sound.Get();
  wave->SetSampleRate(SeoulAudio::Interior::Rate);wave->NumChannels=2;
  wave->Duration=INDEFINITELY_LOOPING_DURATION;wave->bLooping=false;
  auto* component=owner->StreetMix.Get();
  component->SetSound(wave);component->SetVolumeMultiplier(.8f);
  audio(0,false);component->Play();
 }
 int frame=0;
 void record(double dt){
  constexpr int legs[]={25,5,27,26,29};
  constexpr int views[]={28,5,27,31,26};
  constexpr int nightStops[]={25,29,27,26,28};
  constexpr int moods[]={1,2,1,2,2};
  bool night=FParse::Param(FCommandLine::Get(),TEXT("RainFilm"));
  bool scenic=FParse::Param(FCommandLine::Get(),TEXT("LandscapeFilm"));
  const int shotIndex=frame/96,local=frame%96;
  clock+=dt;
  if(stage==3)return;
  if(shotIndex>=5){
   if(FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Drive.pcm")))){
    UE_LOG(LogTemp,Display,TEXT("STREET_FILM_OK %s"),*review);
   }
   stage=3;FPlatformMisc::RequestExit(false);return;
  }
  if(stage==0&&local==0){
   if(night)illuminate(moods[shotIndex]);
   int n=night?nightStops[shotIndex]:scenic?views[shotIndex]:legs[shotIndex];aerial=n==26||n==28||n==31;
   if(!jump(stops[n].point,n)){stage=3;FPlatformMisc::RequestExit(false);return;}
   if(aerial){
    frameLandmark(n);
    orbit-=n==31?.35:.21;
    if(n==28)lens=63.;
    if(n==31)elevation=37.;
   }
   if(n==5)car.walking=true;
   if(n==5){
    P p=here()+P(-sin(car.heading),cos(car.heading))*2.15;
    car.x=p.X;car.y=p.Y;lastZ=terrain(p)+.137;orbit=.29;tilt=.016;
   }
   if(n==27)first=!night;
   if(n==29)orbit=night?-.17:.13;
   if(night&&n==27)orbit=.17;
   initial=here();hide=true;bustle(0);footfall(0);camera(0);
   stage=1;clock=0;return;
  }
  FString file=review/FString::Printf(TEXT("Drive_%04d.png"),frame);
  if(stage==1&&clock<1.2)return;
  if(stage==2){
   if(FScreenshotRequest::IsScreenshotRequested()||IFileManager::Get().FileSize(*file)<2048){
    if(clock>20){stage=3;FPlatformMisc::RequestExit(false);}
    return;
   }
   if(local==95)UE_LOG(LogTemp,Display,TEXT("STREET_FILM_LEG %d moved %.2f"),shotIndex,(initial-here()).Size());
   frame++;stage=0;clock=0;return;
  }
  const double delta=1./24.;
  Hongdae::Input input;input.drive=1.;
  if(!aerial){
   if(!car.walking&&local<1)car.speed=5.;
   if(!car.walking&&local>41)input.drive=0;
   drive(delta,input);
   if(shotIndex==1)orbit+=.0029;
   if(shotIndex==4)orbit-=.002;
   if(night&&shotIndex==2)orbit-=.0028;
  }else{
   orbit+=.0044;
   if(scenic&&shotIndex==0){lens+=.115;elevation+=.55;}
  }
  stream(here());bustle(delta);footfall(delta);camera(delta);
  int16 samples[1000];cabin.render(samples,1000,car.speed,input.drive,false,car.walking,trafficMix(),aerial);
  pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  FScreenshotRequest::RequestScreenshot(file,false,false);stage=2;clock=0;
 }
