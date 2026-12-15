 bool testPassage(){
  if(replaced<4)return false;
  bool deck=false;
  auto walk=[&](P goal){
   P offset=goal-here();car.heading=atan2(offset.Y,offset.X);
   Hongdae::Input key;key.drive=1;
   for(int stepIndex=0;stepIndex<640;stepIndex++){
    if((here()-goal).Size()<.045)return true;
    drive(1./30.,key);
    if(car.speed<.1){
     UE_LOG(LogTemp,Error,TEXT("COURT_BLOCK %.3f %.3f target %.3f %.3f"),car.x,car.y,goal.X,goal.Y);
     return false;
    }
   }
   return false;
  };
  if(free(lobby(SejongWalk::bay*2.5,4.5),.24)||free(lobby(SejongWalk::bay*1.5,6.65),.24)||
     free(lobby(22.,11.4),.24)||free(P(45.68,391.7),.24))return false;
  for(int n=0;n<2;n++){
   if(!visitCourt(0))return false;
   double u=SejongWalk::centre(n);
   if(!walk(lobby(u,-18.5))||!walk(lobby(u,-1.5)))return false;
   for(int side=0;side<2;side++){
    if(entryDoor()!=n)return false;
    useDoor();
    if(passage.slot!=n)return false;
    int steps=0;
    while(passage.slot>=0&&steps++<250)throughDoor(1./30.);
    auto q=SejongWalk::local(car.x,car.y);
    if(passage.slot>=0||!free(here(),.24)||std::abs(q.d-(side?-1.18:4.12))>.01)return false;
    UE_LOG(LogTemp,Display,TEXT("COURT_DOOR %d side %d steps %d depth %.2f"),n,side,steps,q.d);
    if(!side){
     if(!walk(lobby(u+2.,4.12))||!walk(lobby(u+2.,9.2))||!walk(lobby(u+2.,4.12))||!walk(lobby(u,4.12)))return false;
    }else if(!walk(lobby(u,-10.)))return false;
   }
  }
  if(!visitCourt(2)||!walk(P(-17.15,-192.)))return false;
  double z=surface(here(),deck);
  UE_LOG(LogTemp,Display,TEXT("COURT_TERRACE z %.3f"),z);
  return z>.88&&z<.94&&!free(here(),.92);
 }
 void inspectCorner(double dt){
  if(stage==9)return;
  auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("COURT_FAIL %s %d replaced %d"),why,shot,replaced);stage=9;FPlatformMisc::RequestExit(false);};
  if(shot==0&&stage==0&&!originalCorner&&!testPassage()){fail(TEXT("path"));return;}
  struct Scene {int place;P eye;double yaw,pitch;};
  Scene shots[]={
   {1,P(32.,404.5),-.74,.15},
   {0,lobby(2.5*SejongWalk::bay,-23.1),-.00634264,.336},
   {2,P(-18.34,-159.8),-1.532,.21},
   {1,P(33.,398.9),-.52,.16},
   {0,lobby(3.5*SejongWalk::bay,-3.8),-.32,.23},
   {0,lobby(1.5*SejongWalk::bay+2.35,5.03),.662,.125},
   {0,lobby(3.5*SejongWalk::bay+2.,8.7),-2.73,.17},
   {2,P(-9.,-183.),-1.80,.27}
  };
  int total=originalCorner?3:UE_ARRAY_COUNT(shots);
  if(shot>=total*3){UE_LOG(LogTemp,Display,TEXT("COURT_OK frames %d base %d %s"),shot,int(originalCorner),*review);stage=9;FPlatformMisc::RequestExit(false);return;}
  auto s=shots[shot/3];int mode=shot%3;
  FString file=review/FString::Printf(TEXT("Court_%02d_%d.png"),shot/3,mode);
  clock+=dt;
  if(stage==0){
   if(!mode){
    if(!visitCourt(s.place)){fail(TEXT("start"));return;}
    car.x=s.eye.X;car.y=s.eye.Y;car.heading=s.yaw;tilt=s.pitch;
    bool deck=false;lastZ=surface(here(),deck,true);
    if(!free(here(),.24)){fail(TEXT("view"));return;}
    bustle(.02);footfall(.02);
   }
   illuminate(mode);hide=true;camera(0);
   stage=1;clock=0;ticks=0;
  }else if(stage==1&&++ticks>16&&clock>1.06){
   UE_LOG(LogTemp,Display,TEXT("COURT_SHOT %d %d x %.2f y %.2f"),shot/3,mode,car.x,car.y);
   FScreenshotRequest::RequestScreenshot(file,false,false);stage=2;clock=0;
  }else if(stage==2&&!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>2048){
   shot++;stage=0;clock=0;
  }else if(clock>35.){fail(TEXT("timeout"));}
 }
 bool courtFilm=false;
 void recordCourt(double dt){
  if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
  constexpr double delta=1./24.;
  auto finish=[&](bool ok){
   if(ok&&FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
    UE_LOG(LogTemp,Display,TEXT("COURT_FILM_OK frames %d %s"),frame,*review);
   }else {UE_LOG(LogTemp,Error,TEXT("COURT_FILM_FAIL %d"),frame);}
   stage=9;FPlatformMisc::RequestExit(false);
  };
  if(frame>=672){finish(true);return;}
  int segment=frame<96?0:frame<528?1:2;
  int index=segment==0?frame:frame-(segment==1?96:528);
  if(!index&&stage==0){
   if(!visitCourt(segment==0?1:segment==1?0:2)){finish(false);return;}
   hide=true;illuminate(segment==2?2:1);bustle(0.);footfall(0.);camera(0.);
   stage=1;clock=0;return;
  }
  if(stage==1){clock+=dt;if(clock<1.2)return;stage=2;}
  Hongdae::Input key;
  double t=index*delta;
  if(segment==0){
   key.drive=.56;orbit=-.12+.25*SejongWalk::ease(t*.25);
   tilt=.15+.09*SejongWalk::ease(t*.25);
  }else if(segment==1){
   if(index<209){
    key.drive=1.;tilt=.29*(1.-SejongWalk::ease(t/8.65));
    orbit=.226*(1.-SejongWalk::ease(t/6.55));
   }else if(index==209){
    if(entryDoor()!=0){finish(false);return;}
    useDoor();
   }else if(index>328){
    double k=SejongWalk::ease((index-329.)/78.);
    key.turn=FMath::Clamp((k*.968-.0063426-car.heading)/(delta*2.45),-1.,1.);
    key.drive=.58*SejongWalk::ease((index-350.)/26.)*(1.-SejongWalk::ease((index-404.)/22.));
    tilt=.12*k;
   }
  }else{
   key.drive=1.;tilt=.155+.07*SejongWalk::ease(t/6.);
  }
  if(passage.slot>=0)throughDoor(delta);else drive(delta,key);
  if(segment==1&&index==431){
   auto a=SejongWalk::local(car.x,car.y);
   UE_LOG(LogTemp,Display,TEXT("COURT_FILM_INSIDE %.2f %.2f"),a.u,a.d);
   if(a.d<4.||!free(here(),.24)){finish(false);return;}
  }
  if(frame==671&&lastZ<.88){finish(false);return;}
  bustle(delta);footfall(delta);camera(delta);
  int16 samples[1000];streetSound(samples,1000,key.drive,false);
  pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  frame++;stage=0;
  FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Street_%04d.png"),frame),false,false);
 }
