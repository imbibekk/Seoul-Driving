// Offline capture. Each frame has a swept shutter and a small Halton subpixel offset.
bool captureSky=false,verticalSky=false;
int32 filmSamples=4,filmFrames=144,filmSite=0,filmHour=2970;
TArray<uint8> skyPCM;
static double skyHalton(int n,int base){
 double u=0.,f=1.;
 while(n>0){f/=base;u+=f*(n%base);n/=base;}
 return u;
}
void skySample(double dt){
 clock+=dt;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("FILM_SKY_FAILED %d %s"),shot,why);FPlatformMisc::RequestExit(false);};
 if(FScreenshotRequest::IsScreenshotRequested()){if(clock>40.)fail(TEXT("GPU"));return;}
 if(!stage){
  auto cmd=FCommandLine::Get();
  FParse::Value(cmd,TEXT("SkySamples="),filmSamples);FParse::Value(cmd,TEXT("SkyFrames="),filmFrames);
  FParse::Value(cmd,TEXT("SkySite="),filmSite);FParse::Value(cmd,TEXT("SkyHour="),filmHour);
  filmSamples=FMath::Clamp(filmSamples,1,64);filmFrames=FMath::Clamp(filmFrames,1,1440);
  verticalSky=FParse::Param(cmd,TEXT("VerticalSky"));
  if(filmSite<0||filmSite>26){fail(TEXT("District"));return;}
  if(filmSite?!jump(stops[filmSite-1].point,filmSite-1):!startLobby()){fail(TEXT("Travel"));return;}
  hide=true;aerial=false;pulseHour(filmHour);camera(0.);
  owner->Eye->bOverrideAspectRatioAxisConstraint=true;
  owner->Eye->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
  stage=1;ticks=0;clock=0.;
 }
 if(shot==filmFrames*filmSamples){
  if(!FFileHelper::SaveArrayToFile(skyPCM,*(review/TEXT("Sky.pcm")))){fail(TEXT("PCM"));return;}
  UE_LOG(LogTemp,Display,TEXT("FILM_SKY_OK %d %d %s"),filmFrames,filmSamples,*review);FPlatformMisc::RequestExit(false);return;
 }
 int part=shot%filmSamples,index=shot/filmSamples;
 double dtSample=1./(24.*filmSamples);
 double phase=filmFrames>1?(index+.5*(part+.5)/filmSamples)/filmFrames:.5;
 double fov=verticalSky?32.:61.;
 V eye,aim;
 if(!filmSite){
  double a=-.75+phase*1.42,r=verticalSky?325.:476.;
  eye=pos(landing63(r*sin(a),r*cos(a)),base63+82.+phase*83.);
  aim=pos(towerXY(),base63+122.);
 }else{
  double h=car.heading+(phase-.5)*.34;
  eye=pos(here(),lastZ+2.17);
  aim=eye+V(38.*cos(h),38.*sin(h),verticalSky?5.:1.45);
 }
 if(stage==1||filmFrames>1){bustle(dtSample);footfall(dtSample);waterTick(dtSample);rainField(dtSample);}
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());
 owner->Eye->SetFieldOfView(float(fov));
 if(stage==1&&++ticks<36)return;
 stage=2;
 int resX=verticalSky?810:1440;FParse::Value(FCommandLine::Get(),TEXT("ResX="),resX);
 double pixel=2.*tan(FMath::DegreesToRadians(fov*.5))/FMath::Max(1,resX);
 V ray=(aim-eye).GetSafeNormal()+pixel*((skyHalton(part+1,2)-.5)*owner->Eye->GetRightVector()+(skyHalton(part+1,3)-.5)*owner->Eye->GetUpVector());
 owner->Eye->SetWorldRotation(ray.Rotation());
 if(!part){
  int16 stereo[2000];stereoStreet(stereo,1000,0.,false);
  skyPCM.Append(reinterpret_cast<uint8*>(stereo),sizeof(stereo));
 }
 FString file=review/FString::Printf(TEXT("Sample_%06d.png"),shot++);
 FScreenshotRequest::RequestScreenshot(file,false,false);clock=0.;
}
