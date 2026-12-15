struct GripCycle{
 Hongdae::WalkCycle clip;
 float hand[33][3]{};
};
GripCycle rainCycles[3];
int rainIndex[8]={-1,-1,-1,-1,-1,-1,-1,-1};
bool sharingRain=false;
bool rainGait(){
 Bytes src;if(!src.load(TEXT("rainwalk.bin")))return false;
 Hongdae::WalkReader reader{src.b.GetData(),size_t(src.b.Num())};
 uint32 key,n;
 if(!reader.take(key)||key!=0x554d4231||!reader.take(n)||n!=3)return false;
 for(int k=0;k<3;k++){
  auto& g=rainCycles[k];
  if(!g.clip.read(reader)||!reader.take(g.hand))return false;
  bool same=false;
  for(const auto& clip:people.clips)if(clip.model==g.clip.model&&clip.triangles==g.clip.triangles&&clip.uv==g.clip.uv)same=true;
  if(!same||rainIndex[g.clip.model]!=-1)return false;
  rainIndex[g.clip.model]=k;
 }
 if(reader.left)return false;
 auto* parasol=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Seoul/Meshes/SM_Umbrella.SM_Umbrella"));
 auto* cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Canopy.M_Canopy"));
 auto* clear=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Vinyl.M_Vinyl"));
 auto* shadow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_ContactShade.M_ContactShade"));
 if(!parasol||!cloth||!clear||!shadow)return false;
 const FLinearColor hues[]={{.034,.057,.105},{.326,.048,.052},{.735,.64,.419},{.086,.191,.216},{.073,.07,.095},{.494,.21,.073},{.193,.131,.205},{.094,.28,.163}};
 int count=0;
 for(auto* group:{&commuters,&walkers})for(auto& p:*group){
  p.mesh->SetReceivesDecals(!oldFeet);
  auto* patch=UGameplayStatics::SpawnDecalAttached(shadow,V(10.,41.,57.),p.mesh,NAME_None,V::ZeroVector,FRotator(-90.,0.,0.));
  if(patch){patch->SetFadeScreenSize(.012f);patch->SetVisibility(false);p.shadow=patch;}
  contactPair(p.pair,p.mesh,shadow);
  auto& clip=people.clips[people.people[p.outfit].cycle];
  p.grip=rainIndex[clip.model];
  if(p.grip<0)continue;
  auto* m=NewObject<UStaticMeshComponent>(owner);
  m->SetStaticMesh(parasol);m->SetCanEverAffectNavigation(false);m->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  m->SetReceivesDecals(false);m->SetupAttachment(p.mesh);
  if(count%5==3)m->SetMaterialByName(TEXT("M_Canopy"),clear);
  else{
   auto* nylon=UMaterialInstanceDynamic::Create(cloth,owner);
   nylon->SetVectorParameterValue(TEXT("Shell"),hues[(count*5+2)%8]);
   m->SetMaterialByName(TEXT("M_Canopy"),nylon);
  }
  m->SetVisibility(false);m->RegisterComponent();p.umbrella=m;count++;
 }
 if(checking){UE_LOG(LogTemp,Display,TEXT("WEATHER_RIGS %d"),count);}
 return count>0;
}
void placeCover(Local& p,const Hongdae::StreetAttention& gaze){
 auto& g=rainCycles[p.grip];
 double t=(p.phase-floor(p.phase))*32.;
 int a=int(t)%32,b=(a+1)%32;
 auto joint=[&](int j){return FMath::Lerp(double(g.hand[32][j]),FMath::Lerp(double(g.hand[a][j]),double(g.hand[b][j]),t-floor(t)),p.blend);};
 double x=joint(0),y=joint(1),z=joint(2),gripX=1.,gripY=0.,nz=0.;
 gaze.apply(g.hand[32][2],x,y,z,gripX,gripY,nz);
 V at(x,y,z);
 V axis(-.189+.015*sin(t*.19635),-.128,g.clip.stature+.314-g.hand[32][2]);
 auto rotation=FQuat::FindBetweenNormals(V::UpVector,axis.GetSafeNormal());
 double span=.914+.03*(p.outfit%4);
 p.umbrella->SetRelativeTransform(FTransform(rotation,at*100.,V(span,span,axis.Size())));
}
void covers(bool wet){
 if(wet==sharingRain)return;
 sharingRain=wet;
 for(auto* set:{&walkers,&commuters})for(auto& p:*set)if(p.umbrella){
  if(p.live)pose(p,false);
  p.umbrella->SetVisibility(wet&&p.live);
 }
}
