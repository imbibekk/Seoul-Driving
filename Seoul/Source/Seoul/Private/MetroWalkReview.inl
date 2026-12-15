 bool checkWalking=false,captureWalk=false;
 int released=0;
 int walkSet=0,walkSteps=0,seenPhase=0,completedHere=0,yieldsHere=0,returnsHere=0,siteId=-1;
 P lookEye,lookAt;
 bool sawCar[36]{};
 double minSeparation=1.e6;
 void inspectCrossings(double dt){
  using namespace SeoulWalk;
  if(stage==9)return;
  int locations[]={16,21,0};
  int n=locations[walkSet];
  auto fail=[&](const TCHAR* reason){
   UE_LOG(LogTemp,Error,TEXT("SIDEWALK_FAIL %s n %d frame %d mask %d overlap %.3f"),reason,n,walkSteps,seenPhase,minSeparation);
   stage=9;FPlatformMisc::RequestExit(false);
  };
  if(FScreenshotRequest::IsScreenshotRequested())return;
  if(stage==0){
   int target=walkSet;
   if(walkSet==0&&walkSteps==0&&FParse::Value(FCommandLine::Get(),TEXT("Bank="),target)){
    walkSet=FMath::Clamp(target,0,2);n=locations[walkSet];
   }
   if(!jump(stops[n].point,n)){fail(TEXT("jump"));return;}
   hide=true;
   bustle(0);footfall(0);camera(0);
   double best=200.;siteId=-1;
   P heading(cos(car.heading),sin(car.heading));
   for(int k=0;k<6;k++)if(auto* z=junctions[k].lane){
    P vec=z->p-here();
    double along=vec|heading;
    if(along>0&&along<best&&FMath::Abs(cross(heading,vec))<11&&FMath::Abs(z->u|heading)>.92){best=along;siteId=k;}
   }
   if(siteId<0){fail(TEXT("site"));return;}
   const auto& z=*junctions[siteId].lane;
   UE_LOG(LogTemp,Display,TEXT("SIDEWALK_SITE %d %.2f %.2f width %.2f tagged %d"),n,z.p.X,z.p.Y,z.half*2,int(z.signal));
   lookEye=z.p-z.u*FMath::Clamp(z.half*1.64+5.,10.,24.)+z.v*(z.half*.48);
   lookAt=z.p;
   if(!free(lookEye,.41))lookEye=z.p+z.u*10.;
   for(auto& seen:sawCar)seen=false;
   stage=1;clock=0;released=0;walkSteps=seenPhase=completedHere=yieldsHere=returnsHere=0;minSeparation=1.e6;
  }
  auto& j=junctions[siteId];const Stripe& z=*j.lane;
  auto director=[&](){
   double t=double(walkSteps)/24.;
   P eye=lookEye+z.u*(.067*t);
   V worldEye=pos(eye,terrain(eye)+(n==0?3.45:2.24)),at=pos(lookAt,terrain(lookAt)+1.44);
   owner->Eye->SetWorldLocationAndRotation(worldEye*100.,(at-worldEye).Rotation());
   owner->Eye->SetFieldOfView(68.f);
  };
  if(stage==1){clock+=dt;director();if(clock<1.45)return;stage=2;}
  for(int sample=0;sample<(captureWalk?1:6);sample++){
   constexpr double delta=1./24.;
   auto prev=j.phase.phase;
   bustle(delta);footfall(delta);lightStreet();walkSteps++;
   if(prev!=j.phase.phase)UE_LOG(LogTemp,Display,TEXT("SIDEWALK_PHASE %d tick %d state %d"),n,walkSteps,int(j.phase.phase));
   for(int i=0;i<2;i++){
    auto& leg=j.legs[i];auto& q=commuters[siteId*2+i];
    if(leg.state!=Stage::Traverse)continue;
    if(!j.phase.permit()){fail(TEXT("signal"));return;}
    for(auto& car2:traffic)if(car2.live&&FMath::Abs(car2.z-terrain(q.p))<2.45){
     P d=q.p-car2.point;
     double dx=FMath::Max(0.,FMath::Abs(d|car2.heading)-2.37),dy=FMath::Max(0.,FMath::Abs(cross(d,car2.heading))-.94);
     minSeparation=FMath::Min(minSeparation,FMath::Sqrt(dx*dx+dy*dy));
    }
   }
   if(j.phase.phase==Phase::Release&&prev==Phase::Walk)completedHere+=2;
   for(int ix=0;ix<traffic.Num();ix++){
    auto& v=traffic[ix];if(!v.live)continue;
    P d=v.point-z.p;
    double gap=Crossing::gap(d|z.u,d|z.v,v.heading|z.u,v.heading|z.v,z.depth,v.speed,j.phase.permit());
    if(j.phase.hold()&&gap<1.5&&v.speed<.28){if(!sawCar[ix])yieldsHere++;sawCar[ix]=true;}
    if(sawCar[ix]&&!j.phase.hold()&&v.speed>1.2){returnsHere++;sawCar[ix]=false;}
   }
   int index=j.phase.phase==Phase::Slow?1:j.phase.phase==Phase::Clear?2:j.phase.phase==Phase::Walk&&j.phase.elapsed>z.depth*.435?3:j.phase.phase==Phase::Release?4:0;
   if(completedHere>=2&&!j.phase.hold()&&!released)released=walkSteps;
   if(released&&walkSteps>released+3*24)index=5;
   bool done=(released&&walkSteps>released+5*24)||walkSteps>62*24;
   if(captureWalk&&!done){
    int16 samples[1000];cabin.render(samples,1000,0,0,false,true,trafficMix(),false);
    pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
   }
   if(done){
    UE_LOG(LogTemp,Display,TEXT("SIDEWALK_DETAILS n %d mask %d crossed %d yielding %d restart %d clearance %.2f"),n,seenPhase,completedHere,yieldsHere,returnsHere,minSeparation);
    if(n==16&&(!yieldsHere||!returnsHere)){fail(TEXT("yield"));return;}
    if(seenPhase!=63||completedHere<2||occupiedFrames||minSeparation<.23||!released){fail(TEXT("clearance"));return;}
    if(captureWalk&&!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Walk.pcm")))){fail(TEXT("audio"));return;}
    if(captureWalk||FParse::Value(FCommandLine::Get(),TEXT("Bank="),index)||++walkSet==3){
     UE_LOG(LogTemp,Display,TEXT("SIDEWALK_OK transitions %d crossings %d yieldTicks %d %s"),walkCycles,traversals,yieldTicks,*review);
     stage=9;FPlatformMisc::RequestExit(false);return;
    }
    stage=0;return;
   }
   if(captureWalk||!(seenPhase&(1<<index))){
    seenPhase|=1<<index;
    director();
    FString name=captureWalk?FString::Printf(TEXT("Walk_%04d.png"),walkSteps):FString::Printf(TEXT("Bank_%02d_%d.png"),n,index);
    FScreenshotRequest::RequestScreenshot(review/name,false,false);return;
   }
  }
  director();
 }
