#include "SeoulPlay.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

// Resolve mesh names at runtime. Editor labels are unavailable in a cooked map.
void ASeoulDriver::FindSignals(){
 SignalMeshes.SetNum(2);
 Screens.SetNum(4);
 DisplayLights.SetNum(2);
 for(TActorIterator<APointLight> It(GetWorld());It;++It){
  if(It->ActorHasTag(FName(TEXT("Glow152"))))DisplayLights[0]=It->FindComponentByClass<UPointLightComponent>();
  if(It->ActorHasTag(FName(TEXT("Glow148"))))DisplayLights[1]=It->FindComponentByClass<UPointLightComponent>();
 }
 if(!DisplayLights[0]||!DisplayLights[1])UE_LOG(LogTemp,Error,TEXT("Display fill lights missing. Import the 0.19 map."));
 for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It){
  UStaticMeshComponent* Mesh=It->GetStaticMeshComponent();
  if(!Mesh||!Mesh->GetStaticMesh())continue;
  const FString Name=Mesh->GetStaticMesh()->GetName();
  if(Name.StartsWith(TEXT("SM_Tree"))){
   const FVector Point=It->GetActorLocation();
   if(It->ActorHasTag(FName(TEXT("CityTree"))))CityTrees.Emplace(Point.X*.01,Point.Y*.01);
   if(It->ActorHasTag(FName(TEXT("EstimatedTree"))))EstimatedTrees.Emplace(Point.X*.01,Point.Y*.01);
  }
  if(Name==TEXT("SM_H1Screen"))Screens[0]=Mesh;
  if(Name==TEXT("SM_Vega151"))Screens[1]=Mesh;
  if(Name==TEXT("SM_Nine152"))Screens[2]=Mesh;
  if(Name==TEXT("SM_Scarlet148"))Screens[3]=Mesh;
  if(Name==TEXT("SM_StationSignals"))SignalMeshes[0]=Mesh;
  if(Name==TEXT("SM_PlazaSignals"))SignalMeshes[1]=Mesh;
 }
 for(int32 J=0;J<4;J++){
  if(Screens[J])PosterSlots[J]=Screens[J]->GetMaterialIndex(FName(J==3?TEXT("M_TrackAd0"):J==2?TEXT("M_NineAd0"):TEXT("M_Media0")));
  if(PosterSlots[J]==INDEX_NONE)UE_LOG(LogTemp,Error,TEXT("Yanghwa display slot %d missing"),J);
 }
 for(int32 J=0;J<9;J++){
  const FString Key=FString::Printf(TEXT("M_%s%d"),J<3?TEXT("Media"):J<6?TEXT("NineAd"):TEXT("TrackAd"),J%3);
  const FString Ref=FString::Printf(TEXT("/Game/Seoul/Materials/%s.%s"),*Key,*Key);
  UMaterialInterface* Mat=LoadObject<UMaterialInterface>(nullptr,*Ref);
  if(!Mat){UE_LOG(LogTemp,Error,TEXT("Poster missing %s"),*Ref);break;}
  Posters.Add(Mat);
 }
 UpdateDisplays();
 const TCHAR* SlotNames[]={TEXT("M_LensGreen"),TEXT("M_LensAmber"),TEXT("M_LensRed")};
 for(int32 J=0;J<2;J++){
  if(!SignalMeshes[J]){UE_LOG(LogTemp,Error,TEXT("Hongdae signal group %d missing"),J);return;}
  for(int32 K=0;K<3;K++){
   const int32 Index=SignalMeshes[J]->GetMaterialIndex(FName(SlotNames[K]));
   if(Index==INDEX_NONE){UE_LOG(LogTemp,Error,TEXT("No signal slot %s"),SlotNames[K]);return;}
   LightSlots[J][K]=Index;
  }
 }
 for(const TCHAR* Key:{TEXT("PassGreen"),TEXT("SlowGold"),TEXT("StopRed"),TEXT("LightOff")}){
  const FString Ref=FString::Printf(TEXT("/Game/Seoul/Materials/M_%s.M_%s"),Key,Key);
  UMaterialInterface* Mat=LoadObject<UMaterialInterface>(nullptr,*Ref);
  if(!Mat){UE_LOG(LogTemp,Error,TEXT("Signal material unavailable %s"),Key);return;}
  Bulbs.Add(Mat);
 }
 SignalReady=true;
 UpdateSignals();
}
void ASeoulDriver::UpdateDisplays(){
 if(Posters.Num()!=9||Screens.Num()!=4)return;
 for(int32 J=0;J<4;J++){
  const int32 FrameIndex=Displays.slide(J);
  if(FrameIndex==CurrentSlide[J]||PosterSlots[J]==INDEX_NONE||!Screens[J])continue;
  auto* Poster=Posters[(J==3?6:J==2?3:0)+FrameIndex].Get();
  Screens[J]->SetMaterial(PosterSlots[J],Poster);
  if(Screens[J]->GetMaterial(PosterSlots[J])==Poster){
   if(J>=2&&DisplayLights[J-2]){
    const auto& Tint=Hongdae::StreetMedia::spill[J-2][FrameIndex];
    DisplayLights[J-2]->SetLightColor(FLinearColor::FromSRGBColor(FColor(Tint.red,Tint.green,Tint.blue)));
   }
   CurrentSlide[J]=FrameIndex;
   SlidesSeen[J]|=uint8(1u<<FrameIndex);
  }
 }
}
void ASeoulDriver::UpdateSignals(){
 if(!SignalReady)return;
 for(int32 J=0;J<2;J++){
  const int32 Active=int32(Lights.state(J));
  if(LastColours[J]==Active)continue;
  LastColours[J]=Active;
  bool Matched=true;
  for(int32 K=0;K<3;++K){
   auto* Material=Bulbs[Active==K?K:3].Get();
   SignalMeshes[J]->SetMaterial(LightSlots[J][K],Material);
   Matched=Matched&&SignalMeshes[J]->GetMaterial(LightSlots[J][K])==Material;
  }
  if(Matched)SignalPhases[J]|=uint8(1u<<Active);
 }
}


