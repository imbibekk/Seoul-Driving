// The procedural body keeps its topology and UVs. A separate section carries
// both shoes. Its rigid frame comes from the final pose, after terrain blending.
struct Pair {
 struct Side {
  SeoulShoes::Binding rig;
  SeoulShoes::Shoe mesh;
  SeoulShoes::Pose frame;
  SeoulShoes::Landing tap;
  UDecalComponent* contact=nullptr;
 };
 Side both[2];
 int colour=-1;
 void show(bool active){for(auto& s:both)if(s.contact)s.contact->SetVisibility(active);}
};
SeoulShoes::PavementSound sidewalkAudio;
Pair playerPair;
TArray<V> shoeXYZ,shoeN;
bool oldFeet=false;
void contactPair(Pair& pair,UProceduralMeshComponent* parent,UMaterialInterface* shade){
 if(oldFeet)return;
 // SpawnDecalAttached first checks bReceivesDecals on the attachment target.
 // Keep it enabled until all contact patches have been attached.
 parent->SetReceivesDecals(true);
 for(auto& s:pair.both){
  auto* d=UGameplayStatics::SpawnDecalAttached(shade,V(6.5,9.4,19.4),parent,NAME_None,V::ZeroVector,FRotator(-90.,0.,0.));
  if(d){d->SetFadeScreenSize(.0025f);d->SetVisibility(false);s.contact=d;}
 }
 parent->SetReceivesDecals(false);
}
void footwear(Pair& pair,UProceduralMeshComponent* model,const Hongdae::WalkCycle& rest,int seed,bool make,double slope,double bank){
 if(oldFeet)return;
 using Pt=SeoulShoes::Point;
 auto vec=[](Pt p){return V(p.x,p.y,p.z);};
 auto get=[&](uint32_t i){V q=positions[i];return Pt{q.X,q.Y,q.Z};};
 auto put=[&](uint32_t i,Pt p){positions[i]=vec(p);};
 TArray<int32> index;TArray<FColor> colour;
 TArray<P> uv;TArray<FProcMeshTangent> none;
 shoeXYZ.Reset();shoeN.Reset();
 if(make){
  // Actor copies such as passengers may share an outfit but never a decal.
  for(auto& s:pair.both)if(s.contact&&s.contact->GetAttachParent()!=model)s.contact=nullptr;
  int dyeIndex=(seed*5+3)%8;
  for(int k=0;k<2;k++){
   auto& s=pair.both[k];int side=k?1:-1;
   if(!s.rig.bind(rest,side)){
    UE_LOG(LogTemp,Error,TEXT("LAST_FAILED %u %d"),rest.model,k);
    pair.colour=-1;return;
   }
   s.mesh.build(s.rig,dyeIndex,side);
  }
  pair.colour=dyeIndex;
  auto* upper=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_StreetShoe.M_StreetShoe"));
  if(!upper){UE_LOG(LogTemp,Error,TEXT("SHOE_MATERIAL_MISSING"));return;}
  model->SetMaterial(2,upper);
 }
 if(pair.colour<0)return;
 for(auto& s:pair.both){
  s.frame=s.rig.solve(get,slope,bank);
  s.mesh.contact(s.frame,slope,bank);
  s.rig.dress(s.frame,get,put);
  if(make){
   int base=shoeXYZ.Num();
   for(int i:s.mesh.indices)index.Add(base+i);
   for(const auto& v:s.mesh.verts){
    uint32_t rgb=v.rgb;
    FColor dye=FLinearColor::FromSRGBColor(FColor((rgb>>16)&255,(rgb>>8)&255,rgb&255)).ToFColor(false);
    colour.Add(dye);uv.Emplace(v.s,v.t);
   }
  }
  for(const auto& v:s.mesh.verts){
   shoeXYZ.Add(vec(s.frame.at(v.p)));
   shoeN.Add(vec(s.frame.direction(v.n)));
  }
  if(s.contact){
   V pivot=vec(s.frame.centre);
   pivot.Z-=4.35;
   auto u=s.frame.u;
   s.contact->SetRelativeLocationAndRotation(pivot,FRotator(-90.,FMath::RadiansToDegrees(atan2(u.y,u.x)),0.));
  }
 }
 if(make)model->CreateMeshSection(2,shoeXYZ,index,shoeN,uv,colour,none,false);
 else model->UpdateMeshSection(2,shoeXYZ,shoeN,uv,colour,none);
}
