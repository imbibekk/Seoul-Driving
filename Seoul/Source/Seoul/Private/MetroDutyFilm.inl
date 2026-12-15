// Six real-time excerpts from one complete shift. The pilot sends the same
// controls as a player. It presses E to operate each pair of doors.
void dutyRecord(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){
  UE_LOG(LogTemp,Error,TEXT("DUTY_FILM_FAIL %s %d service %d remaining %.2f obstacle %d"),why,frame,service,dutyLeft(),dutyObstacle);
  stage=9;FPlatformMisc::RequestExit(false);
 };
 if(stage==0){
  if(!startDuty(dutyList[1])){fail(TEXT("start"));return;}
  illuminate(0);clock=0.;stage=1;return;
 }
 if(stage==1){clock+=FMath::Min(dt,.1);if(clock<1.)return;stage=2;}
 constexpr double t=1./24.;
 for(int n=0;n<8;n++){
  if(duty.elapsed>201.||dutyBlockedTime>10.){fail(TEXT("traffic"));return;}
  if(frame==864){
   if(duty.state!=SeoulDuty::Complete||curbFrames<20||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){fail(TEXT("finish"));return;}
   UE_LOG(LogTemp,Display,TEXT("DUTY_FILM_OK %d %d %.3f %d %s"),service,frame,duty.odometer,curbFrames,*review);
   stage=9;FPlatformMisc::RequestExit(false);return;
  }
  int clip=frame/144;bool rolling=frame%144!=0;
  if(!rolling)switch(clip){
   case 0:rolling=dutyLeft()<1.4;break;
   case 1:rolling=duty.stops==1&&duty.s>lines[service].a+15.;break;
   case 2:rolling=duty.stops==1&&dutyLeft()<151.;break;
   case 3:rolling=duty.stops==1&&dutyLeft()<.43;break;
   case 4:rolling=duty.stops==2&&duty.s>lines[service].a+40.;break;
   case 5:rolling=duty.stops==2&&dutyLeft()<.08;break;
  }
  constexpr int lensChoices[]={2,0,1,3,0,2};
  if(rolling&&frame%144==0){
   UE_LOG(LogTemp,Display,TEXT("DUTY_CLIP %d %d %.3f %.3f"),clip,frame,duty.elapsed,duty.odometer);
  }
  dutyView=rolling?lensChoices[clip]:0;
  hide=clip==0||clip==3||clip==4||(clip==5&&duty.state!=SeoulDuty::Complete);
  dutyPilot();dutyTick(t);
  if(!rolling)continue;
  int16 samples[1000];streetSound(samples,1000,0.,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));return;
 }
}
