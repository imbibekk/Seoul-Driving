// Road-level tracking shots use the actual moving hubs and sprung chassis.
bool motorFilm=false,motorReview=false;
void changeLens(){
 tracking=(tracking+1)%4;first=cabRequested=aerial=false;orbit=tilt=0;
 const TCHAR* views[]={TEXT("Chase"),TEXT("Front quarter"),TEXT("Wheel"),TEXT("Rear quarter")};
 flash(FString::Printf(TEXT("%s    Shift + C   Next view"),views[tracking]));
}
float roadEV=0;
void motorLens(double degrees=0,double lift=0.){
 owner->Eye->PostProcessSettings.AutoExposureBias=roadEV+(mood==2?-.29f:tracking==2?1.58f:1.06f);
 V base=owner->CarBody->GetComponentLocation()*.01;
 FQuat orientation=FRotator(0.,FMath::RadiansToDegrees(car.heading),0.).Quaternion();
 bool truck=personal.design==3;
 V eye,target;
 if(tracking==2){
  target=personal.wheels[0]->GetComponentLocation()*.01;
  eye=target+orientation.RotateVector(V(.61+degrees*.012,-1.61,.21+lift));
  target+=orientation.RotateVector(V(-.13,0,.09));
 }else{
  double a=FMath::DegreesToRadians((tracking==1?-44.:-143.)+degrees);
  double range=truck?6.95:personal.design==2?5.42:6.15;
  eye=base+orientation.RotateVector(V(range*cos(a),range*sin(a),(truck?1.45:1.1)+lift));
  target=base+V(0.,0.,truck?1.18:.79);
 }
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());
 owner->Eye->SetFieldOfView(tracking==2?52.f:56.f);
}
void motorTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("MOTOR_FAIL %d %d %s"),shot,stage,why);stage=9;FPlatformMisc::RequestExit(false);};
 if(shot==6){
  if(motorFilm&&(frame!=864||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("audio"));return;}
  UE_LOG(LogTemp,Display,TEXT("MOTOR_OK 6 %d %s"),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 if(stage==0){
  const int destinations[]={25,30,29,25,30,29};
  const int colours[]={0,6,5,4,1,2};
  int stop=destinations[shot];
  if(!jump(stops[stop].point,stop)||!selectCar(shot,colours[shot])){fail(TEXT("spawn"));return;}
  illuminate(shot==1||shot==4?1:shot==5?2:0);hide=true;first=aerial=false;tracking=1;
  bustle(0);footfall(0);camera(0);clock=0;stage=1;
  int hubs=0;
  for(auto& m:traffic)for(auto* part:m.rig.wheels)if(part&&part->IsRegistered()&&part->GetStaticMesh())hubs++;
  if(hubs!=144){fail(TEXT("traffic"));return;}
  for(auto* part:personal.wheels)if(!part->IsVisible()||part->GetStaticMesh()!=owner->FleetAssets[13+shot]){fail(TEXT("wheel"));return;}
  return;
 }
 clock+=dt;if(stage==1&&clock<1.1)return;
 constexpr double tick=1./24.;
 if(motorFilm){
  stage=2;int j=frame%144;
  Hongdae::Input input;
  if(j==0)blinker.toggle(-1);
  if(j<28)input.turn=-.74;
  if(j>=33&&j<106)input.drive=.69;
  if(j>=106){input.brake=true;if(j==106)blinker.toggle(2);}
  tracking=j<37?1:j<79?2:3;
  drive(tick,input);bustle(tick);footfall(tick);camera(tick);
  if(tracking==1)motorLens(13.-j*.89,.55-.014*j);
  if(tracking==2)motorLens(10.-(j-37)*.52);
  if(tracking==3)motorLens(19.-(j-79)*.55,.18+.011*(j-79));
  int16 samples[1000];streetSound(samples,1000,input.drive,input.brake);
  pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(j==143){stage=0;shot++;}return;
 }
 auto snap=[&](const TCHAR* label){shutter(review/FString::Printf(TEXT("%s_%02d.png"),label,shot));clock=0;stage++;};
 if(stage==1){
  blinker.toggle(-1);
  for(int i=0;i<8;i++)drive(tick,{0,-1,true});
  camera(0);
  if(personal.motion.steering[0]>=personal.motion.steering[1]||!blinker.armed||personal.flashing!=-1||personal.lamps[0]->GetMaterial(0)!=owner->Blinker){fail(TEXT("left"));return;}
  snap(TEXT("Body"));return;
 }
 if(clock<.28)return;
 if(stage==2){tracking=2;camera(0);snap(TEXT("Rim"));return;}
 if(stage==3){
  for(int i=0;i<18;i++){drive(tick,{1,0,false});bustle(tick);}
  tracking=1;camera(0);motorLens(-26.,-.3);
  if(blinker.mode||personal.flashing||!selectCarBlocked()||car.speed<=.1||personal.motion.phase[0]==0){fail(TEXT("drive"));return;}
  snap(TEXT("Roll"));return;
 }
 if(stage==4){
  for(int i=0;i<7;i++)drive(tick,{0,0,true});
  if(personal.motion.pitch>=0){fail(TEXT("braking"));return;}
  illuminate(2);tracking=3;blinker.toggle(2);camera(0);stage=5;clock=0;return;
 }
 if(stage==5){snap(TEXT("Rear"));return;}
 for(int i=0;i<10;i++)drive(tick,{0,0,true});
 double phase=personal.motion.phase[2];drive(tick,{-1,0,false});camera(0);
 double reverse=std::remainder(personal.motion.phase[2]-phase,2.*PI);
 if(reverse<=0||blinker.mode!=2||personal.flashing){fail(TEXT("reverse"));return;}
 double gap=0;
 for(auto* part:personal.wheels){
  V centre=part->GetComponentLocation()*.01;bool deck=false;
  double height=surface(P(centre.X,centre.Y),deck);
  gap=FMath::Max(gap,FMath::Abs(centre.Z-height-SeoulMotor::hub[shot].radius));
 }
 UE_LOG(LogTemp,Display,TEXT("MOTOR_RIG %d reverse %.6f contact %.6f traffic %.1f"),shot,reverse,gap,trafficMetres);
 if(gap>.055||trafficMetres<=0.){fail(TEXT("road contacts"));return;}
 shot++;stage=0;
}
bool selectCarBlocked(){return !selectCar((personal.design+1)%6,chosenPaint);}
