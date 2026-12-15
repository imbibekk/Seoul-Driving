Local* rainWalker=nullptr;
void weatherTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("WEATHER_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 bool early=FParse::Param(FCommandLine::Get(),TEXT("QuickSky"));
 if(shot>=(weatherFilm?3:early?5:36)){
  illuminate(1);rainField(0);
  if(dateIndex>=0||sharingRain||veil->IsVisible()){fail(TEXT("reset"));return;}
  if(weatherFilm&&(frame!=576||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("audio"));return;}
  UE_LOG(LogTemp,Display,TEXT("WEATHER_OK %d %s"),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int view=weatherFilm?33+shot:early?(shot<3?33+shot:shot==3?0:28):shot;
 const int places[]={30,12,29},skies[]={0,1,4};
 double t=1./24.;
 if(!stage){
  int stop=view<25?view:view<33?30:places[view-33];
  if(!jump(stops[stop].point,stop)){fail(TEXT("location"));return;}
  setHour(highlights[view<25?view%8:view<33?view-25:skies[view-33]].at);
  almanac=view==0;hide=!almanac;first=false;
  bustle(0);footfall(0);camera(0);rainWalker=nullptr;
  if(view==33){
   double score=-1.e6;
   for(auto& p:walkers)if(p.live&&p.umbrella){
    double value=FMath::Min(20.,p.length-p.s)*2.-(p.p-here()).Size()*.45;
    for(int j=2;j<18;j++)if(!free(p.p+p.u*j+P(-p.u.Y,p.u.X)*.79,.34))value-=7.;
    if(value>score){rainWalker=&p;score=value;}
   }
   if(!rainWalker||!rainWalker->umbrella->IsVisible()){fail(TEXT("walker"));return;}
   UE_LOG(LogTemp,Display,TEXT("WEATHER_WALK %d range %.1f runway %.1f pace %.2f"),rainWalker->outfit,(rainWalker->p-here()).Size(),rainWalker->length-rainWalker->s,rainWalker->pace);
  }
  clock=0;stage=1;
 }
 clock+=dt;
 if(stage==2||clock<.64){
  bustle(t);footfall(t);camera(t);
 }
 const double phase=(frame%192)/191.;
 if(rainWalker){
  auto& p=*rainWalker;
  V target=p.mesh->GetComponentLocation()*.01+V(0,0,1.16);
  V eye=target+pos(p.u*(3.94+.93*phase)+P(-p.u.Y,p.u.X)*(.79-1.8*phase),.33);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());
  owner->Eye->SetFieldOfView(57.);
 }else if(view>=34)vehicleLens(32.+89.*phase,1.26+.53*phase);
 rainField(t);leafFall(t);
 if(stage==1&&clock<1.05)return;
 stage=2;
 auto& r=archive[dateIndex];
 int carried=0;
 for(auto* group:{&walkers,&commuters})for(auto& p:*group)if(p.umbrella&&p.umbrella->IsVisible()){
  if(!p.live||!sharingRain){fail(TEXT("unheld"));return;}
  carried++;
 }
 if(r.wet()!=(streaks>0)||r.wet()!=veil->IsVisible()||sharingRain!=(r.wet()&&!r.flurries())){fail(TEXT("field"));return;}
 if(!weatherFilm||frame%192==0){UE_LOG(LogTemp,Display,TEXT("WEATHER_AT %d hour %d particles %d rings %d umbrellas %d"),view,dateIndex,streaks,rings,carried);}
 if(weatherFilm){
  int16 samples[1000];streetSound(samples,1000,0,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(frame%192==0){shot++;stage=0;}
 }else{
  shutter(review/FString::Printf(TEXT("Hour_%02d.png"),view));shot++;stage=0;
 }
}
