// Projected footpath starts from the same tile set as the road mesh.
struct ParkEntry{P at;double heading;};
const ParkEntry greens[25]={
 #include "MetroParkList.inl"
};
bool parkReview=false,parkFilm=false,parkSurvey=false;
bool parkStart(int district){
 if(district<0||district>=25)return false;
 const auto& entry=greens[district];
 if(!jump(entry.at,district))return false;
 aerial=false;first=false;headView=false;illuminate(0);camera(0);
 if(!stream(entry.at,true)||!free(entry.at,.24)||hitsDock(entry.at,.24))return false;
 car.walking=true;car.x=entry.at.X;car.y=entry.at.Y;car.heading=entry.heading;car.speed=0;
 lastZ=timberHeight(entry.at,terrain(entry.at)+.137+raised(entry.at));
 locate();bustle(0);footfall(0);camera(0);
 return true;
}
void parkTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* fault){
  UE_LOG(LogTemp,Error,TEXT("WOOD_FAIL %d %s"),shot,fault);stage=9;FPlatformMisc::RequestExit(false);
 };
 constexpr int clips[]={10,17,13,12,24};
 if(shot>=(parkFilm?5:FParse::Param(FCommandLine::Get(),TEXT("ParkQuick"))?1:25)){
  if(parkFilm&&(frame!=720||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("audio"));return;}
  UE_LOG(LogTemp,Display,TEXT("WOOD_OK %d %d %s"),shot,frame,*review);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int district=parkFilm?clips[shot]:shot;
 const auto& entry=greens[district];
 if(!stage){
  if(!parkStart(district)){fail(TEXT("spawn"));return;}
  if(parkFilm&&shot>1)setHour(outings[shot==2?4:shot==3?5:7].at);
  int localStems=0,patches=0;
  for(auto& item:tiles)if(auto* herb=item.Value.planted[11])patches+=herb->GetInstanceCount();
  for(auto& item:stands)if((P(item.Key.X+.5,item.Key.Y+.5)*1000-entry.at).GetAbsMax()<550.){
   for(auto* mesh:item.Value.trees)if(mesh){
    if(mesh->GetStaticMesh()->GetNumLODs()!=3||mesh->GetMaterialIndex(TEXT("M_Annual"))<0){fail(TEXT("LOD"));return;}
   }
   for(const auto& binPair:item.Value.trunks)for(V tree:binPair.Value){
    P pt(tree.X,tree.Y);
    if((pt-entry.at).Size()>45.)continue;
    if(!trunkHit(pt,.24)||free(pt,.24)){fail(TEXT("solid"));return;}
    ++localStems;
   }
  }
  const P along(cos(entry.heading),sin(entry.heading)),edge(-along.Y,along.X);
  double oldRise=terrain(entry.at+edge*.68)-terrain(entry.at-edge*.68);
  auto stepZ=[&](P pt){return timberHeight(pt,terrain(pt)+.137);};
  const double riseNow=stepZ(entry.at+edge*.68)-stepZ(entry.at-edge*.68);
  UE_LOG(LogTemp,Display,TEXT("DECK_WALK %d %.5f %.5f %.5f %.5f"),district,oldRise,riseNow,lastZ-terrain(entry.at),stepGrade);
  int checkedBars=0;
  for(const auto& it:tiles)for(const auto& panel:it.Value.walkPanels){
   if(!panel.rail)continue;
   P centerPt=panel.base+panel.dir*(panel.len*.5);
   if((centerPt-entry.at).SizeSquared()>900.)continue;
   P barPt=centerPt+P(-panel.dir.Y,panel.dir.X)*(panel.rail*(panel.half-.058));
   if(!timberFence(barPt,.20)||free(barPt,.20)){fail(TEXT("rail"));return;}
   checkedBars++;
  }
  UE_LOG(LogTemp,Display,TEXT("DECK_RAIL %d %d"),district,checkedBars);
  if(FMath::Abs(oldRise)>.23&&FMath::Abs(riseNow)>.036){fail(TEXT("bank"));return;}
  UE_LOG(LogTemp,Display,TEXT("WOOD_SITE %d %d %d %.3f %.3f"),district,localStems,patches,car.x,car.y);
  if(!localStems||!patches){fail(TEXT("landscape"));return;}
  if(parkSurvey){
   for(int which:{2,4,7}){
    setHour(outings[which].at);cycleYear(true);
    focus=P(1.e8,1.e8);details(entry.at);
    UE_LOG(LogTemp,Display,TEXT("GROVE id=%d season=%d stage=%d tufts=%d leaves=%d grade=%.4f"),
     district,which,groundStage,groundTufts,groundLeaves,worstRoot);
    if(groundTufts<=0||groundTufts>groundLimit||groundLeaves>groundTufts*5||
       (groundStage!=1&&groundLeaves)||worstRoot>.65||!FMath::IsFinite(worstRoot)){
      fail(TEXT("ground cover"));return;
    }
   }
  }
  hide=true;stage=1;clock=0.;return;
 }
 clock+=FMath::Min(dt,.09);
 if(!parkSurvey&&clock<(stage==1?.48:.18)&&!(parkFilm&&stage==2))return;
 const double t=1./24.;
 auto stepWalk=[&](){
  Hongdae::Input keys;keys.drive=1.;drive(t,keys);stream(here());cycleYear();bustle(t);footfall(t);camera(t);rainField(t);leafFall(t);
 };
 if(parkSurvey){
  for(int i=0;i<160;i++)stepWalk();
  const double trailDistance=(here()-entry.at).Size();
  UE_LOG(LogTemp,Display,TEXT("GROVE_WALK id=%d metres=%.4f"),district,trailDistance);
  if(trailDistance<12.87){fail(TEXT("travel"));return;}
  ++shot;stage=0;return;
 }
 if(parkFilm){
  stage=2;headView=shot%2==1;stepWalk();
  int16 samples[1000];streetSound(samples,1000,0.,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(frame%144==0){
   if((here()-entry.at).Size()<11.){fail(TEXT("travel"));return;}
   UE_LOG(LogTemp,Display,TEXT("WOOD_CLIP %d %.3f"),district,(here()-entry.at).Size());shot++;stage=0;
  }
  return;
 }
 auto take=[&](const TCHAR* label){shutter(review/FString::Printf(TEXT("%s_%02d.png"),label,shot));clock=0.;stage++;};
 if(stage==1){take(TEXT("Trail"));return;}
 if(stage==2){
  for(int i=0;i<32;i++)stepWalk();
  const P along(cos(car.heading),sin(car.heading)),edge(-along.Y,along.X);
  double nearSide=terrain(here()+edge)>terrain(here()-edge)?1.:-1.;
  V eye=pos(here()+edge*(nearSide*2.7)+along*.52,lastZ+1.2);
  V target=pos(here(),lastZ+.94);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());
  owner->Eye->SetFieldOfView(78.f);take(TEXT("Stride"));return;
 }
 if(stage==3){headView=true;for(int i=0;i<48;i++)stepWalk();take(TEXT("Eye"));return;}
 if(stage==4){setHour(outings[4].at);cycleYear(true);camera(0);take(TEXT("Fall"));return;}
 if(stage==5){setHour(outings[7].at);cycleYear(true);camera(0);rainField(t);take(TEXT("Winter"));return;}
 if(stage==6){
  illuminate(0);rainField(t);headView=false;for(int i=0;i<80;i++)stepWalk();
  UE_LOG(LogTemp,Display,TEXT("WOOD_TRAVEL %d %.4f %.3f %.3f"),district,(here()-entry.at).Size(),car.x,car.y);
  if((here()-entry.at).Size()<12.87){fail(TEXT("travel"));return;}
  shot++;stage=0;
 }
}
