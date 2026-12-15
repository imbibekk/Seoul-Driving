#include "SeoulPlay.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StreetAttention.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"

void ASeoulDriver::InitWalkers(){
 TArray<uint8> Data;
 if(!FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("StreetData/walk.bin")))||
    !Crowd.load(Data.GetData(),Data.Num())){
  UE_LOG(LogTemp,Error,TEXT("Hongdae walk cycles missing or invalid"));
  return;
 }
 CrowdBasis.resize(Crowd.clips.size());
 for(size_t I=0;I<Crowd.clips.size();++I)CrowdBasis[I].bind(Crowd.clips[I]);
 // Reconcile the source elevation grid with the actual cooked sidewalk
 // triangles once, including the raised guidance tiles along Exit 9.
 for(auto& Path:Crowd.routes){
  for(size_t K=0;K<Path.points.size();K+=3){
   double Height=Ground(Path.points[K],Path.points[K+1]);
   if(FMath::Abs(Height-Path.points[K+2])<.07)Path.points[K+2]=float(Height+.002);
  }
 }
 TArray<FString> Outfits;
 FFileHelper::LoadFileToStringArray(Outfits,*(FPaths::ProjectContentDir()/TEXT("StreetData/outfits.csv")));
 auto* Fabric=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Carry.M_Carry"));
 WardrobeLoaded=Outfits.Num()==int32(Crowd.people.size())&&Fabric&&
  FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("StreetData/gear.bin")))&&
  StreetGear.load(Data.GetData(),Data.Num(),Crowd);
 if(!WardrobeLoaded)UE_LOG(LogTemp,Error,TEXT("Hongdae wardrobe missing or invalid"));
 for(int32 I=0;I<int32(Crowd.people.size());++I){
  auto* Mesh=NewObject<UProceduralMeshComponent>(this);
  Mesh->SetMobility(EComponentMobility::Movable);
  Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Mesh->SetCanEverAffectNavigation(false);
  Mesh->SetCastShadow(true);
  Mesh->RegisterComponent();
  Pedestrians.Add(Mesh);
  const auto& W=Crowd.people[I];
  const auto& Clip=Crowd.clips[W.cycle];
  const int32 Variant=Outfits.IsValidIndex(I)?FCString::Atoi(*Outfits[I]):0;
  WardrobeLoaded=WardrobeLoaded&&Variant>=0&&Variant<=4&&Outfits[I]==FString::FromInt(Variant);
  FString Base=FString::Printf(TEXT("M_Local%u"),Clip.model);
  if(Variant>0&&Variant<=4)Base+=FString::Printf(TEXT("_%d"),Variant);
  const FString Path=FString::Printf(TEXT("/Game/Seoul/Materials/%s.%s"),*Base,*Base);
  Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,*Path));
  if(StreetGear.get(I))Mesh->SetMaterial(1,Fabric);
  const auto P=Crowd.routes[W.route].at(W.s);
  Mesh->SetWorldLocationAndRotation(FVector(P.x*100.,P.y*100.,P.z*100.),FRotator(0.,FMath::RadiansToDegrees(P.angle),0.));
  PoseWalker(I,true);
  Crowd.people[I].delay=(I%9)*.004;
 }
 // Retain the baked reader for the editor and as a fallback if either
 // motion stream fails. Tags survive cooking, unlike editor labels.
 if(!WardrobeLoaded||Crowd.clips[0].model!=0||StreetGear.clips[0].model!=0)return;
 AStaticMeshActor* Reader=nullptr;
 AStaticMeshActor* Bag=nullptr;
 for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It){
  if(It->ActorHasTag(FName(TEXT("StationReader"))))Reader=*It;
  if(It->ActorHasTag(FName(TEXT("StationReaderBag"))))Bag=*It;
 }
 if(!Reader||!Bag)return;
 auto* Coat=Reader->GetStaticMeshComponent()->GetMaterial(0);
 if(!Coat)return;
 GuideReader=NewObject<UProceduralMeshComponent>(this);
 GuideReader->SetMobility(EComponentMobility::Movable);
 GuideReader->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 GuideReader->SetCanEverAffectNavigation(false);
 GuideReader->SetCastShadow(true);
 GuideReader->RegisterComponent();
 GuideReader->SetWorldTransform(Reader->GetActorTransform());
 GuideReader->SetMaterial(0,Coat);
 GuideReader->SetMaterial(1,Fabric);
 PoseWalker(INDEX_NONE,true);
 Reader->SetActorHiddenInGame(true);
 Bag->SetActorHiddenInGame(true);
}

