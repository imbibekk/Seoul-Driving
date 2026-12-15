int testMorning=0,testDawn=0,earlyCount=0,earlyRush=0;
void pulseTest(double dt){
 if(stage==9)return;
 auto fail=[&](const TCHAR* name){UE_LOG(LogTemp,Error,TEXT("PULSE_FAIL %s %d"),name,shot);stage=9;FPlatformMisc::RequestExit(false);};
 if(stage==0&&shot==0){
  if(!plazaStart()){fail(TEXT("spawn"));return;}
  if(archive.Num()!=8784||alternateSky.Num()!=8784||stations25.Num()!=269||counts25.Num()!=138){fail(TEXT("data"));return;}
  int mappedZones=0;
  for(int j=0;j<425;++j){
   double lo=5.,hi=0.;
   for(int m:{1,4,7,10})for(int k=0;k<7;k++)for(int h:{1,7,12,15,19,22}){
    double a=areaDemand(j,m,k,h);lo=FMath::Min(lo,a);hi=FMath::Max(hi,a);
    if(!FMath::IsFinite(a)||a<.15||a>2.81){fail(TEXT("foot traffic"));return;}
   }
   if(hi>lo+.001)mappedZones++;
  }
  int mappedStops=0;
  for(auto& st:stations25)if(neighborhood.IsValidIndex(zoneAt(st.p)))mappedStops++;
  if(mappedZones<395||mappedStops<245){fail(TEXT("zones"));return;}
  UE_LOG(LogTemp,Display,TEXT("FOOT_TRAFFIC 71400 varying %d stations %d"),mappedZones,mappedStops);
  int verified=0;
  for(auto& st:stations25){
   for(int h:{3320,3330,3296,8467}){
    auto v=observeCity(st.p,h);
    if(v.people<2||v.people>42||v.cars>36||v.cars<4||!FMath::IsFinite(v.flow)){fail(TEXT("demand"));return;}
    ++verified;
   }
  }
  int checkedSignals=0;
  for(auto& pair:stripes)for(auto& z:pair.Value){
   for(int i=0;i<2;i++)if(auto* pt=bankSites.Find(z.siteIndex*2+i)){
    const double gap=((*pt-z.p)|z.v)*(i*2-1);
    if(!z.signal||gap<z.half+.15||gap>z.half+3.82){fail(TEXT("bank"));return;}++checkedSignals;
   }
  }
  if(checkedSignals!=bankSites.Num()){fail(TEXT("signal count"));return;}
  UE_LOG(LogTemp,Display,TEXT("PULSE_CHECK samples %d banks %d restored %d suppressed %d historical %d lamps %d heads %d"),verified,checkedSignals,treesReturned,treesUnsafe,totalMeasured,streetMatches,poleMatches);
  pulseHour(1416);if(dateIndex!=1440||!momentLabel().Contains(TEXT("2025-03-01"))){fail(TEXT("march"));return;}
  pulseHour(-1);if(dateIndex!=8783||!momentLabel().Contains(TEXT("2025-12-31"))){fail(TEXT("wrap"));return;}
  pulseHour(8464);if(demand.festival){fail(TEXT("festival early"));return;}
 }
 const int tests[]={3320,3330,3296,3303,3324,4289,8467,3320,3330,3291,8467,3303};
 if(shot>=int(UE_ARRAY_COUNT(tests))){
  if(testMorning<=testDawn||earlyCount<=earlyRush){fail(TEXT("rush contrast"));return;}
  UE_LOG(LogTemp,Display,TEXT("PULSE_OK %d %s"),shot,*review);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const FString file=review/FString::Printf(TEXT("Pulse_%02d.png"),shot);
 if(stage==0){
  if(shot==7||shot==11){if(!jump(stops[25].point,25)){fail(TEXT("drive spawn"));return;}}
  pulseHour(tests[shot]);
  if(shot<7&&(demand.code!=2534||demand.festival!=(shot==6))){fail(TEXT("local"));return;}
  if(!shot&&(demand.on!=549||demand.off!=13209)){fail(TEXT("am"));return;}
  if(shot==1&&(demand.on!=10206||demand.off!=1474)){fail(TEXT("pm"));return;}
  if(shot==5&&(!sharingRain||archive[dateIndex].rain<9.6)){fail(TEXT("rain"));return;}
  for(int i=0;i<65;i++){bustle(1./30.);footfall(1./30.);}
  int countPeople=0,countCars=0,countSquare=0,flowY=0;
  for(auto& q:walkers)if(q.live){
   ++countPeople;
   if(plazaRise(q.p)>.001){
    ++countSquare;if(q.u.Y>.5)++flowY;else if(q.u.Y<-.5)--flowY;
   }
  }
  for(auto& m:traffic)if(m.live)++countCars;
  if(shot==0){testMorning=countPeople;earlyCount=countCars;}
  if(shot==2)testDawn=countPeople;
  if(shot==9)earlyRush=countCars;
  UE_LOG(LogTemp,Display,TEXT("PULSE_RESULT %d people %d plaza %d south %d cars %d cap %d rain %d speed %.2f"),shot,countPeople,countSquare,flowY,countCars,demand.cars,int(sharingRain),vehicleCeiling(P(20.,45.),P(0.,-1.),16.));
  if((shot==0&&flowY>=0)||(shot==1&&flowY<=0)){fail(TEXT("direction"));return;}
  if(shot==6&&(!winterLights||!winterLights->IsVisible())){fail(TEXT("lights"));return;}
  if(shot==5){
   int umbrellas=0;for(auto& w:walkers)if(w.live&&w.umbrella&&w.umbrella->IsVisible())++umbrellas;
   if(umbrellas<1){fail(TEXT("umbrellas"));return;}
   UE_LOG(LogTemp,Display,TEXT("PULSE_RAIN covers %d"),umbrellas);
  }
  if(countPeople>demand.people||countCars>demand.cars||(!countSquare&&shot<7)){fail(TEXT("scene"));return;}
  if(shot==11){
   Hongdae::Input driveInput;driveInput.drive=1;P p0=here();
   for(int i=0;i<70;i++){drive(1./30.,driveInput);stream(here());bustle(1./30.);footfall(1./30.);}
   if((p0-here()).Size()<3.){fail(TEXT("travel"));return;}
  }
  camera(0);lightStreet();hide=shot!=4&&shot!=11;
  if(hide){owner->CarBody->SetVisibility(false,true);hideHero();}
  V eye(-16.,181.,2.04),aim(-13.,114.,3.1);
  if(shot==6){eye=V(-23.,169.,2.05);aim=V(-31.,104.,3.6);}
  if(shot==5){eye=V(-14.,168.,1.88);aim=V(-13.,110.,2.9);}
  if(shot>=7){eye=V(20.,120.,6.6);aim=V(14.,4.,1.4);}
  if(shot==10){eye=V(-18.,162.,2.12);aim=V(48.,212.,7.8);}
  if(hide){owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());owner->Eye->SetFieldOfView(73.);}
  clock=0;stage=1;
 }else if(stage==1){
  clock+=dt;rainField(dt);leafFall(dt);
  if(clock>(shot?.98:2.1)){FScreenshotRequest::RequestScreenshot(file,!hide,false);stage=2;clock=0.;}
 }else if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>2000){
  stage=0;clock=0.;shot++;
 }else if((clock+=dt)>16.)fail(TEXT("capture"));
}
