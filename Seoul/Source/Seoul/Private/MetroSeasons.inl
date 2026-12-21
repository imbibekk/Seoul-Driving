// FMetroScene owns the timeline. Actor's reflected arrays keep assets resident while tiles turn over.
struct Outing {int at;const TCHAR* title;const TCHAR* road;const TCHAR* district;P point;int species;};
const Outing outings[8]={
 #include "MetroVisits.inl"
};
TArray<SeoulSeasons::Frame> snowYear;
UMaterialInstanceDynamic* sprays[11][3]{};
UMaterialInstanceDynamic* crowns[2]{};
UMaterialInstanceDynamic* timberSkin=nullptr;
UMaterialInstanceDynamic* trailSkin=nullptr;
UMaterialInstanceDynamic* snowRoof=nullptr;
UMaterialInstanceDynamic* winterBasin=nullptr;
double blanket=0,turning=0,bareTrees=0,snowDepth=0;
int previousDay=-2,seasonPick=0;
bool seasonMenu=false;
void seasonSkin(UMaterialInstanceDynamic* m){
 m->SetScalarParameterValue(TEXT("Frost"),blanket);
 m->SetScalarParameterValue(TEXT("Gold"),turning);
 m->SetScalarParameterValue(TEXT("Bare"),bareTrees);
}
void cycleYear(bool force=false){
 if(snowYear.IsEmpty()||!snowRoof)return;
 double depth=dateIndex<0?0.:snowYear[dateIndex].depth(car.x,car.y);
 if(!force&&previousDay==dateIndex&&FMath::Abs(depth-snowDepth)<.0007)return;
 previousDay=dateIndex;snowDepth=depth;blanket=SeoulSeasons::frost(depth);
 auto forest=SeoulSeasons::Leaves::at(dateIndex,2);
 turning=forest.gold*forest.cover;bareTrees=1.-forest.cover;
 for(auto* mat:{timberSkin,trailSkin,winterBasin,snowRoof,crowns[0],crowns[1]})seasonSkin(mat);
 for(auto* mat:dimmers)mat->SetScalarParameterValue(TEXT("Frost"),blanket);
 for(auto& ref:groundLights)if(auto* mat=ref.Get())seasonSkin(mat);
 FLinearColor wind=FLinearColor::Black;
 if(dateIndex>=0){auto& r=archive[dateIndex];wind=FLinearColor(r.east(),r.south(),0.,1.);}
 for(int j=0;j<11;j++){
  auto l=SeoulSeasons::Leaves::at(dateIndex,j);
  for(auto* m:sprays[j]){
   m->SetScalarParameterValue(TEXT("Cover"),l.cover);m->SetScalarParameterValue(TEXT("Age"),l.age);
   m->SetScalarParameterValue(TEXT("Gold"),l.gold);m->SetScalarParameterValue(TEXT("Flower"),l.flower);
   m->SetScalarParameterValue(TEXT("Frost"),blanket);m->SetVectorParameterValue(TEXT("Wind"),wind);
  }
 }
}
bool seasonsData(){
 Bytes file;if(!file.load(TEXT("depth.bin"))||file.i()!=0x53454131||file.i()!=8784||file.b.Num()!=8+8784*48)return false;
 snowYear.SetNumUninitialized(8784);
 FMemory::Memcpy(snowYear.GetData(),file.b.GetData()+8,8784*48);
 const TCHAR* variants[]={TEXT("TreeGinkgo0"),TEXT("TreePlane0"),TEXT("TreeZelkova0"),TEXT("TreeZelkova1"),TEXT("TreeBroadleaf0"),TEXT("RedPine"),TEXT("TreeBroadleaf0"),TEXT("TreeBroadleaf0"),TEXT("TreeBroadleaf0"),TEXT("TreePlane1"),TEXT("TreeZelkova1")};
 for(auto* name:variants){
  auto path=FString::Printf(TEXT("/Game/Seoul/Meshes/SM_%s.SM_%s"),name,name);
  auto* mesh=LoadObject<UStaticMesh>(nullptr,*path);
  if(!mesh)return false;
  owner->CrownMeshes.Add(mesh);
 }
 for(auto* typeName:{TEXT("WildOakB"),TEXT("WildPineB"),TEXT("Underwood")}){
  auto meshRef=FString::Printf(TEXT("/Game/Seoul/Meshes/SM_%s.SM_%s"),typeName,typeName);
  auto* mesh=LoadObject<UStaticMesh>(nullptr,*meshRef);
  if(!mesh)return false;
  owner->CrownMeshes.Add(mesh);
 }
 if(!readAvenue()||owner->CrownMeshes.Num()!=16)return false;
 if(treeChecks)for(const TCHAR* prefix:{TEXT("Lift"),TEXT("Edge"),TEXT("Narrow")})for(auto* variant:variants){
  auto ref=FString::Printf(TEXT("/Game/Seoul/Meshes/SM_Avenue%s%s.SM_Avenue%s%s"),prefix,variant,prefix,variant);
  auto* mesh=LoadObject<UStaticMesh>(nullptr,*ref);
  if(!mesh)return false;
  owner->CrownMeshes.Add(mesh);
 }
 auto resident=[&](UMaterialInterface* source)->UMaterialInstanceDynamic*{
  if(!source)return nullptr;
  auto* m=UMaterialInstanceDynamic::Create(source,owner);owner->Palette.Add(m);return m;
 };
 winterBasin=resident(owner->Palette[Basin]);snowRoof=resident(owner->Palette[RoofSkin]);
 timberSkin=resident(owner->Palette[TimberWalk]);
 if(!timberSkin)return false;
 owner->Palette[TimberWalk]=timberSkin;
 trailSkin=resident(owner->Palette[ParkTrail]);
 if(!winterBasin||!snowRoof||!trailSkin)return false;
 owner->Palette[ParkTrail]=trailSkin;
 owner->Palette[Basin]=winterBasin;owner->Palette[RoofSkin]=snowRoof;
 for(int i=0;i<2;i++){
  auto* mesh=owner->CrownMeshes[i].Get();
  int slot=mesh->GetMaterialIndex(i?TEXT("M_HillPine"):TEXT("M_HillOak"));
  // With a cooked Mac build and NullRHI, Unreal loads the mesh and
  // slots without resident render buffers. Validate every visible LOD
  // when rendering. The traffic batch still needs the material slots.
  const int lods=mesh->GetNumLODs();
  const bool noBuffers=lods==0&&!FApp::CanEverRender()&&FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
  if(slot<0||(lods!=3&&!noBuffers)){
   UE_LOG(LogTemp,Error,TEXT("SEASON_MESH_BAD mesh=%d slot=%d lods=%d render=%d"),i,slot,lods,int(FApp::CanEverRender()));
   return false;
  }
  crowns[i]=resident(mesh->GetMaterial(slot));if(!crowns[i])return false;
 }
 auto* material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Annual.M_Annual"));
 const uint32 hue[]={0xffc016,0xca742c,0xde5624,0xc53619,0xf19725,0x307b3e,0xdf6d1b,0xe2a326,0xc58717,0xe7240e,0xf39c1b};
 for(int j=0;j<11;j++)for(int n=0;n<3;n++){
  auto* m=resident(material);if(!m)return false;
  sprays[j][n]=m;
  m->SetScalarParameterValue(TEXT("Pine"),j==5?1.f:0.f);m->SetScalarParameterValue(TEXT("Value"),n==0?.90f:n==1?.57f:1.20f);
  m->SetVectorParameterValue(TEXT("AutumnTint"),FLinearColor::FromSRGBColor(FColor(0xff000000u|hue[j])));
  m->SetVectorParameterValue(TEXT("FlowerTint"),j==3?FLinearColor(.99,.626,.761):j==7?FLinearColor(.71,.23,.51):FLinearColor(.95,.936,.788));
 }
 cycleYear(true);
 if(checking){UE_LOG(LogTemp,Display,TEXT("SEASON_DATA 8784 24 11"));}
 return true;
}
void streetForest(Tile& t,FIntPoint k,TArray<FTransform> (&batches)[11],TArray<FTransform> (&avenue)[33]){
 const FName slots[]={TEXT("M_Bud"),TEXT("M_Shade"),TEXT("M_Sun")};
 for(int which=0;which<44;which++){
  const int i=which%11;
  auto& group=which<11?batches[which]:avenue[which-11];
  if(group.IsEmpty())continue;
  auto* comp=NewObject<UInstancedStaticMeshComponent>(owner);
  comp->SetStaticMesh(owner->CrownMeshes[which<11?i+2:16+which-11]);
  comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);comp->SetCanEverAffectNavigation(false);
  comp->SetCullDistances(24500,36500);comp->SetCastShadow(true);
  comp->InstancingRandomSeed=1+(k.X+24)*1257+(k.Y+24)*17+i;
  if(i==5)comp->SetMaterialByName(TEXT("M_Annual"),sprays[i][0]);
  else for(int j=0;j<3;j++)comp->SetMaterialByName(slots[j],sprays[i][j]);
  comp->AddInstances(group,false,false,false);comp->RegisterComponent();t.planted[which<11?i:which+1]=comp;
 }
}
bool takeTrip(int index){
 if(job.live()||routing()||withBus||onBoat||riding||onTrain||bayIndex>=0)return false;
 if(year25){switchYear(false);autoHour=false;demand=PulseDemand{};}
 const auto& visitRecord=outings[index];
 int district=0;for(int j=0;j<25;j++)if(stops[j].name==visitRecord.district)district=j;
 bool fromAbove=aerial;aerial=false;
 if(!jump(visitRecord.point,district)){aerial=fromAbove;return false;}
 setHour(visitRecord.at);bustle(0);footfall(0);camera(0);return true;
}
