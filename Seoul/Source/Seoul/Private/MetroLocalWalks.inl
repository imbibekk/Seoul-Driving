struct LaneVisit{
 int town,id;FIntPoint key;
 P at,u,mid;double height,width,gap;
};
TArray<LaneVisit> localWalks;int lastLane[25]{};
bool readLocalWalks(){
 Bytes f;if(!f.load(TEXT("LocalWalks.bin"))||f.i()!=0x574c4b32)return false;
 int n=f.i();if(n<25||n>4096||f.b.Num()!=8+52*n)return false;
 for(int j=0;j<n;j++){
  auto& w=localWalks.AddDefaulted_GetRef();w.town=f.i();w.key.X=f.i();w.key.Y=f.i();w.id=f.i();
  w.at=f.point();w.u=f.point();w.mid=f.point();w.height=f.f();w.width=f.f();w.gap=f.f();
  if(w.town<0||w.town>=25||(j<25&&w.town!=j)||FMath::Abs(w.u.Size()-1.)>.001||w.gap<2.3)return false;
 }
 return f.n==f.b.Num();
}
bool enterLane(int index){
 if(!localWalks.IsValidIndex(index))return false;
 const auto& q=localWalks[index];P out(q.u.Y,-q.u.X);
 if(!jump(q.mid,q.town)||!stream(q.mid,true))return false;
 const Tile* loaded=tiles.Find(q.key);
 if(!loaded||!loaded->blocks.IsValidIndex(q.id))return false;
 if(!omitRegister){
  bool labelled=false;
  for(const auto& sign:loaded->plates)if((sign.place-q.at).Size()<.03){labelled=true;break;}
  if(!labelled||!loaded->blocks[q.id].hip)return false;
 }
 for(double dz:{0.,-.5,-.95,-1.42,.38})for(double along:{0.,-.73,.73,-1.46,1.46,-2.,2.}){
  P start=q.mid+out*(FMath::Min(5.6,q.gap-.51)+dz)+q.u*along;
  P face=(q.mid-start).GetSafeNormal();
  if((start-q.mid).Size()<1.4||!free(start,.35)||!free(start+face*.81,.29)||hitsDock(start,.32))continue;
  bool road=false;
  for(const auto& pair:tiles)for(const auto& seg:pair.Value.roads){
   if(seg.bridge||seg.foot)continue;
   P delta=seg.b-seg.a;
   if((start-seg.a-delta*project(start,seg.a,delta)).SizeSquared()<FMath::Square(seg.w+.11)){road=true;break;}
  }
  if(road)continue;
  car.walking=true;car.x=start.X;car.y=start.Y;car.heading=atan2(face.Y,face.X);car.speed=0.;
  first=false;headView=false;hide=false;aerial=false;orbit=0.;tilt=.041;
  bool elevated=false;lastZ=surface(start,elevated,true);locate();bustle(0);footfall(0);camera(0);
  lastLane[q.town]=index+1;
  return true;
 }
 return false;
}
bool nextLane(int town){
 for(int cycle=0;cycle<2;cycle++){
  for(int j=lastLane[town];j<localWalks.Num();j++)if(localWalks[j].town==town&&enterLane(j))return true;
  lastLane[town]=0;
 }
 return false;
}
void checkLanes(double dt){
 if(stage==9)return;
 auto quit=[&](){stage=9;FPlatformMisc::RequestExit(false);};
 if(shot>=50){UE_LOG(LogTemp,Display,TEXT("LANES_OK 50 prior %d %s"),int(omitRegister),*review);quit();return;}
 FString file=review/FString::Printf(TEXT("Lane_%02d.png"),shot);
 if(stage==0){
  int town=shot%25;lastLane[town]=0;
  if(!nextLane(town)){UE_LOG(LogTemp,Error,TEXT("LANE_FAIL start %d"),town);quit();return;}
  pulseHour(3324);
  UE_LOG(LogTemp,Display,TEXT("LANE_DEMAND %d zone %d weight %.4f people %d"),town,demand.zone,demand.zoneWeight,demand.people);
  const auto& visit=localWalks[lastLane[town]-1];P out(visit.u.Y,-visit.u.X);
  P startPoint=here();Hongdae::Input in;in.drive=1;
  for(int j=0;j<10;j++)drive(1./30.,in);
  if((startPoint-here()).Size()<.24){UE_LOG(LogTemp,Error,TEXT("LANE_FAIL movement %d"),town);quit();return;}
  camera(0);lightStreet();hide=true;owner->CarBody->SetVisibility(false,true);hideHero();
  bool high=shot>=25;
  P view=high?visit.mid+out*10.+visit.u*3.:visit.at+out*2.7-visit.u*.69;
  double z=terrain(visit.at);
  V eye=pos(view,high?z+visit.height+7.4:z+2.02);
  V aim=high?pos(visit.mid-out*3.,z+visit.height*.6):pos(visit.at-visit.u*.48,z+1.8);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());owner->Eye->SetFieldOfView(high?78.:72.);
  UE_LOG(LogTemp,Display,TEXT("LANE_FRAME %d route %d advanced %.2f"),shot,lastLane[town],(startPoint-here()).Size());
  stage=1;clock=0;
 }else if(stage==1){
  if((clock+=dt)>(shot?.48:1.7)){FScreenshotRequest::RequestScreenshot(file,false,false);stage=2;clock=0;}
 }else if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>2000){
  stage=0;clock=0;shot++;
 }else if((clock+=dt)>16.){UE_LOG(LogTemp,Error,TEXT("LANE_FAIL capture %d"),shot);quit();}
}
