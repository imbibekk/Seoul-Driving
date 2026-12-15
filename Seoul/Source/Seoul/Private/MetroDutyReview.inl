int dutyOption=0,dutyPhoto=0;
double dutyStall=0.;
void dutyPilot(){
 pedals={};pedals.gas=true;
 if(duty.state==SeoulDuty::Exchange&&duty.doorTime>4.)dutyDoor();
 else if(duty.state==SeoulDuty::Approach&&duty.aligned(dutyTarget())&&FMath::Abs(dutyLeft())<.34)dutyDoor();
}
#include "MetroDutyFilm.inl"
void dutyCheck(double dt){
 if(dutyFilm){dutyRecord(dt);return;}
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 bool audit=FParse::Param(FCommandLine::Get(),TEXT("DutyAudit"));
 bool scanning=FParse::Param(FCommandLine::Get(),TEXT("DutyScan"));
 static constexpr int variants[25][22]={
 #include "DutyVariants.inl"
 };
 int32 mask=0;
 if(scanning&&FParse::Value(FCommandLine::Get(),TEXT("DutyMask="),mask)&&mask>0)
  while(shot<25&&!(mask&(1<<shot)))++shot;
 auto fail=[&](const TCHAR* why){
  UE_LOG(LogTemp,Error,TEXT("DUTY_FAIL %d leg %d %s %.1fm lateral %.3f align %.4f speed %.3f blocked %.1f code %d s %.2f"),shot,service,why,dutyLeft(),duty.lateral,duty.angle,duty.speed,dutyBlockedTime,dutyCode,duty.s);
  UE_LOG(LogTemp,Display,TEXT("DUTY_REASON %d %d %d"),shot,dutyOption,dutyObstacle);
  if(scanning&&shot<25&&dutyOption<11&&variants[shot][11+dutyOption]!=0){++dutyOption;stage=0;return;}
  if(audit){shot++;dutyOption=0;stage=0;return;}
  stage=9;FPlatformMisc::RequestExit(false);
 };
 if(shot>=25){
  if(curbFrames<25&&!audit){fail(TEXT("camera"));return;}
  UE_LOG(LogTemp,Display,TEXT("DUTY_CAM %d"),curbFrames);
  UE_LOG(LogTemp,Display,TEXT("DUTY_OK %d %s"),dutySession,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 if(!stage){
  if(!startDuty(scanning?variants[shot][10+dutyOption]:dutyList[shot])||duty.goal!=3){fail(TEXT("init"));return;}
  dutyStall=0;dutyPhoto=0;clock=0;stage=1;illuminate(shot%5==2?2:shot%5==1?1:0);return;
 }
 if(stage==2){
  clock+=FMath::Min(dt,.067);if(clock<(shot==0&&dutyPhoto==0?1.32:.27))return;
  const TCHAR* namesByView[]={TEXT("Board"),TEXT("Drive"),TEXT("Cab"),TEXT("Stop"),TEXT("Result")};
  shutter(review/FString::Printf(TEXT("%s_%02d.png"),namesByView[dutyPhoto],shot));clock=0;dutyPhoto++;stage=1;return;
 }
 if(duty.state==SeoulDuty::Complete){dutyOption=0;shot++;stage=0;return;}
 for(int n=0;n<57;n++){
  dutyPilot();constexpr double t=1./24.;
  int prev=duty.stops;P old=busP;
  bustle(t);stream(here());cycleStands(here());updateIn-=t;if(updateIn<=0)locate();
  if(duty.opening()>.01&&duty.speed!=0.){fail(TEXT("interlock"));return;}
  if(duty.stops!=prev)UE_LOG(LogTemp,Display,TEXT("DUTY_CALL %d %d %.3f %.3f %.1f"),shot,duty.stops,busP.X,busP.Y,duty.elapsed);
  dutyStall=duty.state==SeoulDuty::Approach&&(old-busP).Size()<.001?dutyStall+t:0.;
  if(dutyBlockedTime>8.||dutyStall>43.||duty.elapsed>235.||dutyLeft()< -1.6){fail(TEXT("obstruction"));return;}
  fastDuty=(n%6)!=0;footfall(t);fastDuty=false;
  if(n%6==0)dutyRender(t);
  if(duty.state==SeoulDuty::Complete){
   UE_LOG(LogTemp,Display,TEXT("DUTY_DONE %d %d %d %.3f %.2f %.4f %.3f %.3f %.3f %d"),shot,dutyStart,service,duty.odometer,duty.elapsed,duty.worst,duty.doorError,duty.peak,dutyRest,duty.score());
   if(duty.stops!=3||duty.peak<4.||duty.worst>1.55||duty.doorError>2.4){fail(TEXT("quality"));return;}
   if(audit){shot++;dutyOption=0;stage=0;return;}
  }
  if(audit&&((shot!=0&&shot!=15)||dutyPhoto>2))continue;
  bool atStop=duty.state==SeoulDuty::Exchange;
  if((dutyPhoto==0&&atStop&&duty.doorTime>1.68)||
     (dutyPhoto==1&&duty.stops==1&&duty.s>lines[service].a+45.)||
     (dutyPhoto==2&&duty.stops==1&&dutyLeft()<97.)||
     (dutyPhoto==3&&atStop&&duty.stops==1&&duty.doorTime>1.97)||
     (dutyPhoto==4&&duty.state==SeoulDuty::Complete)){
   constexpr int cameras[]={2,0,1,4,0};dutyView=cameras[dutyPhoto];
   dutyRender(0);camera(0);
   if(dutyPhoto==3){
    if(!rider.mesh->IsVisible()||!relayPassenger.mesh->IsVisible()||(rider.p-relayPassenger.p).Size()<3.4){fail(TEXT("passengers"));return;}
    UE_LOG(LogTemp,Display,TEXT("DUTY_EXCHANGE %d %.4f"),shot,(rider.p-relayPassenger.p).Size());
   }
   stage=2;return;
  }
 }
}
