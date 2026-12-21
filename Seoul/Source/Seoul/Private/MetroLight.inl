// City lighting in projected metres. Reuse a bounded set of light components as
// kilometres stream in, with independently moving beams for the closest cars.
 int mood=1;
 bool lightReview=false;
 static FLinearColor streetTint(uint8 kind){
  static const FLinearColor tints[]={FLinearColor(1.,.744,.478),FLinearColor(1.,.55,.32),FLinearColor(.61,.85,1.),FLinearColor(1.,.825,.635),FLinearColor(.86,.925,1.)};
  return tints[kind<UE_ARRAY_COUNT(tints)?kind:0];
 }
 struct SourceLamp {V p;P axis;float power;uint8 kind;};
 TArray<USpotLightComponent*> beams;
 TArray<UMaterialInstanceDynamic*> dimmers;
 TArray<SourceLamp> pools;
 P litCentre{1.e8,1.e8};
 TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> groundLights;
 #include "MetroRelight.inl"
 void shadeGround(UMaterialInstanceDynamic* item){
  seasonSkin(item);setSolar(item);
  item->SetScalarParameterValue(TEXT("Dusk"),dateIndex>=0?float(FMath::Max(archive[dateIndex].dusk(),archive[dateIndex].strength()*.73)):mood==0?0.f:mood==1?.58f:1.f);
  item->SetScalarParameterValue(TEXT("Wet"),float(damp()));
 }
 bool lighting(){
  for(auto m:{Road,Light,VillaSkin,BusinessSkin,TowerGlass,Floodlit,KyoboRibbon,AtriumFinish,CornerType,PalaceStone,Wake,Boulevard,FieldPaint,Wayfinding,SeoulFront,CivicStone,CoffeeRoom}){
   auto* inst=UMaterialInstanceDynamic::Create(owner->Palette[m],owner);
   if(!inst)return false;
   dimmers.Add(inst);owner->Palette[m]=inst;
  }
  for(int i=0;i<44;i++){
   auto* spot=NewObject<USpotLightComponent>(owner);
   spot->SetMobility(EComponentMobility::Movable);spot->SetCastShadows(!baselineLight&&(i==0||i==2));spot->ShadowResolutionScale=.5f;
   spot->SetIntensityUnits(ELightUnits::Candelas);
   spot->SetVisibility(false);
   spot->RegisterComponent();beams.Add(spot);
  }
  int value=1;
  FParse::Value(FCommandLine::Get(),TEXT("LightMode="),value);
  illuminate(FMath::Clamp(value,0,2));return true;
 }
 void illuminate(int preset){
  if(dateIndex>=0){dateIndex=-1;cycleYear();covers(false);if(veil)veil->SetVisibility(false);}
  if(winterLights)winterLights->SetVisibility(false);
  owner->Eye->PostProcessSettings.bOverride_ColorGain=false;
  mood=preset;litCentre=P(1.e8,1.e8);
  for(auto* lamp:beams)lamp->SetVisibility(false);
  for(auto* item:dimmers){
   setSolar(item);
   item->SetScalarParameterValue(TEXT("Dusk"),preset==0?0.f:preset==1?.78f:1.f);
   item->SetScalarParameterValue(TEXT("Wet"),preset==0?0.f:1.f);
  }
  for(auto& q:groundLights)if(auto* m=q.Get())shadeGround(m);
  UWorld* world=owner->GetWorld();
  for(TActorIterator<ADirectionalLight> it(world);it;++it){
   auto* d=it->FindComponentByClass<UDirectionalLightComponent>();if(!d)continue;
   d->SetWorldRotation(FRotator(preset==0?-22.:preset==1?-12.:-5.1,-125.,0));
   d->SetIntensity(preset==0?7.5f:preset==1?4.67f:1.68f);
   d->SetLightColor(preset==0?FLinearColor(1.,.89,.8):preset==1?FLinearColor(.84,.903,1.):FLinearColor(.42,.55,1.));
  }
  for(TActorIterator<ASkyLight> it(world);it;++it){
   auto* d=it->FindComponentByClass<USkyLightComponent>();if(!d)continue;
   d->SetIntensity(preset==0?2.6f:preset==1?2.84f:2.87f);
   d->SetLightColor(preset==0?FLinearColor::White:FLinearColor(.792,.876,1.));
  }
  for(TActorIterator<AExponentialHeightFog> it(world);it;++it){
   auto* d=it->FindComponentByClass<UExponentialHeightFogComponent>();if(!d)continue;
   d->SetFogDensity(preset==0?.0145f:preset==1?.023f:.021f);
   d->SetFogInscatteringColor(preset==0?FLinearColor(.245,.312,.39):preset==1?FLinearColor(.079,.119,.201):FLinearColor(.019,.034,.081));
   d->SetDirectionalInscatteringColor(preset==0?FLinearColor(.07,.09,.14):FLinearColor(.013,.022,.048));
  }
  auto& grade=owner->Eye->PostProcessSettings;
  grade.bOverride_BloomIntensity=true;grade.BloomIntensity=preset==0?.23f:preset==1?.34f:.41f;
  grade.bOverride_AutoExposureBias=true;roadEV=grade.AutoExposureBias=preset==0?0.f:preset==1?.14f:.35f;
  grade.bOverride_ReflectionMethod=preset!=0;grade.ReflectionMethod=EReflectionMethod::ScreenSpace;
  grade.bOverride_ScreenSpaceReflectionIntensity=true;grade.ScreenSpaceReflectionIntensity=99;
  grade.bOverride_ScreenSpaceReflectionQuality=true;grade.ScreenSpaceReflectionQuality=92;
  if(checking)UE_LOG(LogTemp,Display,TEXT("CITY_LIGHT_MODE %d"),mood);
 }
 void lightStreet(){
  if(!mood)return;
  if(aerial){for(auto* lamp:beams)lamp->SetVisibility(false);return;}
  P h=here();
  if((h-litCentre).SizeSquared()>16){
   pools.Reset();litCentre=h;
   for(const auto& platform:localStops){
    if(!platform.roof||(platform.centre-h).SizeSquared()>48.*48.)continue;
    for(double along:{-.93,.93}){
     P bulb=platform.centre+platform.normal*.97+platform.axis*along;
     pools.Add({pos(bulb,platform.level+2.57),platform.normal,39.f,4});
    }
   }
   if(year25&&demand.festival){
    for(auto& tree:plazaTrees){
     P offset=tree.p-h;
     if(offset.SizeSquared()<47.*47.)pools.Add({pos(tree.p,3.25),P(1.,0.),285.f,uint8(1+int(FMath::Abs(tree.p.Y)/9.)%3)});
    }
   }
   for(auto& item:tiles){
    auto& tile=item.Value;
    if((tile.origin+P(500,500)-h).GetAbsMax()>615)continue;
    for(auto& q:tile.deckLights)if((q-pos(h,lastZ)).SizeSquared()<48.*48.)pools.Add({q,P(1,0),28.f,0});
    for(auto& q:tile.alleyLight)if((q-pos(h,lastZ)).SizeSquared()<94.*94.)pools.Add({q,P(1,0),168.f,0});
    for(auto& q:tile.bulbs)if((q-pos(h,lastZ)).SizeSquared()<110.*110.)pools.Add({q,P(1,0),257.f,0});
    for(auto& sign:tile.signs){
     if(sign.level!=1||(sign.p-h).SizeSquared()>55.*55.)continue;
     P n(sign.axis.Y,-sign.axis.X);
     if(((h-sign.p)|n)<0)continue;
     auto q=sign.p+n*.86;
     uint8 kind=uint8(1+sign.type%3);
     pools.Add({pos(q,terrain(q)+2.81),n,18.f,kind});
    }
   }
   pools.Sort([&](const SourceLamp& a,const SourceLamp& b){
    auto score=[&](const SourceLamp& e){return (e.p-pos(h,lastZ)).SizeSquared()*(e.kind?3.5:1.);};
    return score(a)<score(b);
   });
  }
  int i=0;
  auto cast=[&](V q,FRotator aim,FLinearColor c,float cd,float radius,float cone,float softness){
   if(i>=beams.Num()||cd<.03f)return;
   auto* lamp=beams[i++];
   lamp->SetWorldLocationAndRotation(q*100.,aim);lamp->SetLightColor(c);
   lamp->SetIntensity(cd);lamp->SetAttenuationRadius(radius*100.);
   lamp->SetOuterConeAngle(cone);lamp->SetInnerConeAngle(cone*.39f);
   lamp->SetSourceRadius(softness);lamp->SetVisibility(true);
  };
  auto motor=[&](P p,double z,P u,double slope,float strength,bool braking,bool player){
   auto yaw=FMath::RadiansToDegrees(atan2(u.Y,u.X));P side(-u.Y,u.X);
   for(double edge:{-1.,1.}){
    P off=side*edge*.689;
    cast(pos(p+u*2.31+off,z+.66+slope*2.31),FRotator(-5.+FMath::RadiansToDegrees(atan(slope)),yaw+edge*3.,0),
      FLinearColor(.78,.881,1.),strength*(player?(bayIndex>=0?105.f:630.f):174.f),player?40.f:29.f,player?23.f:21.f,9.f);
    cast(pos(p-u*2.32+off,z+.71-slope*2.32),FRotator(-28.,yaw+180.,0),
      FLinearColor(1.,.019,.009),strength*(braking?2.48f:.52f),4.2f,64.f,13.f);
   }
  };
  P u(cos(parkYaw),sin(parkYaw));auto body=owner->CarBody->GetComponentTransform();
  if(rental>=0){
   P ahead(cos(car.heading),sin(car.heading));
   cast(pos(h+ahead*.88,lastZ+.71),FRotator(-9.,FMath::RadiansToDegrees(car.heading),0.),FLinearColor(.91,.97,1.),166.f,16.f,26.f,10.f);
  }
  if(!car.walking)motor(parked,lastZ,u,body.GetUnitAxis(EAxis::X).Z,1.f,driverBrake,true);
  if(service>=0){
   P side(-busU.Y,busU.X);double yaw=FMath::RadiansToDegrees(busYaw);
   for(double edge:{-1.,1.}){
    P p=busP+busU*5.41+side*edge*.91;
    cast(pos(p,busZ+.75),FRotator(-5.,yaw+edge*2.,0),FLinearColor(.84,.92,1.),430.f,32.f,23.f,11.f);
    cast(pos(p-busU*10.78,busZ+.86),FRotator(-28.,yaw+180.,0),FLinearColor(1.,.014,.002),trip.velocity<1.?2.9f:.55f,4.f,62.f,12.f);
   }
  }
  TArray<int,TInlineAllocator<36>> nearCars;
  for(int n=0;n<traffic.Num();n++)if(traffic[n].live&&(traffic[n].point-h).SizeSquared()<52.*52.)nearCars.Add(n);
  nearCars.Sort([&](int a,int b){return (traffic[a].point-h).SizeSquared()<(traffic[b].point-h).SizeSquared();});
  for(int j=0;j<FMath::Min(5,nearCars.Num());j++){
   const auto& m=traffic[nearCars[j]];
   float gain=1.f-float(FMath::SmoothStep(32.,52.,(m.point-h).Size()));
   motor(m.point,m.z+.05,m.heading,m.body->GetForwardVector().Z,gain,m.braking,false);
  }
  for(auto& point:pools){
   if(i>=beams.Num())break;
   float factor=1.-FMath::SmoothStep(point.kind?28.:58.,point.kind?54.:110.,(point.p-pos(h,lastZ)).Size());
   cast(point.p-V(0,0,.17),FRotator(point.kind==4?-83.:point.kind?-46.:-90.,FMath::RadiansToDegrees(atan2(point.axis.Y,point.axis.X)),0),
    streetTint(point.kind),point.power*factor,point.kind?8.7:21.,point.kind?65.:64.,point.kind?37.:24.);
  }
  for(;i<beams.Num();i++)beams[i]->SetVisibility(false);
  emitters();
 }
 bool driverBrake=false;
 void checkLight(double dt){
  static const int views[]={25,29,30,27,26,9,28,31};
  if(shot>=int(UE_ARRAY_COUNT(views))*3){UE_LOG(LogTemp,Display,TEXT("LIGHT_REVIEW_OK %s"),*review);FPlatformMisc::RequestExit(false);return;}
  int id=views[shot/3],setting=shot%3;
  FString file=review/FString::Printf(TEXT("Time_%02d_%d.png"),id,setting);
  clock+=dt;
  if(stage==0){
   if(setting==0){
    aerial=id==26||id==28||id==31;
    if(!jump(stops[id].point,id)){UE_LOG(LogTemp,Error,TEXT("LIGHT_BAD_STOP %d"),id);FPlatformMisc::RequestExit(false);return;}
    bustle(.01);footfall(.01);
   }
   illuminate(setting);hide=true;camera(0);
   stage=1;clock=0;ticks=0;
  }else if(stage==1&&++ticks>24&&clock>1.74){
   int visible=0;for(auto* b:beams)if(b->IsVisible())visible++;
   if((visible>0)!=(setting>0&&!aerial)){UE_LOG(LogTemp,Error,TEXT("LIGHT_BAD_POOL %d"),visible);FPlatformMisc::RequestExit(false);return;}
   UE_LOG(LogTemp,Display,TEXT("LIGHT_CAPTURE %d %d sources %d"),id,setting,visible);
   FScreenshotRequest::RequestScreenshot(file,false,false);stage=2;clock=0;
  }else if(stage==2&&!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>2048){
   shot++;stage=0;clock=0;
  }else if(clock>30.){UE_LOG(LogTemp,Error,TEXT("LIGHT_TIMEOUT"));FPlatformMisc::RequestExit(false);}
 }
