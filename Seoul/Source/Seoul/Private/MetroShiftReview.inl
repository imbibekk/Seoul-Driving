int batchAt=0,passedOrders=0;
bool inTraffic=false;
void reviewShift(double dt){
 if(stage==9)return;
 if(parade){
  if(batchAt>=offers.Num()){
   if(passedOrders!=NightShift::count){UE_LOG(LogTemp,Error,TEXT("SHIFT_INCOMPLETE %d"),passedOrders);}else{UE_LOG(LogTemp,Display,TEXT("SHIFT_AUDIT_OK %d traffic %d"),batchAt,int(inTraffic));}stage=9;FPlatformMisc::RequestExit(false);return;
  }
  int i=batchAt++;bool ok=beginJob(i);
  auto& route=offers[i];
  int missing=0;
  for(auto& target:route.venue){
   bool found=false;
   for(auto& it:tiles)for(auto& s:it.Value.signs)
    if(s.level==1&&(s.p-target.p).Size()<.05&&s.ids==target.ids)found=true;
   if(!found)missing++;
  }
  if(ok){useJob();for(int n=0;n<9;n++)tickOrder(.14);}
  double time=0;int held=0;int badSignals=0;
  if(inTraffic){signalClock=0;bustle(.1);}
  while(ok&&job.step==Duty::Moving&&time<route.par()+82.){
   double old=walked;
   assistStep(.124,true);time+=.124;
   if(waiting)held++;
   if(inTraffic){
    for(auto& call:route.calls)if(old<=call.start+.035&&walked>call.start+.035&&!crossReady(call))badSignals++;
    bustle(.124);
   }
   if(walked-old<.001&&!waiting&&time>4.)break;
   if(walked>route.path.length()-.21)break;
  }
  double gap=counterGap();
  if(ok&&job.step==Duty::Moving){job.clock=time;useJob();for(int n=0;n<9;n++)tickOrder(.14);}
  if(!ok||missing||badSignals||job.step!=Duty::Done||walked<route.path.length()-.31){
   UE_LOG(LogTemp,Display,TEXT("SHIFT_BLOCK %d missing %d dist %.3f of %.2f gap %.2f pos %.2f %.2f"),i,missing,walked,route.path.length(),gap,car.x,car.y);
     if(waiting)for(auto& call:route.calls)for(auto& j:junctions)if(j.lane&&(j.lane->p-call.site).SizeSquared()<.25){
    UE_LOG(LogTemp,Display,TEXT("SHIFT_WAIT %d stripe %.2f phase %d vacant %d"),i,call.start,int(j.phase.phase),int(unoccupied(*j.lane)));
   }
  }else{passedOrders++;UE_LOG(LogTemp,Display,TEXT("SHIFT_PATH %d %.2f time %.2f wait %d"),i,walked,time,held);}
  return;
 }
 if(shiftFilm){filmShift(dt);return;}
 auto fail=[&](const TCHAR* error){
  UE_LOG(LogTemp,Error,TEXT("SHIFT_FAIL %s job %d shot %d at %.2f clock %.2f gap %.2f"),error,job.id,shot,walked,job.clock,counterGap());stage=9;FPlatformMisc::RequestExit(false);
 };
 int ids[]={36,46,18,45};
 if(batchAt>=4){
  if(book.finished()!=4){fail(TEXT("record"));return;}
  UE_LOG(LogTemp,Display,TEXT("SHIFT_OK %s"),*review);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int id=ids[batchAt];auto& order=offers[id];
 if(stage==0){
  if(!beginJob(id)){fail(TEXT("start"));return;}
  illuminate(batchAt==0?1:batchAt==1?2:batchAt==2?0:1);signalClock=0;shot=0;
  clock=0;stage=1;openBoard();return;
 }
 auto filename=[&](){return review/FString::Printf(TEXT("Shift_%02d_%d.png"),id,shot);};
 clock+=dt;
 if(stage==2){
  if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*filename())>2048){
   if(++shot==9){
    if(!job.fastest||job.step!=Duty::Done||!parcel->IsVisible()){fail(TEXT("finish"));return;}
    UE_LOG(LogTemp,Display,TEXT("SHIFT_DELIVERED %d time %.2f distance %.2f waiting %.2f"),id,job.clock,walked,waited);
    batchAt++;stage=0;
   }else{
    stage=1;
    if(shot==1){dispatch=false;waited=0;seenBody=false;}
    if(shot==2||shot==8)useJob();
   }
   clock=0;
  }else if(clock>23.)fail(TEXT("capture"));
  return;
 }
 if(stage==3){
  if(clock<.39)return;
  stage=2;clock=0;FScreenshotRequest::RequestScreenshot(filename(),false,false);return;
 }
 if(shot==0&&clock<1.1)return;
 for(int j=0;j<10;j++){
  constexpr double delta=1./24.;
  if(shot>=2&&job.step==Duty::Moving&&shot<8){
   assistStep(delta,shot>=4);
   if(waiting)waited+=delta;
  }
  tickOrder(delta);bustle(delta);footfall(delta);camera(delta);
  bool crossing=order.calls.Num()&&walked>=order.calls[0].start+.48;
  if(job.clock>order.par()*2.5){fail(TEXT("timeout"));return;}
  if(hero->IsVisible()&&gaitState.running>.91)seenBody=true;
  bool take=shot==0||shot==1||(shot==2&&job.action>=.51)||(shot==3&&walked>3.)||
    (shot==4&&walked>order.path.length()*.24)||(shot==5&&(order.calls.Num()?crossing:walked>order.path.length()*.54))||
    (shot==6&&walked>order.path.length()*.79)||(shot==7&&walked>=order.path.length()-.14)||(shot==8&&job.step==Duty::Done);
  if(take){
   if(shot==7&&!seenBody){fail(TEXT("runner hidden"));return;}
   UE_LOG(LogTemp,Display,TEXT("SHIFT_SHOT %d %d %.2f %.3f hero %d arm %.2f"),id,shot,walked,job.clock,int(hero->IsVisible()),shoulder.arm);
   clock=0;stage=3;return;
  }
 }
}
double waited=0;
bool seenBody=false;
void filmShift(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 constexpr double delta=1./24.;
 auto finish=[&](bool valid){
  if(valid&&FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
   UE_LOG(LogTemp,Display,TEXT("SHIFT_FILM_OK frames %d %s"),frame,*review);
  }else {UE_LOG(LogTemp,Error,TEXT("SHIFT_FILM_FAIL frame %d step %d distance %.3f"),frame,int(job.step),walked);}
  stage=9;FPlatformMisc::RequestExit(false);
 };
 if(!stage){
  if(!beginJob(36)){finish(false);return;}
  illuminate(1);hide=true;bustle(0);camera(0);clock=0;stage=1;return;
 }
 if(stage==1){clock+=dt;if(clock<1.8)return;stage=2;clock=0;}
 if(frame==48)useJob();
 if(job.step==Duty::Moving){
  assistStep(delta,job.clock>2.3&&walked<offers[job.id].path.length()-3.);
  if(walked>=offers[job.id].path.length()-.085){useJob();clock=0;}
 }
 tickOrder(delta);bustle(delta);footfall(delta);camera(delta);
 if(job.step==Duty::Done){clock+=delta;if(clock>2.3){finish(true);return;}}
 if(frame>1728){finish(false);return;}
 int16 samples[1000];streetSound(samples,1000,0.,false);
 pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 FString file=review/FString::Printf(TEXT("Street_%04d.png"),++frame);
 FScreenshotRequest::RequestScreenshot(file,false,false);
}
