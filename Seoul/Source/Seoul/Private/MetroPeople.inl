// Stream a small set of fully animated locals near the active camera.
// The clips and clothing are shared with the authored Hongdae level.
 struct Local {
  Pair pair;
  SeoulWalking::Step step;
  SeoulWalking::Attention glance;
  double nextGlance=0.;
  UProceduralMeshComponent* mesh=nullptr;
  int outfit=0,grip=-1;
  UStaticMeshComponent* umbrella=nullptr;
  UDecalComponent* shadow=nullptr;
  void visible(bool show){if(!show)for(auto& foot:pair.both)foot.tap={};pair.show(show);mesh->SetVisibility(show);if(shadow)shadow->SetVisibility(show);if(umbrella&&!show)umbrella->SetVisibility(false);}
  P p=P::ZeroVector,a=P::ZeroVector,u=P::ZeroVector,sidestep=P::ZeroVector;
  double length=0,s=0,phase=0,pace=0,delay=0,pause=0;
  double blend=1,yaw=0;
  double support=0.,slopeX=0.,slopeY=0.;int pathId=-1;P axis=P::ZeroVector;double sign=1,velocity=0,stuck=0,walkFirst=0.,walkLast=0.;
  bool live=false;
 };
 Hongdae::FootTraffic people;
 Hongdae::StreetWear gear;
 std::vector<Hongdae::StreetTangents> basis;
 std::vector<Hongdae::StreetTangents::Vec> scratch;
 TArray<Local> walkers,commuters;
 double animationTime=0;
 TArray<V> positions,normals;
 TArray<FProcMeshTangent> tangents;
 double spawnIn=0;
 #include "MetroShelter.inl"
 void pose(Local& person,bool init){
  auto& w=people.people[person.outfit];
  auto gaze=Hongdae::StreetAttention::pose(people.clips[w.cycle],person.phase,person.blend,person.outfit,animationTime,
   Hongdae::FootPoint{person.p.X,person.p.Y,0.,person.yaw});
  // Head leads the turn. Keep the original clip's small eye-line and
  // breathing variations, including when a pedestrian is holding a canopy.
  if(person.live&&!init&&(person.glance.yaw!=0.||person.glance.pitch!=0.)){
   const double angle=FMath::Clamp(atan2(gaze.sy,gaze.cy)+person.glance.yaw,-1.09,1.09);
   const double tiltAngle=FMath::Clamp(atan2(gaze.sp,gaze.cp)+person.glance.pitch,-.37,.25);
   gaze.sy=sin(angle);gaze.cy=cos(angle);gaze.sp=sin(tiltAngle);gaze.cp=cos(tiltAngle);
  }
  // A short look toward an approaching courier, without changing mapped walking paths.
  if(person.live&&runPhase==RunPhase::Ride&&car.speed>1.){
   P d=here()-person.p;
   double dist=d.Size(),front=d|P(cos(person.yaw),sin(person.yaw));
   if(dist<8.&&front>0.){
    double angle=FMath::UnwindRadians(atan2(d.Y,d.X)-person.yaw);
    double interest=FMath::SmoothStep(.15,1.7,front)*(1.-FMath::SmoothStep(3.6,8.,dist));
    double look=FMath::Lerp(atan2(gaze.sy,gaze.cy),FMath::Clamp(angle,-.85,.85),interest);
    gaze.sy=sin(look);gaze.cy=cos(look);
   }
  }
  if(&person==&attendant[1]&&atVenue()){
   double nod=runPhase==RunPhase::Exchange?-.32*sin(PI*legTime/1.75):-.04;
   gaze.cp=cos(nod);gaze.sp=sin(nod);gaze.cy=1.;gaze.sy=0.;
  }
  if(&person==&barista){
   double bow=-.047-.38*baristaReach+.058*sin(animationTime*1.8);
   gaze.cy=cos(baristaYaw);gaze.sy=sin(baristaYaw);gaze.cp=cos(bow);gaze.sp=sin(bow);
  }
  auto sample=[&](const Hongdae::WalkCycle& clip,int section){
   positions.SetNumUninitialized(clip.count);normals.SetNumUninitialized(clip.count);
   bool feet=section==0&&person.pathId>=0;
   if(feet)person.support=-1.;
   clip.sample(person.phase,[&](uint32 i,double x,double y,double z,double nx1,double ny1,double nz1){
    gaze.apply(clip.rest(i),x,y,z,nx1,ny1,nz1);
    if(feet&&FMath::Abs(person.glance.lean)>.0001){
     // Roll around the waist, fading to zero below the hips. Feet remain
     // anchored to the same paved triangle and normals turn with the body.
     double angle=person.glance.lean*FMath::SmoothStep(.72,1.31,z);
     double c=cos(angle),s=sin(angle),priorY=y,normalY=ny1;
     y=priorY*c+(z-.86)*s;z=.86+(z-.86)*c-priorY*s;
     ny1=c*normalY+s*nz1;nz1=c*nz1-s*normalY;
    }
    if((&person==&skipper||&person==&barista)&&section==0&&clip.count==uint32(armWeight.Num())){
     // Pivot each arm forward from the shoulder and flex at the elbow.
     double liftArm=&person==&barista?.16+.89*baristaReach:.34;
     double wgt=armWeight[i]/255.,angle=wgt*(liftArm+.85*FMath::SmoothStep(.93,1.06,2.-z));
     double elbow=.85*wgt*FMath::SmoothStep(.93,1.06,2.-z);
     double startX=x+.036;
     x=-.036+cos(angle)*startX+sin(angle)*(1.015-z)+.312*sin(liftArm*wgt);
     z=1.327-.312*cos(liftArm*wgt)+sin(angle)*startX+cos(angle)*(z-1.015);
     y*=1.-.286*elbow;
     double normalX=nx1;
     nx1=cos(angle)*normalX-sin(angle)*nz1;nz1=sin(angle)*normalX+cos(angle)*nz1;
    }
    if(&person==&barista&&section==0&&clip.count!=uint32(armWeight.Num())){
     const double heightScale=clip.stature/1.66;
     const double armMask=FMath::SmoothStep(.15,.208,FMath::Abs(y))*(1.-FMath::SmoothStep(1.28,1.46,z/heightScale))*FMath::SmoothStep(.55,.77,z/heightScale);
     double raise=armMask*(.08+.88*baristaReach);
     double relX=x+.027,relZ=z-1.32*heightScale;
     x=-.027+relX*cos(raise)-relZ*sin(raise);z=1.32*heightScale+relX*sin(raise)+relZ*cos(raise);
     double before=nx1;nx1=cos(raise)*before-sin(raise)*nz1;nz1=sin(raise)*before+cos(raise)*nz1;
    }
    // Support the lowest sole in the local tangent plane, even during a blended stop.
    if(feet&&z<.20)person.support=FMath::Max(person.support,person.slopeX*x+person.slopeY*y-z);
    positions[i]=V(x,y,z)*100.;
    normals[i]=V(nx1,ny1,nz1).GetSafeNormal(1.e-8,V::UpVector);
   },person.blend);
   if(section==0)footwear(person.pair,person.mesh,people.clips[w.cycle],person.outfit,init,feet?person.slopeX:0.,feet?person.slopeY:0.);
   tangents.Reset();
   if(section==0)basis[w.cycle].pose(positions,normals,scratch,[&](Hongdae::StreetTangents::Vec v,bool flipped){
    tangents.Emplace(V(v.x,v.y,v.z),flipped);
   });
   TArray<P> uv;const TArray<FColor> colors;
   if(init){
    TArray<int32> tris;
    for(size_t i=0;i<clip.triangles.size();i+=3)tris.Append({clip.triangles[i],clip.triangles[i+2],clip.triangles[i+1]});
    for(uint32 i=0;i<clip.count;i++)uv.Emplace(clip.uv[i*2],clip.uv[i*2+1]);
    person.mesh->CreateMeshSection(section,positions,tris,normals,uv,colors,tangents,false);
   }else person.mesh->UpdateMeshSection(section,positions,normals,uv,colors,tangents);
  };
  if(sharingRain&&person.umbrella&&person.live){
   sample(rainCycles[person.grip].clip,0);placeCover(person,gaze);person.umbrella->SetVisibility(true);
  }else{sample(people.clips[w.cycle],0);if(person.umbrella)person.umbrella->SetVisibility(false);}
  if(&person!=&barista)if(auto* extra=gear.get(person.outfit))sample(*extra,1);
 }
 bool wardrobe(){

  TArray<uint8> data;TArray<FString> variants;
  auto folder=FPaths::ProjectContentDir()/TEXT("StreetData");
  if(!FFileHelper::LoadFileToArray(data,*(folder/TEXT("walk.bin")))||!people.load(data.GetData(),data.Num())||
     !FFileHelper::LoadFileToArray(data,*(folder/TEXT("gear.bin")))||!gear.load(data.GetData(),data.Num(),people)||
     !FFileHelper::LoadFileToStringArray(variants,*(folder/TEXT("outfits.csv")))||variants.Num()!=int(people.people.size())||variants.Num()<32)return false;
  basis.resize(people.clips.size());
  for(size_t i=0;i<people.clips.size();i++)basis[i].bind(people.clips[i]);
  auto* bags=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Carry.M_Carry"));
  for(int i=0;i<54;i++){
   Local& person=(i<42?walkers:commuters).AddDefaulted_GetRef();int n=(i*37+3)%variants.Num();person.outfit=n;
   auto& w=people.people[n];
   auto& clip=people.clips[w.cycle];
   FString id=FString::Printf(TEXT("M_Local%u"),clip.model);
   if(variants[n]!=TEXT("0"))id+=TEXT("_")+variants[n];
   FString ref=FString::Printf(TEXT("/Game/Seoul/Materials/%s.%s"),*id,*id);
   auto* mat=LoadObject<UMaterialInterface>(nullptr,*ref);if(!mat||!bags)return false;
   auto* mesh=NewObject<UProceduralMeshComponent>(owner);
   mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);mesh->SetCanEverAffectNavigation(false);
   mesh->SetCastShadow(true);mesh->SetMaterial(0,mat);mesh->SetMaterial(1,bags);mesh->SetVisibility(false);mesh->RegisterComponent();
   person.mesh=mesh;person.phase=w.phase;person.pace=1.05+.084*(i%7);person.delay=(i%8)*.006;
   pose(person,true);
  }
  return true;
 }
 #include "MetroWalks.inl"
 void resetPeople(){
  clearLine();
  for(auto& walker:walkers){walker.live=false;walker.visible(false);}
  spawnIn=0;
 }
 void footfall(double dt){
  if(aerial||map)return;
  P gathering=photo&&palaceSlot>=0?palaceOrigin:here();
  animationTime+=FMath::Min(dt,.14);
  platformLife(dt);
  spawnIn-=dt;
  if(spawnIn<=0){
   int demandLeft=demand.people;
   for(const auto& person:walkers)if(person.live)--demandLeft;
   if(demandLeft<=0)spawnIn=1.25;
  }
  if(spawnIn<=0){
   struct Candidate{P a,b;double s,score;int route=-1;};
   TArray<Candidate> starts;
   P forward(cos(car.heading),sin(car.heading));
   bool fresh=true;
   for(auto& other:walkers)if(other.live){fresh=false;break;}
   FIntPoint bin=crowdBin(gathering);
   for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){
    const auto* group=walkBins.Find(bin+FIntPoint(x,y));if(!group)continue;
    for(auto& seed:*group){
     P d=seed.p-gathering;double dist=d.Size();
     if(dist<(fresh?5.4:46.)||dist>117.)continue;
     starts.Add({seed.p,seed.p,seed.s,dist-.61*(d|forward),seed.id});
    }
   }
   for(auto& item:tiles){
    auto& t=item.Value;if((t.origin+P(500,500)-gathering).GetAbsMax()>660)continue;
    for(auto& route:t.pavements){
     P delta=route.b-route.a;double length=delta.Size();
     int samples=FMath::Max(1,int(length/12.));
     for(int j=0;j<samples;j++){
      double along=(j+.47)*length/samples;
      P d=route.a+delta*(along/length)-gathering;double faraway=d.Size();
      if(faraway<(fresh?6.5:46.)||faraway>117.)continue;
      starts.Add({route.a,route.b,along,faraway-.61*(d|forward)});
     }
    }
   }
   starts.Sort([](const Candidate& a,const Candidate& b){return a.score<b.score;});
   int k=0;
   int want=demand.people;
   for(auto& walker:walkers)if(walker.live)--want;
   for(auto& walker:walkers)if(!walker.live&&want>0){
    while(k<starts.Num()){
     auto item=starts[k++];P u=(item.b-item.a).GetSafeNormal();P pt=item.route>=0?walkAt(item.route,item.s):item.a+u*item.s;
     if(!walkSpace(pt)||nearCommuter(pt,1.15))continue;
     bool clear=true;for(auto& other:walkers)if(other.live&&(other.p-pt).Size()<3.){clear=false;break;}
     if(!clear)continue;
     double sign=k%2==0?-1.:1.;
     if(year25){
      if(item.route>=0)u=(walkAt(item.route,item.s+.38)-walkAt(item.route,item.s-.38)).GetSafeNormal();
      sign=walkingDirection(pt,u,k,sign);
     }
     placeWalker(walker,item.route,item.a,item.b,item.s,sign);--want;break;
    }
   }
   if(checking&&fresh)UE_LOG(LogTemp,Display,TEXT("STREET_PEOPLE %d"),walkers.FilterByPredicate([](const Local& x){return x.live;}).Num());
   spawnIn=1.25;
  }
  for(auto& w:walkers)if(w.live){
   double range=(w.p-gathering).SizeSquared();
   if(range>142.*142.){w.visible(false);w.live=false;continue;}
   double dt2=FMath::Min(dt,.085);
   stepWalker(w,dt2,range);if(fastDuty||pilotFleet)continue;
   double yaw=w.yaw;
   double groundZ=w.pathId<0?terrain(w.p)+.111:pavementLevel(w.p)+.002;
   if(nativeSites&&plazaRise(w.p)>0.)groundZ=terrain(w.p)+.137+plazaRise(w.p);
   if(!earlierPalace&&(w.p-P(0,-470)).GetAbsMax()<65)groundZ=.154;

   w.delay-=dt2;
   if(w.delay<=0&&(range<441||w.mesh->WasRecentlyRendered(.2f))){
    if(w.pathId>=0){
     P along(cos(yaw)*.32,sin(yaw)*.32),side(-along.Y,along.X);
     auto grade=[&](P d){return FMath::Clamp((pavementLevel(w.p+d)-pavementLevel(w.p-d))/.64,-.23,.23);};
     w.slopeX=grade(along);w.slopeY=grade(side);
    }
    w.delay=range<441?1./36.:range<2025?1./18.:1./9.;pose(w,false);
    if(!oldFeet&&range<225&&(!checking||crowdFilm)){
     const double floorZ=FMath::Min(w.pair.both[0].frame.base,w.pair.both[1].frame.base);
     for(auto& side:w.pair.both)if(side.tap.step(side.frame.base-floorZ,w.blend>.52)){
      double distance=(w.p-here()).Size();
      if(sidewalkAudio.add(distance,w.pair.colour,damp(),w.pace*w.blend)&&crowdFilm){
       UE_LOG(LogTemp,Display,TEXT("SOLE_SOUND %d %d %.3f %d"),frame,w.outfit,distance,w.pair.colour);
      }
     }
    }
   }
   if(w.pathId>=0)groundZ+=FMath::Clamp(w.support,-.045,.107);
   w.mesh->SetWorldLocationAndRotation(pos(w.p,groundZ)*100.,FRotator(0,FMath::RadiansToDegrees(yaw),0));
  }
 }