void ASeoulDriver::MakeTangents(const Hongdae::StreetTangents& Basis,const TArray<FVector>& Positions,const TArray<FVector>& Normals){
 check(Positions.Num()==Normals.Num()&&size_t(Positions.Num())==Basis.direction.size());
 PoseTangents.Reset(Positions.Num());
 Basis.pose(Positions,Normals,TangentScratch,[this](Hongdae::StreetTangents::Vec V,bool Flip){
  PoseTangents.Emplace(FVector(V.x,V.y,V.z),Flip);
 });
}

void ASeoulDriver::PoseWalker(int32 Index,bool Initial){
 const bool Reading=Index==INDEX_NONE;
 if(Reading&&!GuideReader)return;
 const Hongdae::Walker Still{0,0,0.,0.,0.};
 const auto& W=Reading?Still:Crowd.people[Index];
 auto* Mesh=Reading?GuideReader.Get():Pedestrians[Index].Get();
 const auto& Route=Crowd.routes[W.route];
 const double Weight=FMath::Clamp(W.speed/Route.pace,0.,1.);
 const auto GazePose=Hongdae::StreetAttention::pose(Crowd.clips[W.cycle],W.phase,Weight,
     Reading?0:Index,Crowd.time,Route.at(W.s),Reading);
 auto SampleSection=[&](const Hongdae::WalkCycle& Clip,int32 Section){
  WalkPositions.SetNumUninitialized(Clip.count);
  WalkNormals.SetNumUninitialized(Clip.count);
  Clip.sample(W.phase,[this,&Clip,&GazePose](uint32 V,double X,double Y,double Z,double NX,double NY,double NZ){
   GazePose.apply(Clip.rest(V),X,Y,Z,NX,NY,NZ);
   WalkPositions[V]=FVector(X*100.,Y*100.,Z*100.);
   WalkNormals[V]=FVector(NX,NY,NZ).GetSafeNormal(1.e-8,FVector::UpVector);
  },Weight);
  const TArray<FColor> Colors;
  if(Section==0)MakeTangents(CrowdBasis[W.cycle],WalkPositions,WalkNormals);
  else PoseTangents.Reset();
  TArray<FVector2D> UV;
  if(Initial){
   TArray<int32> Triangles;
   Triangles.Reserve(int32(Clip.triangles.size()));
   for(size_t K=0;K<Clip.triangles.size();K+=3){
    Triangles.Add(Clip.triangles[K]);Triangles.Add(Clip.triangles[K+2]);Triangles.Add(Clip.triangles[K+1]);
   }
   UV.Reserve(Clip.count);
   for(uint32 V=0;V<Clip.count;V++)UV.Emplace(Clip.uv[2*V],Clip.uv[2*V+1]);
   Mesh->CreateMeshSection(Section,WalkPositions,Triangles,WalkNormals,UV,Colors,PoseTangents,false);
  }else{
   Mesh->UpdateMeshSection(Section,WalkPositions,WalkNormals,UV,Colors,PoseTangents);
  }
 };
 SampleSection(Crowd.clips[W.cycle],0);
 if(Reading)SampleSection(StreetGear.clips[0],1);
 else if(auto* Extra=StreetGear.get(Index))SampleSection(*Extra,1);
}

void ASeoulDriver::AnimateWalkers(double Dt){
 Crowd.step(Dt,Car.x,Car.y,Car.walking?.78:2.36);
 if(GuideReader&&!Recording.enabled&&Crowd.time>=NextReadingPose){
  const FVector At=GuideReader->GetComponentLocation();
  const double D=FMath::Square(Car.x-At.X*.01)+FMath::Square(Car.y-At.Y*.01);
  if(D<18.*18.||GuideReader->WasRecentlyRendered(.25f))PoseWalker(INDEX_NONE,false);
  NextReadingPose=Crowd.time+(D<18.*18.?1./45.:1./12.);
 }
 for(int32 I=0;I<Pedestrians.Num();++I){
  auto& W=Crowd.people[I];
  auto P=Crowd.routes[W.route].at(W.s);
  const double D=FMath::Square(Car.x-P.x)+FMath::Square(Car.y-P.y);
  auto* Mesh=Pedestrians[I].Get();
  Mesh->SetWorldLocationAndRotation(FVector(P.x*100.,P.y*100.,P.z*100.),FRotator(0.,FMath::RadiansToDegrees(P.angle),0.));
  if(Recording.enabled)continue;
  W.delay-=Dt;
  if(W.delay>0)continue;
  if(D>18.*18.&&!Mesh->WasRecentlyRendered(.25f)){W.delay=.08;continue;}
  // The root tracks the pavement every tick. Distant vertex poses are
  // sampled less frequently to bound uploads on a city-length sightline.
  double Interval=D<18.*18.?1./45.:D<42.*42.?1./24.:D<80.*80.?1./12.:1./6.;
  W.delay=FMath::Max(0.,W.delay+Interval);
  PoseWalker(I,false);
 }
}
