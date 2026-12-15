// The same indexed body and bag used in Hongdae, now animated in the streamed city.
Hongdae::CourierSet heroData;
SeoulTrail::HillStride incline;
Hongdae::WalkCycle handoff;
Hongdae::StreetTangents heroBasis;
Hongdae::FollowCamera shoulder;
Hongdae::Stride gaitState;
UProceduralMeshComponent* hero=nullptr;
P previousFoot=P::ZeroVector;
double stepGrade=0.,sideGrade=0.;
double bodyAngle=0,followAngle=0,armReach=0,softHeight=0;
bool onFoot=false,headView=false,zoomed=false;
bool loadHero(){
 TArray<uint8> data;
 if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("StreetData/courier.bin")))||!heroData.load(data.GetData(),data.Num()))return false;
 if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("StreetData/ascent.bin")))||!incline.uphill.load(data.GetData(),data.Num()))return false;
 if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("StreetData/descent.bin")))||!incline.downhill.load(data.GetData(),data.Num())||!incline.compatible(heroData))return false;
 if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("StreetData/handoff.bin"))))return false;
 Hongdae::WalkReader reader{data.GetData(),size_t(data.Num())};
 if(!handoff.read(reader)||reader.left||handoff.triangles!=heroData.clips[0].triangles||handoff.uv!=heroData.clips[0].uv)return false;
 auto* jacket=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Local0_1.M_Local0_1"));
 auto* pack=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_CourierKit.M_CourierKit"));
 if(!jacket||!pack)return false;
 hero=NewObject<UProceduralMeshComponent>(owner);hero->SetMobility(EComponentMobility::Movable);
 hero->SetCollisionEnabled(ECollisionEnabled::NoCollision);hero->SetCanEverAffectNavigation(false);
 hero->SetVisibility(false);hero->RegisterComponent();hero->SetMaterial(0,jacket);hero->SetMaterial(1,pack);
 auto* shade=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_ContactShade.M_ContactShade"));
 if(shade)contactPair(playerPair,hero,shade);
 heroBasis.bind(heroData.clips[0]);animateHero(true);return true;
}
void animateHero(bool buildMesh){
 const P forwardFoot(cos(bodyAngle),sin(bodyAngle));
 const bool onSlope=onFoot&&car.walking&&heightSlot<0&&armReach<=.0001;
 const double gradeAlong=onSlope?timberSlope(here(),forwardFoot):0.;
 const double gradeAcross=onSlope?timberSlope(here(),P(-forwardFoot.Y,forwardFoot.X)):0.;
 for(int section=0;section<2;section++){
  const auto& clip=heroData.clips[section*2];
  positions.SetNumUninitialized(clip.count);normals.SetNumUninitialized(clip.count);
  auto gaze=Hongdae::StreetAttention::pose(clip,gaitState.phase,gaitState.amount,17,animationTime,{car.x,car.y,lastZ,bodyAngle});
  double lead=FMath::Clamp(std::remainder(car.heading-bodyAngle,2.*PI),-.49,.49);
  gaze.cy=cos(lead);gaze.sy=sin(lead);gaze.shift*=.43;
  if(section==0){double nod=FMath::Clamp(tilt*.46-.35*armReach,-.38,.28);gaze.cp=cos(nod);gaze.sp=sin(nod);}
  auto emit=[&](uint32 i,double x,double y,double z,double nx1,double ny1,double nz1){
   if(section==0)gaze.apply(clip.rest(i),x,y,z,nx1,ny1,nz1);
   else{x+=gaze.lean;y+=gaze.shift;z+=gaze.rise;}
   if(armReach>.0001&&section==1){
    NightShift::tiltPack(armReach,x,z,nx1,nz1);
   }
   positions[i]=V(x,y,z)*100.;normals[i]=V(nx1,ny1,nz1).GetSafeNormal(1.e-8,V::UpVector);
  };
  if(section==0&&armReach>.0001)handoff.sample(armReach*.5,emit);
  else incline.pose(heroData,section,gaitState.phase,gaitState.amount,gaitState.running,gradeAlong,gradeAcross,emit);
  if(section==0)footwear(playerPair,hero,clip,1,buildMesh,gradeAlong,gradeAcross);
  tangents.Reset();
  if(section==0)heroBasis.pose(positions,normals,scratch,[&](Hongdae::StreetTangents::Vec v,bool flip){tangents.Emplace(V(v.x,v.y,v.z),flip);});
  TArray<P> uv;TArray<FColor> colors;
  if(buildMesh){
   TArray<int32> tris;
   for(size_t k=0;k<clip.triangles.size();k+=3)tris.Append({clip.triangles[k],clip.triangles[k+2],clip.triangles[k+1]});
   for(uint32 j=0;j<clip.count;j++)uv.Emplace(clip.uv[2*j],clip.uv[2*j+1]);
   hero->CreateMeshSection(section,positions,tris,normals,uv,colors,tangents,false);
  }else hero->UpdateMeshSection(section,positions,normals,uv,colors,tangents);
 }
}
void hideHero(){
 playerPair.show(false);
 stepGrade=sideGrade=0.;onFoot=false;hero->SetVisibility(false);shoulder={};gaitState={};armReach=0;
}
bool streetEye(double dt){
 using namespace Hongdae;
 if(!car.walking||riding||aerial||passage.slot>=0){hideHero();return false;}
 P feet=here();double delta=(feet-previousFoot).Size();
 if(!onFoot||delta>1.15){
  bodyAngle=followAngle=car.heading;delta=0;softHeight=lastZ;onFoot=true;shoulder={};gaitState={};
 }
 P along(cos(car.heading),sin(car.heading));
 double grade=heightSlot>=0?0.:timberSlope(feet,along);
 double bank=heightSlot>=0?0.:timberSlope(feet,P(-along.Y,along.X));
 double response=delta==0.||dt<=0.?1.:1.-exp(-dt*12.);
 stepGrade=FMath::Lerp(stepGrade,grade,response);
 sideGrade=FMath::Lerp(sideGrade,bank,response);
 previousFoot=feet;
 double dist=car.speed<0?-delta:delta;
 gaitState.advance(dt,dist,car.speed>3.);
 bodyAngle+=FMath::Clamp(std::remainder(car.heading-bodyAngle,2.*PI),-dt*8.,dt*8.);
 followAngle+=std::remainder(car.heading-followAngle,2.*PI)*(1.-exp(-dt*(guiding?5.7:13.)));
 softHeight=FMath::Lerp(softHeight,lastZ,1.-exp(-dt*13.));
 if(headView){playerPair.show(false);hero->SetVisibility(false);return false;}
 double yaw=followAngle+orbit;
 double pitch=FMath::RadiansToDegrees(atan(tilt))*.87+
    FMath::RadiansToDegrees(atan(stepGrade*cos(orbit)+sideGrade*sin(orbit)))*.75;
 auto eye=FollowCamera::desired(feet.X,feet.Y,softHeight,yaw,pitch,gaitState.running);
 if(zoomed){
  eye.x=feet.X+(eye.x-feet.X)*.64;eye.y=feet.Y+(eye.y-feet.Y)*.64;
  eye.z=softHeight+1.41+(eye.z-softHeight-1.29)*.64;eye.fov=64.;
 }
 double limit=1.;
 auto avoid=[&](P xy1,double z,double angle,double l,double w,double h){
  VehicleVolume box{xy1.X,xy1.Y,z,angle,l,w,h};
  limit=FMath::Min(limit,box.clearArm(feet.X,feet.Y,softHeight+1.29,eye));
 };
 if(!withBus&& !job.live())avoid(parked,owner->CarBody->GetComponentLocation().Z*.01,parkYaw,2.36,1.02,1.51);
 for(const auto& item:traffic)if(item.live)avoid(item.point,item.z,atan2(item.heading.Y,item.heading.X),2.39,1.02,1.54);
 if(service>=0)avoid(busP,busZ,busYaw,5.42,1.32,3.39);
 P end(eye.x,eye.y);
 for(auto& item:tiles){
  auto& t=item.Value;
  if((t.origin+P(500,500)-feet).GetAbsMax()>510)continue;
  for(P p:t.posts)if((feet-p).SizeSquared()<31.)avoid(p,terrain(p),0.,.152,.152,5.);
 }
 for(double t=.045;t<limit;t+=.043){
  P q=feet+(end-feet)*t;
  double z=FMath::Lerp(softHeight+1.29,eye.z,t);
  if((heightSlot>=0?!roofFree(q,.162):!free(q,.205,true))||(heightSlot<0&&z<terrain(q)+5.&&trunkHit(q,.24))||(heightSlot<0&&timberFence(q,.12,z))||z<timberHeight(q,terrain(q))+.45){limit=FMath::Max(0.,t-.051);break;}
 }
 auto result=shoulder.place(FMath::Max(dt,.001),eye,feet.X,feet.Y,softHeight,limit);
 playerPair.show(shoulder.visible);hero->SetVisibility(shoulder.visible);
 if(!shoulder.visible)return false;
 animateHero(false);
 hero->SetWorldLocationAndRotation(pos(feet,lastZ+.004)*100.,FRotator(0,FMath::RadiansToDegrees(bodyAngle),0));
 owner->Eye->SetWorldLocationAndRotation(V(result.x,result.y,result.z)*100.,FRotator(FMath::RadiansToDegrees(result.pitch),FMath::RadiansToDegrees(yaw),0));
 owner->Eye->SetFieldOfView(result.fov);return true;
}
