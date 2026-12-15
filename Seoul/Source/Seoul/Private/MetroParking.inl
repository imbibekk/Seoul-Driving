int bayIndex=-1,lessonTick=0,parkingBest[25]{},carContacts=0;
bool parkingTest=false,highView=true,demonstrate=false,matched=false,touched=false,perfect=false;
double parkedFor=0.,parkingDebt=0.,parkClock=0.;
Kerbside::Pose parkingPose()const{
 const auto& bay=parking[bayIndex];P delta=here()-bay.at;
 return {delta|bay.axis,delta|bay.side(),std::remainder(car.heading-atan2(bay.axis.Y,bay.axis.X),2.*PI)};
}
const TCHAR* parkingStreet()const{
 static const TCHAR* streets[]={
  #include "MetroParkingNames.inl"
 };
 return streets[bayIndex];
}
bool clearBay(P p)const{
 if(bayIndex<0)return false;
 const auto& bay=parking[bayIndex];P delta=p-bay.at;
 return FMath::Abs(delta|bay.axis)<14.&&(delta|bay.side())> -6.7&&(delta|bay.side())<2.;
}
void bayCamera(){
 if(!highView)return;
 const auto& bay=parking[bayIndex];
 P focusAt=bay.at-bay.side()*1.68;
 P eye=focusAt-bay.axis*2.36;
 double groundZ=terrain(bay.at);
 V source=pos(eye,groundZ+23.6),aim=pos(focusAt,groundZ+.61);
 owner->Eye->SetWorldLocationAndRotation(source*100.,(aim-source).Rotation());owner->Eye->SetFieldOfView(76);
}
void exitBay(){
 bayIndex=-1;matched=demonstrate=false;highView=true;camera(0);
}
bool openBay(int i){
 if(i<0||i>=25||earlierKerb)return false;
 const auto& site=parking[i];aerial=false;
 if(!jump(site.at-site.side()*3.63,-1))return false;
 P spawn=site.at+site.axis*Kerbside::start+site.side()*Kerbside::offset;
 bayIndex=i;car=Hongdae::Motion{};car.metropolitan=true;
 car.x=spawn.X;car.y=spawn.Y;car.heading=atan2(site.axis.Y,site.axis.X);
 lastZ=terrain(spawn)+.137;parked=spawn;parkYaw=car.heading;highView=true;hide=false;showKeys=false;notice=0;
 matched=demonstrate=touched=perfect=false;
 lessonTick=carContacts=0;parkedFor=parkingDebt=parkClock=0;
 locate();readLimit();bustle(0);footfall(0);camera(0);bayCamera();return true;
}
void playParking(double dt,Hongdae::Input keys){
 parkingDebt+=FMath::Clamp(dt,0.,.15);
 bool overrideDemo=keys.drive!=0.||keys.turn!=0.||keys.brake;
 if(overrideDemo&&demonstrate)demonstrate=false;
 while(parkingDebt>=Kerbside::tick){
  parkingDebt-=Kerbside::tick;
  Hongdae::Input controls=demonstrate?Kerbside::lesson(lessonTick++,car.speed):keys;
  if(!demonstrate&&FMath::Abs(car.speed)>2.18&&car.speed*keys.drive>0.)controls.drive=0.;
  if(matched){controls={};controls.brake=true;}
  double before=FMath::Abs(car.speed);
  drive(Kerbside::tick,controls);
  if(before>.28&&car.speed==0&&!controls.brake)carContacts++;
  if(!matched){
   if(overrideDemo||before>.01)touched=true;
   if(touched)parkClock+=Kerbside::tick;
   auto state=parkingPose();
   if(state.fits()&&FMath::Abs(car.speed)<.04)parkedFor+=Kerbside::tick;else parkedFor=0;
   if(parkedFor>=.75){
    matched=true;
    perfect=lessonTick==0;
    if(perfect)parkingBest[bayIndex]=FMath::Max(parkingBest[bayIndex],FMath::Max(1,state.marks()-carContacts*5));
   }
  }
 }
 if(demonstrate&&lessonTick>=370&&!matched)demonstrate=false;
 if((here()-parking[bayIndex].at).Size()>20.){exitBay();return;}
 bustle(dt);footfall(dt);camera(dt);bayCamera();
}
void parkingInput(APlayerController* pc,double dt){
 auto key=[&](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto held=[&](FKey k){return int(pc->IsInputKeyDown(k));};
 if(key(EKeys::Escape)||key(EKeys::X)||key(EKeys::Enter)){exitBay();return;}
 if(key(EKeys::Left)||key(EKeys::Right)){openBay((bayIndex+(key(EKeys::Left)?24:1))%25);return;}
 if(key(EKeys::R)||key(EKeys::Z)){bool demo=key(EKeys::Z);openBay(bayIndex);demonstrate=demo;return;}
 if(key(EKeys::V))highView=!highView;
 if(key(EKeys::B))hide=!hide;
 Hongdae::Input keys;
 keys.drive=held(EKeys::W)-held(EKeys::S);keys.turn=held(EKeys::D)-held(EKeys::A);keys.brake=held(EKeys::SpaceBar);
 playParking(dt,keys);
}
void reviewParking(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("PARK_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 if(shot>=25){UE_LOG(LogTemp,Display,TEXT("PARK_OK 25 %s"),*review);stage=9;FPlatformMisc::RequestExit(false);return;}
 if(stage==0){
  if(!openBay(shot)){fail(TEXT("open"));return;}
  illuminate(shot%3);lightStreet();
  const auto& bay=parking[shot];
  for(double edge:{-1.,1.})if(free(bay.at+bay.axis*edge*Kerbside::neighbour,.24)){fail(TEXT("contact"));return;}
  if(visibleCars<2){fail(TEXT("visibility"));return;}
  demonstrate=true;stage=1;clock=0;
 }
 clock+=dt;
 if(stage==1&&clock<.76)return;
 if(stage==1||stage==3||stage==5||stage==7){
  if(stage!=1&&clock<.51)return;
  FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Bay_%02d_%d.png"),shot,stage/2),false,false);
  stage++;clock=0;return;
 }
 if(stage==8){
  if(!openBay(shot)){fail(TEXT("manual start"));return;}
  for(int n=0;n<345;n++)playParking(Kerbside::tick,Kerbside::lesson(n,car.speed));
  if(!matched||!perfect||parkingBest[shot]<97){fail(TEXT("manual scoring"));return;}
  UE_LOG(LogTemp,Display,TEXT("PARK_INPUT_SCORE %d %d"),shot,parkingBest[shot]);
  exitBay();
  if(bayIndex>=0||!free(here(),.92)){fail(TEXT("return"));return;}
  shot++;stage=0;return;
 }
 if(stage==6){highView=false;camera(0);stage=7;clock=0;return;}
 int limit=stage==2?158:344;
 for(int j=0;j<8&&lessonTick<limit;j++)playParking(Kerbside::tick,{});
 if(bayIndex<0||!demonstrate){fail(TEXT("interrupted"));return;}
 if(lessonTick>=limit){
  auto pose=parkingPose();
  UE_LOG(LogTemp,Display,TEXT("PARK_TRIAL %d step %d x %.3f y %.3f degrees %.3f contact %d cars %d fit %d"),shot,lessonTick,pose.x,pose.y,pose.degrees(),carContacts,visibleCars,int(matched));
  if(stage==4&&(!matched||perfect||carContacts||pose.marks()<97||parkingBest[shot]!=0)){fail(TEXT("position"));return;}
  stage++;clock=0;
 }
}
bool kerbFilm=false;
void filmParking(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto finish=[&](bool ok){
  if(ok){UE_LOG(LogTemp,Display,TEXT("PARK_FILM_OK 576 %s"),*review);}
  else {UE_LOG(LogTemp,Error,TEXT("PARK_FILM_FAIL %d"),frame);}
  stage=9;FPlatformMisc::RequestExit(false);
 };
 if(shot>=3){finish(frame==576&&FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))));return;}
 if(!stage){
  const int indices[]={12,18,17};
  if(!openBay(indices[shot])){finish(false);return;}
  illuminate(shot);lightStreet();demonstrate=true;highView=shot!=1;hide=shot==1;
  camera(0);bayCamera();stage=1;clock=0;return;
 }
 clock+=dt;
 if(clock<1.25)return;
 int j=frame%192;
 if(j>=20)playParking(1./24.,{});
 if(bayIndex<0||!demonstrate||(j>=159&&(!matched||carContacts))){finish(false);return;}
 if(j==(shot==2?93:159)){highView=false;hide=true;camera(0);}
 int16 samples[1000];streetSound(samples,1000,car.speed<-.1?-.24:0.,driverBrake);
 pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
 if(j==191){shot++;stage=0;}
}
