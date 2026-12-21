bool seasonReview=false,seasonFilm=false;
void seasonTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("SEASON_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 bool early=FParse::Param(FCommandLine::Get(),TEXT("SeasonQuick"));
 int end=seasonFilm?4:early?8:41;
 if(shot>=end){
  illuminate(1);rainField(0);
  if(dateIndex>=0||blanket||turning||bareTrees||sharingRain||veil->IsVisible()){fail(TEXT("reset"));return;}
  if(seasonFilm&&(frame!=576||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("audio"));return;}
  UE_LOG(LogTemp,Display,TEXT("SEASON_OK %d %s"),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const int parts[]={0,2,4,7};
 int index=seasonFilm?parts[shot]:shot%8;
 const auto& visitRecord=outings[index];
 const double t=1./24.;
 if(!stage){
  if(shot<8){if(!takeTrip(index)){fail(TEXT("jump"));return;}}
  else {
   if(shot<16){
    if(!takeTrip(5)){fail(TEXT("repeat"));return;}
   }else if(!jump(stops[shot-16].point,shot-16)){fail(TEXT("district"));return;}
   setHour(visitRecord.at);bustle(0);footfall(0);camera(0);
  }
  almanac=shot==16;seasonMenu=true;seasonPick=index;hide=!almanac;first=false;
  int count=0,nearby=0;
  for(auto& pair:tiles)for(int q=0;q<44;q++)if(auto* comp=pair.Value.planted[q<11?q:q+1]){
   const int j=q%11;
   if(comp->GetStaticMesh()!=owner->CrownMeshes[q<11?j+2:16+q-11]){fail(TEXT("tree mesh"));return;}
   auto id=comp->GetMaterialIndex(j==5?TEXT("M_Annual"):TEXT("M_Bud"));
   if(id<0||comp->GetMaterial(id)!=sprays[j][0]){fail(TEXT("leaves"));return;}
   count+=comp->GetInstanceCount();
   if(j==visitRecord.species)for(int n=0;n<comp->GetInstanceCount();n++){
    FTransform xf;comp->GetInstanceTransform(n,xf,true);
    auto at=xf.GetLocation()*.01;if((P(at.X,at.Y)-here()).Size()<100)nearby++;
   }
  }
  if(shot<8&&(nearby<4||(visitRecord.point-here()).Size()>30.)){fail(TEXT("site"));return;}
  if(!count||dateIndex!=visitRecord.at||(index==7&&blanket<.42)){fail(TEXT("season"));return;}
  UE_LOG(LogTemp,Display,TEXT("SEASON_VIEW %d at %d trees %d local %d depth_mm %.2f x %.2f y %.2f"),shot,dateIndex,count,nearby,snowDepth*1000.,car.x,car.y);
  parkedStart=here();stage=1;clock=0;
 }
 clock+=dt;
 if(stage==1&&clock<1.13){bustle(t);footfall(t);camera(t);rainField(t);leafFall(t);return;}
 stage=2;
 if(seasonFilm){
  int j=frame%144;Hongdae::Input keys;
  if(j<83)keys.drive=.46;else if(j>115)keys.brake=true;
  drive(t,keys);stream(here());cycleYear();bustle(t);footfall(t);camera(t);rainField(t);leafFall(t);
  int16 samples[1000];streetSound(samples,1000,keys.drive,keys.brake);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(frame%144==0){
   UE_LOG(LogTemp,Display,TEXT("SEASON_DRIVE %d %.2f"),shot,(here()-parkedStart).Size());
   shot++;stage=0;
  }
 }else{
  rainField(t);leafFall(t);
  UE_LOG(LogTemp,Display,TEXT("SEASON_SCATTER %d falling %d resting %d"),shot,drifting,resting);
  shutter(review/FString::Printf(TEXT("Season_%02d.png"),shot));shot++;stage=0;
 }
}
