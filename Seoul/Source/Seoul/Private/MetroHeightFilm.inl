void heightMovie(){
 static const int sequence[]={12,21,6,23};
 constexpr double delta=1./24.;
 if(shot==4){
  if(frame==768&&FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
   UE_LOG(LogTemp,Display,TEXT("HEIGHT_FILM_OK %d %s"),frame,*review);
  }
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int index=sequence[shot];
 if(stage==0){
  illuminate(shot==3?2:0);
  if(!goHeight(index)){UE_LOG(LogTemp,Error,TEXT("HEIGHT_FAIL scene"));stage=9;FPlatformMisc::RequestExit(false);return;}
  stage=1;clock=0;
 }
 if(stage==1){
  clock+=delta;heightWorld(delta);if(clock<.87)return;stage=2;
 }
 int n=frame%192;double a=n/191.;
 if(shot==1||shot==2){
  stroll(delta,n<188?1.:0.,false,false);tilt=-.16;
  if(shot==2){heightMode=1;tilt=-.06-.261*a;}
 }else{
  heightMode=2;viewArc=(shot==0?-1.37:1.74)+(shot==0?1.4:-1.59)*a;
 }
 heightWorld(delta);
 int16 samples[1000];streetSound(samples,1000,0,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
 if(n==191){UE_LOG(LogTemp,Display,TEXT("HEIGHT_FILM_TAKE %d %d %.2f"),shot,index,gardens[index].local(here()).X);shot++;stage=0;}
}
