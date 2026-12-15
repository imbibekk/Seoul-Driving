// Components are created once on first use. Only the active driver view updates render targets.
MotorSeat::Head driverHead;
bool cabRequested=false,cabVisible=false,wipeOnce=false;
UMaterialInstanceDynamic* glassDrops=nullptr;
double glassTime=0,restTime=0,tripPedal=0,refreshRear=0,refreshNav=0;
UStaticMeshComponent* panels[5]{};
UMaterialInstanceDynamic* displays[4]{};
UMaterialInstanceDynamic* interiorStrip[2]{};
UMaterialInstanceDynamic* paintUnderGlass=nullptr;
USceneCaptureComponent2D* backGlass=nullptr;
int rearFrames=0,mapFrames=0;
bool setupCab(){
 if(backGlass)return true;
 const TCHAR* parts[]={TEXT("Cockpit"),TEXT("CarSteering"),TEXT("CarBonnet"),TEXT("WindscreenArm"),TEXT("WindscreenArm")};
 for(int i=0;i<5;i++){
  auto* mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Seoul/Meshes/SM_%s.SM_%s"),parts[i],parts[i]));
  if(!mesh)return false;
  auto* piece=panels[i]=NewObject<UStaticMeshComponent>(owner);
  piece->SetStaticMesh(mesh);piece->SetVisibility(false);piece->SetCastShadow(false);piece->SetReceivesDecals(false);
  piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);piece->SetCanEverAffectNavigation(false);piece->RegisterComponent();
 }
 auto instance=[&](int part,const TCHAR* label){
  auto* piece=panels[part];
  return piece->CreateDynamicMaterialInstance(piece->GetMaterialIndex(FName(label)));
 };
 for(int j=0;j<2;j++)interiorStrip[j]=instance(j,TEXT("M_DashAccent"));
 paintUnderGlass=instance(2,TEXT("M_DashHood"));
 glassDrops=instance(0,TEXT("M_DashRain"));
 if(!glassDrops||!paintUnderGlass||!interiorStrip[0]||!interiorStrip[1])return false;
 const TCHAR* feedNames[]={TEXT("M_DashCluster"),TEXT("M_DashMap"),TEXT("M_DashMirror"),TEXT("M_DashWing")};
 for(int j=0;j<4;j++){
  if(j!=3){
   auto* rt=NewObject<UTextureRenderTarget2D>(owner);owner->SeatScreens.Add(rt);
   rt->RenderTargetFormat=RTF_RGBA8_SRGB;
   rt->ClearColor=FLinearColor::Black;rt->TargetGamma=2.2;
   rt->InitAutoFormat(j==2?672:640,j==0?260:j==1?360:320);rt->UpdateResourceImmediate(true);
  }
  displays[j]=instance(0,feedNames[j]);if(!displays[j])return false;
  displays[j]->SetTextureParameterValue(TEXT("Feed"),owner->SeatScreens[FMath::Min(2,j)]);
 }
 backGlass=NewObject<USceneCaptureComponent2D>(owner);
 backGlass->TextureTarget=owner->SeatScreens[2];backGlass->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
 backGlass->FOVAngle=94;backGlass->bCaptureEveryFrame=false;backGlass->bCaptureOnMovement=false;
 backGlass->bAlwaysPersistRenderingState=true;backGlass->MaxViewDistanceOverride=35000;
 backGlass->ShowFlags.SetMotionBlur(false);backGlass->ShowFlags.SetDynamicShadows(false);
 for(auto* m:panels)backGlass->HideComponent(m);
 backGlass->HideComponent(veil);backGlass->RegisterComponent();
 return true;
}
void hideCab(){
 if(!cabVisible)return;
 for(auto* m:panels)m->SetVisibility(false);
 cabVisible=false;
}
void dial(int screen,FLinearColor ink){
 auto* rt=owner->SeatScreens[screen].Get();
 const FLinearColor ice(.84,.936,1.),night(.005,.011,.018),asphalt(.025,.05,.074),signal(1.,.144,.068);
 UKismetRenderingLibrary::ClearRenderTarget2D(owner,rt,screen?asphalt:night);
 FDrawToRenderTargetContext batch;UCanvas* page=nullptr;P span;
 UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(owner,rt,page,span,batch);
 if(!page)return;
 auto stroke=[&](P a,P b,double width,FLinearColor c){page->K2_DrawLine(a,b,width,c);};
 auto word=[&](FString str,double x,double y,double em,FLinearColor tint){
  page->K2_DrawText(GEngine->GetLargeFont(),str,P(x,y),P(em,em),tint,0,FLinearColor::Transparent,P(0,0),true,true);
 };
 if(screen==0){
  int kph=FMath::RoundToInt(FMath::Abs(car.speed)*3.6);
  bool fast=roadLimit&&kph>roadLimit;
  for(int j=0;j<44;j++){
   double u=j/43.,x=180+u*280,y=47.+22.*pow(1.-u,5.);
   stroke(P(x,y),P(x+2,y+11),4,j>38?signal:j<driverHead.rpm*.0094?ink:asphalt);
  }
  word(FString::FromInt(kph),320,119,5.05,fast?signal:ice);
  word(TEXT("km/h"),320,182,1.35,ink);
  int transmission=MotorSeat::gear(car.speed);
  word(transmission<0?FString(TEXT("R")):transmission==0?FString(TEXT("P")):FString::Printf(TEXT("D%d"),transmission),216,131,1.99,driverBrake?signal:ink);
  if(roadLimit){
   auto ring=[](int i){return P(424.,128.)+P(cos(i*PI/16.),sin(i*PI/16.))*34.;};
   for(int j=0;j<32;j++)stroke(ring(j),ring(j+1),6.,assistLimit?ink:signal);
   word(FString::FromInt(roadLimit),424,128,1.66,ice);
  }else word(TEXT("--"),424,128,1.66,ice);
  stroke(P(136,188),P(231,188),2.6,ink);stroke(P(409,188),P(504,188),2.6,ink);
 }else{
  mapFrames++;
  const P axis(cos(car.heading),sin(car.heading)),lateral(-axis.Y,axis.X),pin(320,202);
  auto px=[&](P p){P d=p-here();return pin+P(d|lateral,-(d|axis))*2.6;};
  auto roadLine=[&](P a,P b,double width,FLinearColor c){
   if(FMath::Min(a.X,b.X)>650||FMath::Max(a.X,b.X)<-10||FMath::Min(a.Y,b.Y)>370||FMath::Max(a.Y,b.Y)<-10)return;
   stroke(a,b,width,c);
  };
  for(auto& entry:tiles){
   if((entry.Value.origin+P(500,500)-here()).GetAbsMax()>710.)continue;
   for(auto& rd:entry.Value.roads)if(!rd.foot)
    roadLine(px(rd.a),px(rd.b),FMath::Clamp(rd.w*2.5,3.,22.),rd.w<4.5?FLinearColor(.09,.157,.204):FLinearColor(.25,.365,.437));
  }
  auto itinerary=[&](const auto& list){for(size_t i=1;i<list.size();i++)roadLine(px(pt(list[i-1].p)),px(pt(list[i].p)),13,ink);};
  if(job.live())itinerary(offers[job.id].path.track);
  if(routing())itinerary(gps.track);
  for(int k=0;k<2;k++)for(int j:{-1,1})stroke(pin-P(0,29),pin+P(22*j,15),k?14:27,k?ink:night);
  stroke(P(0,31),P(640,31),66,night);
  word(current>=0?stops[current].name:FString(TEXT("Seoul")),172,32,1.87,ice);
  auto civil=FDateTime(2024,1,1)+FTimespan::FromHours(FMath::Max(0,dateIndex));
  word(dateIndex<0?FString(TEXT("SEOUL")):civil.ToString(TEXT("%H:%M")),540,32,1.81,ink);
  stroke(P(0,352),P(640,352),4,ink);
 }
 UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(owner,batch);
}
bool seatMode()const{
 return first&&cabRequested&&!car.walking&&!aerial&&!riding&&!onBoat&&!onTrain&&!photo&&bayIndex<0&&!withBus;
}
bool showCab(double dt){
 if(!setupCab()){cabRequested=false;return false;}
 const int model=personal.model;
 const V sockets[]={{-.19,-.36,1.20},{-.18,-.36,1.39},{-.17,-.36,1.18},{.92,-.36,1.74}};
 const FLinearColor accents[]={{.052f,.86f,.72f},{1.f,.483f,.112f},{.21f,.52f,1.f},{1.f,.73f,.245f}};
 auto ink=accents[model];
 if(!cabVisible){
  for(auto* m:panels)m->SetVisibility(true);
  refreshRear=refreshNav=0.;driverHead=MotorSeat::Head{};driverHead.last=car.speed;cabVisible=true;
 }
 auto* shell=owner->CarBody.Get();auto pose=shell->GetComponentQuat();
 V base=shell->GetComponentLocation()+pose.RotateVector(sockets[model])*100.;
 auto local=[&](V v){return base+pose.RotateVector(v)*100.;};
 double wet=dateIndex<0?0.:archive[dateIndex].strength();
 double dim=dateIndex<0?(mood==2?.88:mood==1?.37:0.):archive[dateIndex].dusk();
 driverHead.update(dt,car.speed,car.steer,wet,tripPedal,CityFleet::tuning[model].pitch,wipeOnce);
 glassTime+=dt;restTime=driverHead.active?0.:restTime+dt;
 glassDrops->SetScalarParameterValue(TEXT("Seconds"),glassTime);
 glassDrops->SetScalarParameterValue(TEXT("Storm"),wet*(dateIndex>=0&&archive[dateIndex].flurries()?.42:1.));
 glassDrops->SetScalarParameterValue(TEXT("Stroke"),driverHead.phase);
 glassDrops->SetScalarParameterValue(TEXT("Rest"),restTime);
 wipeOnce=false;
 for(auto* m:interiorStrip)m->SetVectorParameterValue(TEXT("Tone"),ink*float(.68-.54*dim));
 paintUnderGlass->SetVectorParameterValue(TEXT("Tone"),model?paintTint(chosenPaint):FLinearColor(.032,.096,.128));
 panels[0]->SetWorldLocationAndRotation(base,pose);
 panels[1]->SetWorldLocationAndRotation(local(V(.47,0,-.331)),pose*FRotator(-20,0,car.steer*240.).Quaternion());
 double stretch=model==3?.56:model==2?.86:1.;
 panels[2]->SetWorldScale3D(V(stretch,.988,model==3?1.94:1.));
 panels[2]->SetWorldLocationAndRotation(base,pose);
 for(int i=0;i<2;i++){
  auto sweepPose=FRotator(48.,0.,driverHead.blade()).Quaternion();
  panels[3+i]->SetWorldLocationAndRotation(local(V(.965,.224+.715*i,-.194)),pose*sweepPose);
 }
 for(int j=0;j<4;j++)displays[j]->SetScalarParameterValue(TEXT("Gain"),(j<2?1.18:.8)*(1.-.72*dim));
 dial(0,ink);
 refreshNav-=dt;if(refreshNav<=0){dial(1,ink);refreshNav=.11;}
 refreshRear-=dt;
 if(refreshRear<=0){
  backGlass->SetWorldLocationAndRotation(local(V(-CityFleet::chassis[model].length-sockets[model].X-.03,.25,0)),pose*FRotator(-4,180,0).Quaternion());
  backGlass->CaptureScene();rearFrames++;refreshRear=.061;
 }
 auto aim=FRotator(-7.8+driverHead.pitch+FMath::Clamp(tilt*52.,-22.,18.),2.+FMath::Clamp(orbit*57.296,-79.,79.),driverHead.side*37.);
 owner->Eye->SetWorldLocationAndRotation(local(V(0,driverHead.side,driverHead.bounce())),pose*aim.Quaternion());
 owner->Eye->SetFieldOfView(99);
 return true;
}