void ASeoulDriver::AddCarLamps(){
 if(!SignalReady)return;
 for(int32 Index=0;Index<=Movers.Num();++Index){
  const bool Player=Index==Movers.Num();
  const bool Bus=!Player&&Fleet[Index].bus();
  UStaticMeshComponent* Vehicle=Player?Sedan.Get():Movers[Index].Get();
  const int32 Plate=Vehicle->GetMaterialIndex(FName(TEXT("M_Plate20")));
  const FString Path=FString::Printf(TEXT("/Game/Seoul/Materials/M_Plate%02d.M_Plate%02d"),Index,Index);
  auto* Registration=LoadObject<UMaterialInterface>(nullptr,*Path);
  if(Plate<0||!Registration){SignalReady=false;UE_LOG(LogTemp,Error,TEXT("Missing plate %d"),Index);return;}
  Vehicle->SetMaterial(Plate,Registration);
  const int32 Slot=Vehicle->GetMaterialIndex(Bus?FName(TEXT("M_Rear")):FName(TEXT("M_Diode")));
  BrakeIndices.Add(Slot);
  TailMaterials.Add(Slot>=0?Vehicle->GetMaterial(Slot):nullptr);
  Braking.Add(false);
  // Headlamps are mounted on the body so both pitch and steering carry through.
  if(Player||Bus){
   for(int32 Side:{-1,1}){
    auto* Lamp=NewObject<USpotLightComponent>(this);
    Lamp->SetupAttachment(Vehicle);
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetRelativeLocation(FVector(Bus?543.:239.,Side*(Bus?85.:53.),Bus?72.:63.));
    Lamp->SetRelativeRotation(FRotator(-7.5,Side*3.5,0.));
    Lamp->SetLightColor(FLinearColor(.82f,.91f,1.f));
    Lamp->SetIntensityUnits(ELightUnits::Lumens);
    Lamp->SetIntensity(Bus?1080.f:875.f);
    Lamp->SetAttenuationRadius(2350.f);
    Lamp->SetInnerConeAngle(12.f);
    Lamp->SetOuterConeAngle(24.f);
    Lamp->SetCastShadows(Player);
    Lamp->RegisterComponent();
   }
  }
  auto* Glow=NewObject<UPointLightComponent>(this);
  Glow->SetupAttachment(Vehicle);
  Glow->SetMobility(EComponentMobility::Movable);
  Glow->SetRelativeLocation(FVector(Bus?-555.:-256.,0.,72.));
  Glow->SetLightColor(FLinearColor(1.f,.025f,.009f));
  Glow->SetIntensityUnits(ELightUnits::Lumens);
  Glow->SetIntensity(57.f);
  Glow->SetAttenuationRadius(216.f);
  Glow->SetCastShadows(false);
  Glow->SetVisibility(false);
  Glow->RegisterComponent();
  BrakeLights.Add(Glow);
 }
}
void ASeoulDriver::SetBrakes(int32 Index,bool On){
 if(!SignalReady||!Braking.IsValidIndex(Index)||Braking[Index]==On)return;
 Braking[Index]=On;
 BrakeLights[Index]->SetVisibility(On);
 const int32 Slot=BrakeIndices[Index];
 if(Slot<0)return;
 UStaticMeshComponent* Vehicle=Index==Movers.Num()?Sedan.Get():Movers[Index].Get();
 Vehicle->SetMaterial(Slot,On?Bulbs[2].Get():TailMaterials[Index].Get());
 if(Inspection.enabled&&On&&BrakeLights[Index]->IsVisible()&&Vehicle->GetMaterial(Slot)==Bulbs[2].Get()){
  if(Index==Movers.Num())SawDriverBrake=true;
  else SawTrafficBrake=true;
 }
}
