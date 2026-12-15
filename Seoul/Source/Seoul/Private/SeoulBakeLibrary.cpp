#include "SeoulBakeLibrary.h"
#include "Engine/StaticMesh.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/Package.h"
#endif

UStaticMesh* USeoulBakeLibrary::BakeGroup(const FString& Folder,const FString& GroupName)
{
#if WITH_EDITOR
 static FString Origin;
 static TSharedPtr<FJsonObject> Doc;
 static TArray<uint8> Raw;
 if (Origin!=Folder || !Doc.IsValid())
 {
  FString Text;
  if(!FFileHelper::LoadFileToString(Text,*(Folder/TEXT("Engine.json"))) ||
     !FFileHelper::LoadFileToArray(Raw,*(Folder/TEXT("Hongdae.bin")))) return nullptr;
  auto Reader=TJsonReaderFactory<>::Create(Text);
  if(!FJsonSerializer::Deserialize(Reader,Doc)) return nullptr;
  Origin=Folder;
 }
 const FString Name=TEXT("SM_")+GroupName;
 const FString Path=TEXT("/Game/Seoul/Meshes/")+Name;
 const auto& Groups=Doc->GetObjectField(TEXT("groups"));
 const bool Woodland=GroupName.StartsWith(TEXT("Wild"));
 const int Levels=Woodland?3:1;
 UPackage* Package=CreatePackage(*Path);
 auto* Asset=NewObject<UStaticMesh>(Package,FName(*Name),RF_Public|RF_Standalone|RF_Transactional);
 Asset->InitResources();
 Asset->SetLightingGuid();
 if(Woodland) Asset->SetAutoComputeLODScreenSize(false);
 TArray<FStaticMaterial> Materials;
 for(int Level=0;Level<Levels;++Level){
 const auto& Parts=Groups->GetArrayField(Level?GroupName+FString::FromInt(Level):GroupName);
 FMeshDescription Mesh;
 FStaticMeshAttributes Attr(Mesh);
 Attr.Register();
 auto Vertices=Attr.GetVertexPositions();
 auto UVs=Attr.GetVertexInstanceUVs();
 UVs.SetNumChannels(1);
 auto SlotNames=Attr.GetPolygonGroupMaterialSlotNames();
 TMap<FVector3f,FVertexID> Index;
 for(const auto& Part:Parts)
 {
  const auto& Fields=Part->AsArray();
  const FString MatName=TEXT("M_")+Fields[0]->AsString();
  const int64 First=int64(Fields[1]->AsNumber()), Count=int64(Fields[2]->AsNumber());
  if(First<0 || Count<1 || First+60*Count>Raw.Num()) return nullptr;
  const FString Ref=TEXT("/Game/Seoul/Materials/")+MatName+TEXT(".")+MatName;
  UMaterialInterface* Mat=LoadObject<UMaterialInterface>(nullptr,*Ref);
  if(!Mat) return nullptr;
  const auto Group=Mesh.CreatePolygonGroup();
  FName Slot(*MatName);
  SlotNames[Group]=Slot;
  int32 SlotId=Materials.IndexOfByPredicate([Slot](const FStaticMaterial& M){return M.MaterialSlotName==Slot;});
  if(SlotId==INDEX_NONE)SlotId=Materials.Emplace(Mat,Slot,Slot);
  if(Woodland){
   FMeshSectionInfo Info;Info.MaterialIndex=SlotId;Info.bEnableCollision=false;
   Asset->GetSectionInfoMap().Set(Level,Group.GetValue(),Info);
   Asset->GetOriginalSectionInfoMap().Set(Level,Group.GetValue(),Info);
  }
  for(int64 i=0;i<Count;i++)
  {
   TArray<FVertexInstanceID,TInlineAllocator<3>> Corners;
   // Source faces are conventional CCW. Unreal builds clockwise faces.
   for(int32 k:{0,2,1})
   {
    float P[5];FMemory::Memcpy(P, Raw.GetData()+First+i*60+k*20, sizeof(P));
    const FVector3f Pos=FVector3f(P[0],P[1],P[2])*100.f;
    FVertexID ID;
    if(const auto* Existing=Index.Find(Pos)) ID=*Existing;
    else { ID=Mesh.CreateVertex();Vertices[ID]=Pos;Index.Add(Pos,ID); }
    const FVertexInstanceID C=Mesh.CreateVertexInstance(ID);
    UVs.Set(C,0,FVector2f(P[3],P[4]));
    Corners.Add(C);
   }
   Mesh.CreateTriangle(Group,MakeArrayView(Corners.GetData(),3));
  }
 }
 auto Sharp=Attr.GetEdgeHardnesses();
 for(FEdgeID Edge:Mesh.Edges().GetElementIDs()) Sharp[Edge]=!(Woodland||GroupName.StartsWith(TEXT("Crown"))||GroupName.StartsWith(TEXT("Wear"))||GroupName.StartsWith(TEXT("Stroll"))||GroupName.StartsWith(TEXT("Local"))||GroupName.StartsWith(TEXT("Car")));
 auto& LOD=Asset->AddSourceModel();
 LOD.BuildSettings.bRecomputeNormals=true;
 LOD.BuildSettings.bRecomputeTangents=true;
 LOD.BuildSettings.bRemoveDegenerates=true;
 LOD.BuildSettings.bGenerateLightmapUVs=false;
 LOD.BuildSettings.bUseFullPrecisionUVs=true;
 if(Woodland) LOD.ScreenSize.Default=Level==0?1.f:Level==1?.204f:.043f;
 Asset->CreateMeshDescription(Level,MoveTemp(Mesh));
 Asset->CommitMeshDescription(Level);
 }
 Asset->GetStaticMaterials()=MoveTemp(Materials);
 Asset->CreateBodySetup();
 Asset->GetBodySetup()->CollisionTraceFlag=CTF_UseComplexAsSimple;
 Asset->GetBodySetup()->bDoubleSidedGeometry=true;
 Asset->Build(false);
 FAssetRegistryModule::AssetCreated(Asset);
 Asset->MarkPackageDirty();
 return Asset;
#else
 return nullptr;
#endif
}
