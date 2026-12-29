int hallProbe=-1,hallTestSites=0,hallFailures=0,hallMeasured=0,hallWithService=0;
// Exercise ordinary Unreal key events on this instance's controller only.
// No window focus changes, OS input simulation, or player saves.
bool hallKeyboard=false;
int keyFrame=0,keyHold=0,firstRoom=-1;
bool keyWalk(APlayerController* pc){
 if(!pc)return false;
 auto key=[pc](FKey k,bool press){
  pc->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),k,press?IE_Pressed:IE_Released,
   press?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto reject=[&](const TCHAR* actionName){
  UE_LOG(LogTemp,Error,TEXT("HALL_INPUT_FAIL %s frame=%d city=%d index=%d p=%.2f visits=%d walking=%d"),
   actionName,keyFrame,int(transitMap),hallIndex,hallPoint.X,passport.serial,int(car.walking));
  FPlatformMisc::RequestExit(false);return true;
 };
 bool shift=keyFrame==7||keyFrame==8||keyFrame==29||keyFrame==30||keyFrame==39||keyFrame==40;
 bool down=keyFrame%2!=0;
 if(shift)key(EKeys::LeftShift,down);
 switch(keyFrame){
  case 7:case 8:case 21:case 22:case 39:case 40:key(EKeys::M,down);break;
  case 11:
   if(!transitMap)return reject(TEXT("map"));
   firstRoom=arriveStation;
   key(EKeys::I,true);break;
  case 12:key(EKeys::I,false);break;
  case 15:
   if(transitMap||hallIndex<0||hallIndex!=firstRoom||hallVisits!=1)return reject(TEXT("enter"));
   key(EKeys::W,true);break;
  case 16:
   if(hallPoint.X<3.12){
    if(++keyHold>1800)return reject(TEXT("walk"));
    return false;
   }
   key(EKeys::W,false);break;
  case 25:
   if(hallIndex>=0||!transitMap||originStation!=firstRoom)return reject(TEXT("origin"));
   key(EKeys::Escape,true);break;
  case 26:case 36:case 48:key(EKeys::Escape,false);break;
  case 29:
   if(transitMap||!car.walking||nearestHall(here())<0)return reject(TEXT("street"));
   key(EKeys::E,true);break;
  case 30:key(EKeys::E,false);break;
  case 35:
   if(hallIndex<0||passport.serial!=2)return reject(TEXT("walk-in"));
   firstRoom=hallIndex;key(EKeys::Escape,true);break;
  case 43:
   if(!transitMap||hallIndex>=0)return reject(TEXT("reopen"));
   passport=SeoulHall::Passport{};
   if(!loadPassport()||recentHall()!=firstRoom)return reject(TEXT("last"));
   key(EKeys::R,true);break;
  case 44:key(EKeys::R,false);break;
  case 47:
   if(hallIndex!=firstRoom||passport.serial!=3||hallVisits<2)return reject(TEXT("return"));
   key(EKeys::Escape,true);break;
  case 51:
   if(hallIndex>=0||!car.walking||!free(here(),.24)||transitMap)return reject(TEXT("release"));
   UE_LOG(LogTemp,Display,TEXT("HALL_INPUT_OK frames=%d visits=%d last=%d"),keyFrame+keyHold,passport.serial,firstRoom);
   FPlatformMisc::RequestExit(false);return true;
 }
 ++keyFrame;return false;
}
void hallCheck(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto issue=[&](const TCHAR* reason){
  ++hallFailures;
  UE_LOG(LogTemp,Error,TEXT("HALL_FAIL trial=%d id=%d %s"),shot,hallIndex,reason);
 };
 if(!stage){
  if((hallAll&&shot>=platforms.Num())||(!hallAll&&shot>=(hallProbe>=0?1:25))){
   int expected=hallProbe>=0?1:25;
   if(hallAll){expected=0;for(auto& p:platforms)expected+=int(p.town>=0);}
   if(hallTestSites!=expected||passport.size!=expected||passport.serial!=expected)issue(TEXT("coverage"));
   UE_LOG(LogTemp,Display,TEXT("HALL_RESULT visited=%d expected=%d measured=%d services=%d failed=%d"),
    hallTestSites,expected,hallMeasured,hallWithService,hallFailures);
   if(!hallFailures){UE_LOG(LogTemp,Display,TEXT("HALL_OK"));}
   stage=9;FPlatformMisc::RequestExit(false);return;
  }
  int idx=hallAll?shot:-1;
  if(hallAll&&platforms[idx].town<0){++shot;return;}
  if(!hallAll){
   int best=-1;
   for(int i=0;i<platforms.Num();i++){
    const auto& site=platforms[i];
    if(site.town!=(hallProbe<0?shot:hallProbe))continue;
    int rank=site.doors.Num()+(site.code>0?25:0);
    if(rank>best){idx=i;best=rank;}
   }
  }
  replayMinute=3056*60;
  if(idx<0||!visitHall(idx)){issue(TEXT("entrance"));++shot;return;}
  ++hallTestSites;
  hallMeasured+=int(hallOn>=0);hallWithService+=int(hallNext>=0);
  const auto& site=platforms[idx];
  if(!hallMesh||hallLights.Num()!=8||hallDoor<0||!hallSaved||hallVisits!=1||
     !site.doors.IsValidIndex(hallDoor)||site.doors[hallDoor]!=hallOrigin||
     !SeoulHall::free(hallPoint.X,hallPoint.Y)||hallCrowd.Num()!=SeoulHall::passengers(hallOn,hallOff))issue(TEXT("setup"));
  if(hallNext>=0){
   bool served=false;
   for(int edge:site.next)served|=cityLegs[edge].b==hallNext&&cityLegs[edge].source!=0;
   if(!served||hallTrain<(hallMinute%1440)*60)issue(TEXT("schedule"));
  }
  UE_LOG(LogTemp,Display,TEXT("HALL_SITE id=%d district=%d line=%d door=%d gap=%.3f service=%d at=%d board=%d alight=%d riders=%d visits=%d"),
   idx,site.town,site.line,hallDoor,(here()-hallOrigin).Size(),hallNext,hallTrain,hallOn,hallOff,hallCrowd.Num(),hallVisits);
  stage=1;clock=0.;
  return;
 }
 if(hallPhotos){
  clock+=FMath::Min(dt,.09);hallPeople(FMath::Min(dt,.09));hallCamera();
  if(clock<.52)return;
 }
 auto takeHall=[&](const TCHAR* label){
  if(hallPhotos)shutter(review/FString::Printf(TEXT("Hall-%02d-%s.png"),platforms[hallIndex].town,label));
  clock=0.;++stage;
 };
 if(stage==1){takeHall(TEXT("Entry"));return;}
 if(stage==2){
  for(int j=0;j<76;j++)moveHall(1./18.,1.,0.);
  if(hallPoint.X<9.3)issue(TEXT("approach"));
  takeHall(TEXT("Gate"));return;
 }
 if(stage==3){
  for(int j=0;j<89;j++)moveHall(1./18.,1.,0.);
  if(hallPoint.X<18.49||hallPoint.X>18.72)issue(TEXT("crossing"));
  for(const auto& local:hallCrowd)if(!SeoulHall::free(local.a.X,local.a.Y,.24))issue(TEXT("commuter"));
  takeHall(TEXT("Board"));return;
 }
 if(stage==4){
  for(int j=0;j<50;++j)moveHall(1./18.,1.,0.);
  if(hallPoint.X<23.50||hallPoint.X>=SeoulHall::end-1.28)issue(TEXT("desk"));
  advanceBoard(120.);
  if(hallMinute%1440!=482||(hallTrain>=0&&hallTrain<(hallMinute%1440)*60+hallSecond))issue(TEXT("clock"));
  hallSnapshot(525599);advanceBoard(75.);
  if(hallMinute!=0||hallSecond<14)issue(TEXT("midnight"));
  for(int j=0;j<246;j++)moveHall(1./18.,-1.,0.);
  if(hallPoint.X>2.||!SeoulHall::free(hallPoint.X,hallPoint.Y))issue(TEXT("return"));
  int before=hallIndex;
  leaveHall();
  passport=SeoulHall::Passport{};
  if(!loadPassport()||recentHall()!=before||passport.serial!=hallTestSites||
     hallIndex!=-1||hallMesh||!hallCrowd.IsEmpty()||!hallLights.IsEmpty()||
     !car.walking||!free(here(),.24))issue(TEXT("restore"));
  stage=0;++shot;
 }
}
