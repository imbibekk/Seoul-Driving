// Each visit is locked to one source tile, building index and outer edge.
struct EstateStop{const TCHAR* title;int zone,x,y,index,edge;P eye,target;double width;};
const EstateStop estates[25]={
 #include "MetroEstateViews.inl"
};
bool housingTour=false,estateReview=false,estateFilm=false,loft=false;
int homeSlot=0;
double homeTop=0,homeBase=0;
void estateLens(double rise){
 const auto& e=estates[homeSlot];
 auto away=(e.eye-e.target).GetSafeNormal();
 double dist=(e.eye-e.target).Size();
 double height=homeTop-homeBase,cap=FMath::Min(height*.177,8.2);
 double subject=homeTop-cap-1.;
 auto target=pos(e.target-away*rise*6.,FMath::Lerp(subject,homeTop-2.,rise));
 optic=pos(e.eye,FMath::Lerp(subject-6.6,homeTop+24.,rise));
 auto rot=(target-optic).Rotation();azimuth=rot.Yaw;altitude=rot.Pitch;
 angleView=FMath::Lerp(2.*FMath::RadiansToDegrees(atan((e.width*1.26+2.)/dist)),60.,rise);
 look();
}
bool visitEstate(int index){
 if(index<0||index>=25)return false;
 const auto& e=estates[index];
 if(!jump(e.eye,e.zone))return false;
 auto* region=tiles.Find(FIntPoint(e.x,e.y));
 if(!region||!region->blocks.IsValidIndex(e.index))return false;
 auto& block=region->blocks[e.index];
 if(!olderHomes&&(!block.painted(e.edge)||!block.shafts))return false;
 homeSlot=index;homeTop=block.top;homeBase=block.datum;
 photo=true;housingTour=true;alleyTour=false;postcard=-1;photoNote=0;
 camera(0);estateLens(loft?1.:0.);
 if(checking)UE_LOG(LogTemp,Display,TEXT("RESIDENCE_DETAIL %d balconies %d compressors %d"),index,verandas,compressors);
 if(checking)UE_LOG(LogTemp,Display,TEXT("RESIDENCE_STOP %d tile %d %d index %d edge %d glyphs %d roofs %d h %.2f car %.2f"),index,e.x,e.y,e.index,e.edge,block.glyphCount,block.shafts,homeTop-homeBase,(here()-e.eye).Size());
 return true;
}
void estateTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("RESIDENCE_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 bool early=FParse::Param(FCommandLine::Get(),TEXT("EstateQuick"));
 int end=estateFilm||early?4:25;
 const int chapter[]={12,21,6,22};
 if(shot>=end){
  if(estateFilm&&(frame!=576||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("sound"));return;}
  UE_LOG(LogTemp,Display,TEXT("RESIDENCE_OK %d %d %s"),int(olderHomes),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int index=early||estateFilm?chapter[shot]:shot;
 if(!stage){
  loft=false;illuminate(0);
  if(!visitEstate(index)){fail(TEXT("match"));return;}
  hide=true;gridLines=false;seeControls=false;stage=1;clock=0;
 }
 double t=1./24.;clock+=dt;
 if((stage<=2&&clock<1.12)||stage==1){bustle(t);footfall(t);stage=2;return;}
 if(estateFilm){
  double fraction=(frame%144)/143.;
  double eased=.5-.5*cos(fraction*PI);
  estateLens(eased);bustle(t);footfall(t);
  int16 samples[1000];streetSound(samples,1000,0,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(frame%144==0){exitLens();stage=0;shot++;}
 }else{
  if(stage==2){
   shutter(review/FString::Printf(TEXT("Wall_%02d.png"),index));stage=3;return;
  }
  if(stage==3){
   loft=true;estateLens(1.);stage=4;clock=.72;
   illuminate(shot%4==3?2:0);
   return;
  }
  if(stage==4&&clock<1.12)return;
  if(stage==4){shutter(review/FString::Printf(TEXT("Roof_%02d.png"),index));stage=5;return;}
  exitLens();
  if(photo||housingTour||FMath::Abs(owner->Eye->FieldOfView-79.)>.01){fail(TEXT("exit"));return;}
  stage=0;shot++;
 }
}
