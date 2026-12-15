int hanTest=0;
void inspectHan(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("HAN_FAIL %s id %d shot %d at %.5f %.5f chain %.3f"),why,hanTest,shot,car.x,car.y,riverKm);stage=9;FPlatformMisc::RequestExit(false);};
 clock+=dt;
 if(!stage){
  riverBoard=true;if(clock<1.64)return;
  FScreenshotRequest::RequestScreenshot(review/TEXT("Han.png"),false,false);stage=1;return;
 }
 if(stage==1){
  if(hanTest==15){
   reachIndex=0;courseWay=1;if(!castOff()){fail(TEXT("west"));return;}
   cruise=true;stage=5;clock=0;return;
  }
  reachIndex=(hanTest+5)%15;courseWay=reachIndex%2?1:-1;
  illuminate((hanTest+1)%3);
  if(!castOff()||!onBoat){fail(TEXT("launch"));return;}
  for(int j=0;j<40;j++)boatTick(.025,1.,j<20?.12:-.12);
  if(helm.v<4.||helm.odometer<1.9||!channelGap(here())){fail(TEXT("manual"));return;}
  P p=atHan(riverKm);car.x=p.X;car.y=p.Y;cruise=true;shot=0;stage=2;clock=0.;
 }
 if(stage==2){
  for(int j=0;j<80;j++)boatTick(.05,0.,0.);
  if(!cruise||!channelGap(here())){fail(TEXT("course"));return;}
  boatView=shot?1+(hanTest+shot-1)%4:0;hide=shot>0;boatCamera(.05);clock=0.;stage=3;
 }
 if(stage==3){
  if(clock<(shot?.42:1.03))return;
  FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Han_%02d_%d.png"),reachIndex,shot),false,false);
  stage=4;return;
 }
 if(stage==4){
  if(++shot<3){stage=2;return;}
  P p=here();dock();
  if(onBoat||!free(here(),.75,true)){fail(TEXT("return"));return;}
  UE_LOG(LogTemp,Display,TEXT("HAN_LAUNCH %d way %d road %.1f"),activeReach,activeWay,(p-here()).Size());
  hanTest++;stage=1;return;
 }
 if(stage==5){
  for(int j=0;j<62&&cruise;j++)boatTick(.1,0.,0.);
  if(!stream(here())||!channelGap(here())||!within(here())){fail(TEXT("stream"));return;}
  boatCamera(.05);
  if(cruise)return;
  if(helm.impact>0||helm.odometer<38040.||riverKm<38054.){fail(TEXT("passage"));return;}
  UE_LOG(LogTemp,Display,TEXT("HAN_PASSAGE metres %.2f time %.2f"),helm.odometer,helm.t);
  dock();if(onBoat||!free(here(),.75,true)){fail(TEXT("dock"));return;}
  UE_LOG(LogTemp,Display,TEXT("HAN_OK 15 %s"),*review);stage=9;FPlatformMisc::RequestExit(false);
 }
}
void recordHan(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 constexpr double delta=1./24.;
 struct RiverCut{int id,way,view,light,frames;double mark;};
 const RiverCut cuts[]={{11,1,0,1,112,30375.},{11,1,2,1,87,30445.},{11,1,1,1,103,30658.},{5,1,3,1,102,14435.},{5,1,4,1,90,14223.},{8,-1,0,0,98,23521.},{6,-1,2,0,82,16764.},{10,-1,0,2,90,27532.},{9,1,1,2,103,26657.},{5,1,0,1,112,14127.}};
 constexpr int num=sizeof(cuts)/sizeof(cuts[0]);
 if(hanTest>=num){
  if(FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
   UE_LOG(LogTemp,Display,TEXT("HAN_FILM_OK frames %d %s"),frame,*review);
  }
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 auto& cut=cuts[hanTest];
 if(!stage){
  reachIndex=cut.id;courseWay=cut.way;illuminate(cut.light);
  if(!castOff()){stage=9;FPlatformMisc::RequestExit(false);return;}
  riverKm=cut.mark-cut.way*48.;P p=atHan(riverKm);car.x=p.X;car.y=p.Y;
  helm.yaw=courseYaw(riverKm,activeWay);boatView=cut.view;helm.v=13.;cruise=true;
  for(int i=0;i<89;i++)boatTick(delta,0.,0.);
  hide=true;stream(here(),true);boatCamera(.05);clock=0;stage=1;return;
 }
 if(stage==1){clock+=dt;if(clock<1.27)return;stage=2;}
 boatTick(delta,0.,0.);boatCamera(delta);
 if(!cruise){UE_LOG(LogTemp,Error,TEXT("HAN_FILM_FAIL %d"),hanTest);stage=9;FPlatformMisc::RequestExit(false);return;}
 int16 samples[1000];streetSound(samples,1000,0.,false);
 pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Street_%04d.png"),++frame),false,false);
 if(++shot==cut.frames){UE_LOG(LogTemp,Display,TEXT("HAN_CUT %d %d"),hanTest,frame);hanTest++;shot=0;stage=0;}
}
