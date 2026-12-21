bool showVisit(int kind){
 if(!jump(kind==1?P(-3650,5500):P(7760,4850),-1))return false;
 aerial=false;pulseHour(kind==1?6476:5996);
 P v=showCentre(kind)-here();car.heading=atan2(v.Y,v.X);camera(0);return true;
}
double gateEV=0.,jointAge=10.,jointVolume=0.;
USpotLightComponent* readingLamp[2]{};
void lightRoom(){
 const CoffeeSite* cafe=touring63?nullptr:nearCoffee(here(),13.);
 bool lobby=touring63&&!stop63&&!ride63;
 for(int i=0;i<2;i++){
  auto*& bulb=readingLamp[i];
  if(!cafe&&!lobby){if(bulb)bulb->SetVisibility(false);continue;}
  if(!bulb){
   bulb=NewObject<USpotLightComponent>(owner);
   bulb->SetMobility(EComponentMobility::Movable);bulb->SetIntensityUnits(ELightUnits::Candelas);
   bulb->SetOuterConeAngle(66.f);bulb->SetInnerConeAngle(31.f);bulb->SetCastShadows(false);
   bulb->SetLightColor(i?FLinearColor(1.,.74,.47):FLinearColor(1.,.79,.59));bulb->RegisterComponent();
  }
  double side=i?1.:-1.;
  V lamp=lobby?pos(landing63(4.6*side,38.),base63+5.23):pos(cafe->at(1.83*side,2.64),coffeeLevel(*cafe)+2.69);
  bulb->SetWorldLocationAndRotation(lamp*100.,FRotator(-90.,0.,0.));bulb->SetVisibility(true);
  bulb->SetAttenuationRadius(lobby?790.:391.);bulb->SetIntensity(lobby?108.:19.);
 }
}
void skyGrade(double dt){
 lightRoom();
 double target=touring63?(ride63?.18:stop63==2?-.19:stop63?.05:.51):car.walking&&nearCoffee(here())?.36:0.;
 gateEV+=(target-gateEV)*(1.-exp(-dt*(target>gateEV?1.36:3.6)));
 if(touring63||FMath::Abs(gateEV)>.0001)owner->Eye->PostProcessSettings.AutoExposureBias=roadEV+woodlandEV+gateEV;
 jointAge+=dt;
 if(touring63||aerial||car.walking||photo||map||onBoat||onTrain)return;
 P at=here();double speed=FMath::Abs(car.speed);
 if(speed>1.4&&jointAge>FMath::Min(.14,1.7/speed)){
  if(auto* tile=tiles.Find(cell(at)))for(const auto& seam:tile->joints){
   P delta=at-seam.p;
   if(FMath::Abs(lastZ-seam.z)>1.1||delta.SizeSquared()>seam.half*seam.half+5.)continue;
   if(FMath::Abs(FMath::Abs(delta|seam.u)-1.34)>FMath::Max(.115,.57*speed*dt))continue;
   jointVolume=FMath::Min(1.,speed/18.);jointAge=0.;break;
  }
 }
 if(jointAge<.44)owner->Eye->AddWorldOffset(V(0,0,2.78*jointVolume*exp(-jointAge*9.)*sin(jointAge*39.)));
}
void skylineView(V eye,V aim,float fov){
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());owner->Eye->SetFieldOfView(fov);
}
void eventLens(int kind){
 V centre=pos(showCentre(kind),Han::surface(showCentre(kind).X));
 optic=centre+(kind==1?V(-87,554,52):V(-80,-396,39));
 auto angles=(centre+V(0,0,106)-optic).Rotation();
 azimuth=angles.Yaw;altitude=angles.Pitch;angleView=65.;look();
}
void skyStudy(double dt){
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("SKY_FAIL %d %s"),shot,why);FPlatformMisc::RequestExit(false);};
 if(shot>=10){UE_LOG(LogTemp,Display,TEXT("SKY_OK %d %s"),shot,*review);FPlatformMisc::RequestExit(false);return;}
 FString file=review/FString::Printf(TEXT("Sky_%02d.png"),shot);
 clock+=dt;
 if(!stage){
  hide=true;
  if(!shot){
   if(!startBridge()){fail(TEXT("Bridge"));return;}
   pulseHour(2970);camera(0);
   UE_LOG(LogTemp,Display,TEXT("BRIDGE %.1f panels %d"),gps.length(),curtainCount);
  }
  if(shot==1){
   for(int i=0;i<=75;i++){
    auto q=gps.at(12.*i);P p=pt(q.p);car.x=p.X;car.y=p.Y;lastZ=q.z+.137;
    P v=pt(gps.at(12.*i+5.).p)-p;car.heading=atan2(v.Y,v.X);
    if(!stream(here())){fail(TEXT("stream"));return;}
   }
   camera(0);
  }
  if(shot==2){
   if(!startLobby()||!nearPortal(here())||!liftCab||curtainCount<13436){fail(TEXT("Entry"));return;}
   skylineView(pos(landing63(188.,405.),base63+137.),pos(towerXY(),base63+120.),60.);
  }
  if(shot==3){
   P gate=landing63(0.,46.44);int blocked=0;
   for(int i=0;i<=100;i++)if(!free(FMath::Lerp(parked,gate,i*.01),.28))++blocked;
   if(blocked){fail(TEXT("Parking path"));return;}
   UE_LOG(LogTemp,Display,TEXT("APPROACH %d blocked, parking %.2f %.2f ground %.2f floor %.2f"),blocked,parked.X,parked.Y,terrain(gate),base63);
   enter63();visitorCamera();
  }
  if(shot==4){
   for(int i=0;i<30;i++)move63(.1,1.,0.);
   call63(1);if(!ride63){fail(TEXT("Board"));return;}
   advance63(ride63*.52+2.25);visitorCamera();
  }
  if(shot==5){
   advance63(29.);if(stop63!=1||!atLift()){fail(TEXT("60F"));return;}
   placeVisitor(-10.,24.,facing63());visitorPitch=-.26;visitorCamera();
  }
  if(shot==6){
   placeVisitor(0.,28.41,facing63());call63(2);advance63(14.);
   if(stop63!=2||!atLift()){fail(TEXT("Roof"));return;}
   placeVisitor(-11.,25.4,facing63()-.27);visitorPitch=-.085;visitorCamera();
  }
  if(shot==7){
   placeVisitor(0.,28.41,facing63());call63(0);advance63(51.);
   if(stop63!=0||ride63){fail(TEXT("Ground"));return;}
   leave63();pulseHour(2973);
   skylineView(pos(landing63(-162.,362.),base63+71.),pos(towerXY(),base63+122.),65.);
  }
  if(shot>=8){
   if(!showVisit(shot-7)){fail(TEXT("Venue"));return;}
   eventLens(shot-7);
   if(!channelGap(showCentre(shot-7))){fail(TEXT("Off river"));return;}
  }
  hide=true;doorTick(1.);waterTick(.25);skyGrade(.3);stage=1;ticks=0;clock=0.;
 }else if(stage==1){
  waterTick(.03125);
  if(++ticks>=40){
   if(shot>=8&&showDots<400){fail(TEXT("Lights"));return;}
   TArray<uint8> sampleBytes;
   for(int i=0;i<24;i++){
    int16 outSamples[2000];stereoStreet(outSamples,1000,0.,false);
    sampleBytes.Append(reinterpret_cast<uint8*>(outSamples),sizeof(outSamples));
    if(ride63)elapsed63+=1./24.;
    if(shot>=8)eventAge+=1./24.;
   }
   if(ride63)elapsed63-=1.;
   if(!FFileHelper::SaveArrayToFile(sampleBytes,*(file+TEXT(".pcm")))){fail(TEXT("Sound"));return;}
   UE_LOG(LogTemp,Display,TEXT("SKY_FRAME %d %d %.1f ms"),shot,showDots,1000.*clock/ticks);
   FScreenshotRequest::RequestScreenshot(file,false,false);stage=2;clock=0.;
  }
 }else if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>4096){
  ++shot;stage=0;clock=0;
 }else if(clock>45.)fail(TEXT("Timeout"));
}
