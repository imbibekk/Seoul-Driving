bool fleetReview=false,fleetFilm=false;
void vehicleLens(double angle,double height){
 double a=car.heading+FMath::DegreesToRadians(shot==1?angle:-angle);
 double range=(personal.model==3?6.94:personal.model==2?5.3:5.98);
 V target=pos(here(),lastZ+(personal.model==3?1.18:.765));
 V eye=pos(here()+P(cos(a),sin(a))*range,lastZ+height);
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());
 owner->Eye->SetFieldOfView(56.);
}
void inspectFleet(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("FLEET_FAIL %d %d %s"),shot,stage,why);stage=9;FPlatformMisc::RequestExit(false);};
 if(shot>=3){
  if(!selectCar(0,0)||owner->CarBody->GetStaticMesh()!=owner->FleetAssets[10]){fail(TEXT("restore"));return;}
  for(auto* tire:personal.wheels)if(tire->GetStaticMesh()!=owner->FleetAssets[13]){fail(TEXT("fastback rims"));return;}
  if(fleetFilm&&(frame!=576||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("audio"));return;}
  UE_LOG(LogTemp,Display,TEXT("FLEET_OK %d %s"),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const int destinations[]={25,30,29};
 const int colours[]={6,5,4};
 const int timeOfDay[]={0,1,0};
 int id=shot+1;
 if(stage==0){
  int stop=destinations[shot];
  if(!jump(stops[stop].point,stop)){fail(TEXT("load"));return;}
  swapCar(false);
  if(personal.model!=id){fail(TEXT("switch"));return;}
  for(int tint=0;tint<8;tint++){
   swapCar(true);
   if(owner->CarBody->GetMaterial(owner->CarBody->GetMaterialIndex(TEXT("M_FleetCoat")))!=owner->Finishes[chosenPaint+1]){fail(TEXT("paint"));return;}
  }
  if(!selectCar(id,colours[shot])){fail(TEXT("load"));return;}
  parkedStart=here();illuminate(timeOfDay[shot]);hide=true;first=false;
  bustle(0);footfall(0);camera(0);
  int count=0;for(auto& m:traffic)if(m.rig.model)count++;
  if(count!=18){fail(TEXT("moving pool"));return;}
  for(auto* wheel:personal.wheels)if(!wheel||!wheel->IsVisible()||wheel->GetStaticMesh()!=owner->FleetAssets[13+id]){fail(TEXT("axles"));return;}
  auto* body=owner->CarBody.Get();
  for(const TCHAR* slot:{TEXT("M_Diode"),TEXT("M_Plate20"),TEXT("M_FleetCoat"),TEXT("M_FleetGlass")})
   if(body->GetMaterialIndex(slot)<0){fail(TEXT("trim"));return;}
  vehicleLens(36,1.66);clock=0;stage=1;return;
 }
 clock+=dt;
 if(stage==1&&clock<1.35)return;
 if(fleetFilm){
  stage=2;const int j=frame%192;const double t=1./24.;
  Hongdae::Input controls;
  if(j>=96&&j<155)controls.drive=.74;
  if(j>=155)controls.brake=true;
  drive(t,controls);bustle(t);footfall(t);camera(t);
  if(j<96)vehicleLens(36.+117.*j/96.,1.65+.45*sin(j*PI/96.));
  else if(j<142)vehicleLens(130.+.59*(j-96),1.42);
  int16 samples[1000];streetSound(samples,1000,controls.drive,controls.brake);
  pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(j==191){
   auto distance=(here()-parkedStart).Size();
   UE_LOG(LogTemp,Display,TEXT("FLEET_MOTION %d metres %.3f final %.3f"),id,distance,car.speed);
   if(distance<3.||FMath::Abs(car.speed)>.1){fail(TEXT("film motion"));return;}
   shot++;stage=0;
  }
  return;
 }
 if(stage<5){
  const double angles[]={36.,91.,147.,189.};
  if(stage>1&&clock<.65){vehicleLens(angles[stage-1],stage==4?1.31:1.66);return;}
  shutter(review/FString::Printf(TEXT("Fleet_%d_%d.png"),id,stage-1));
  stage++;clock=0;return;
 }
 if(stage==5){
  first=true;camera(0);for(auto* wheel:personal.wheels)if(wheel->IsVisible()){fail(TEXT("hide wheels"));return;}
  first=false;camera(0);
  P driveStart=here();
  for(int n=0;n<120;n++){
   Hongdae::Input k;k.drive=n<70?.68:0.;k.turn=n<29?.18:0.;k.brake=n>=70;
   drive(1./60.,k);
   if(n==29&&(selectCar(0,0)||FMath::Abs(personal.motion.steering[0])<.001)){fail(TEXT("steering"));return;}
  }
  double distance=(here()-driveStart).Size();
  if(distance<1.21||FMath::Abs(car.speed)>.05||!driverBrake){fail(TEXT("drive"));return;}
  UE_LOG(LogTemp,Display,TEXT("FLEET_DRIVE %d metres %.3f rad %.3f stopped %.3f"),id,distance,personal.motion.phase[0],car.speed);
  if(!openBay(12)){fail(TEXT("bay"));return;}
  demonstrate=true;stage=6;return;
 }
 if(stage==6){
  for(int j=0;j<10&&lessonTick<345;j++)playParking(Kerbside::tick,{});
  if(lessonTick<345)return;
  if(!matched||carContacts){fail(TEXT("reverse"));return;}
  UE_LOG(LogTemp,Display,TEXT("FLEET_REVERSE %d contacts %d"),id,carContacts);
  highView=false;hide=true;camera(0);clock=0;stage=7;return;
 }
 if(stage==7&&clock>.85){
  shutter(review/FString::Printf(TEXT("Fleet_%d_4.png"),id));exitBay();shot++;stage=0;
 }
}
P parkedStart=P::ZeroVector;
