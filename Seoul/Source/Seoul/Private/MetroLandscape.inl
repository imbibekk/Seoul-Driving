// Regional backdrop, intermediate street blocks and hillside tree instances.
// Included in FMetroScene. All CPU geometry calculations use projected metres.
 struct Stand {
  UInstancedStaticMeshComponent* trees[4]{};
  TMap<FIntPoint,TArray<V>> trunks;
  void clear(){for(auto* part:trees)if(part){part->ClearInstances();part->DestroyComponent();}}
 };
 TMap<FIntPoint,Stand> stands;
 static FIntPoint woodCell(P p){return {FMath::FloorToInt(p.X/24.),FMath::FloorToInt(p.Y/24.)};}
 bool trunkHit(P p,double radius)const{
  P d(radius+.62,radius+.62);
  FIntPoint firstWoodCell=cell(p-d),endCell=cell(p+d),lo=woodCell(p-d),hi=woodCell(p+d);
  for(int y=firstWoodCell.Y;y<=endCell.Y;y++)for(int x=firstWoodCell.X;x<=endCell.X;x++){
   const auto* stand=stands.Find(FIntPoint(x,y));if(!stand)continue;
   for(int j=lo.Y;j<=hi.Y;j++)for(int i=lo.X;i<=hi.X;i++)
    if(auto* list=stand->trunks.Find(FIntPoint(i,j)))for(auto stem:*list)
     if((P(stem.X,stem.Y)-p).SizeSquared()<FMath::Square(radius+stem.Z))return true;
  }
  return false;
 }
 TArray<float> regionHeights;
 bool regionalData(){
  Bytes f;if(!f.load(TEXT("basin.bin"))||f.b.Num()!=20+361*345*4)return false;
  if(f.i()!=-45000||f.i()!=-42000||f.i()!=250||f.i()!=361||f.i()!=345)return false;
  regionHeights.SetNumUninitialized(361*345);
  FMemory::Memcpy(regionHeights.GetData(),f.b.GetData()+20,361*345*4);
  return true;
 }
 double basinZ(P q)const{
  double x=FMath::Clamp((q.X+45000.)/250.,0.,359.999999),y=FMath::Clamp((q.Y+42000.)/250.,0.,343.999999);
  int idx=int(x)+361*int(y);x-=int(x);y-=int(y);
  double z=FMath::Lerp(FMath::Lerp(regionHeights[idx],regionHeights[idx+1],x),
                       FMath::Lerp(regionHeights[idx+361],regionHeights[idx+362],x),y);
  double edge=FMath::Min(FMath::Min(q.X-x0,x0+step*(nx-1)-q.X),FMath::Min(q.Y-y0,y0+step*(ny-1)-q.Y));
  double local=FMath::SmoothStep(0.,750.,edge);
  return FMath::Lerp(z-2.,terrain(q)-31.,local)-q.SizeSquared()/12742000.;
 }
 void landmarks(){
  // Indexed grids, smooth vertex normals and a common border at each change of spacing.
  Builder b(V::ZeroVector);
  auto& s=b.parts[Basin];
  TArray<double> xs,ys;
  for(int x=-45000;x<=45000;x+=x>=-21500&&x<21500?100:250)xs.Add(x);
  for(int y=-42000;y<=44000;y+=y>=-17000&&y<20000?100:250)ys.Add(y);
  // The distant terrain fallback sits only 31 m under the surface. In
  // deep tunnels it used to rise right through the asphalt. Keep all four
  // corners of each intersecting 100 m background cell below the road.
  TMap<FIntPoint,double> lower;
  for(const auto& path:levels.strips)for(const auto& v:path.samples){
   double pad=path.edge+4.;
   int west=FMath::FloorToInt((v.p.x-pad)/100.),east=FMath::CeilToInt((v.p.x+pad)/100.);
   int north=FMath::FloorToInt((v.p.y-pad)/100.),south=FMath::CeilToInt((v.p.y+pad)/100.);
   for(int a=west;a<=east;++a)for(int c=north;c<=south;++c){
    double& cap=lower.FindOrAdd(FIntPoint(100*a,100*c),v.z-12.);
    cap=FMath::Min(cap,v.z-12.);
   }
  }
  int pitch=xs.Num();
  s.ProcVertexBuffer.Reserve(pitch*ys.Num());s.ProcIndexBuffer.Reserve(pitch*ys.Num()*6);
  for(int j=0;j<ys.Num();j++)for(int i=0;i<pitch;i++){
   P q(xs[i],ys[j]);
   double z=basinZ(q),gx=(basinZ(q+P(80,0))-basinZ(q-P(80,0)))/160.,gy=(basinZ(q+P(0,80))-basinZ(q-P(0,80)))/160.;
   auto& v=s.ProcVertexBuffer.AddDefaulted_GetRef();
   if(const auto* cap=lower.Find(FIntPoint(int(q.X),int(q.Y))))z=FMath::Min(z,*cap);
   v.Position=pos(q,z)*100.;v.Normal=V(-gx,-gy,1.).GetSafeNormal();
   v.Tangent=FProcMeshTangent(V(1,0,gx).GetSafeNormal(),false);
   v.Color=FColor(uint8(FMath::Min(255.,sqrt(gx*gx+gy*gy)*388.)),uint8(FMath::Clamp(z*.392,0.,255.)),0);
   v.UV0=q/1380.;
   s.SectionLocalBox+=v.Position;
   if(i&&j){
    uint32 k=uint32(i+j*pitch),a=k-pitch-1,c=k-pitch;
    s.ProcIndexBuffer.Append({a,k,c,a,k-1,k});
   }
  }
  b.finish(owner,false);
 }
 UMaterialInstanceDynamic* surfaceMaterial(const uint8* bytes,int dim){
  UTexture2D* tex=UTexture2D::CreateTransient(dim,dim,PF_B8G8R8A8,NAME_None,TConstArrayView64<uint8>(bytes,dim*dim*4));
  if(!tex)return nullptr;
  tex->SRGB=false;tex->NeverStream=true;tex->Filter=TF_Bilinear;
  tex->AddressX=TA_Clamp;tex->AddressY=TA_Clamp;tex->UpdateResource();
  auto* mat=UMaterialInstanceDynamic::Create(owner->Palette[GroundField].Get(),owner);
  mat->SetTextureParameterValue(TEXT("Coverage"),tex);
  shadeGround(mat);
  if(groundLights.Num()>224)groundLights.RemoveAllSwap([](auto& q){return !q.IsValid();});
  groundLights.Add(mat);
  return mat;
 }
 void plantStand(FIntPoint key,Bytes& src,int n){
  P origin(key.X*K,key.Y*K);TArray<FTransform> groups[4];auto& stand=stands.Add(key);
  for(int k=0;k<n;k++){
   double x=src.get<uint16>()/32.,y=src.get<uint16>()/32.,h=src.get<uint16>()/1024.;
   int tag=src.get<uint16>(),species=tag>>15;P p=origin+P(x,y);
   double radius=h*(.084+.0031*(tag%14));
   if(courtClearing(p)||siteObstacle(p,radius*.31)||districtClear(p)||
      levels.clipsBore({p.X,p.Y},terrain(p)-.18,3.3*radius,h+.5))continue;
   V size(radius,radius,h*.1);
   if(!fitBridgeTree(p,terrain(p)-.18,radius*3.35,h+.57,size))continue;
   stand.trunks.FindOrAdd(woodCell(p)).Emplace(p.X,p.Y,radius*(species?.236:.289));
   groups[species+2*((tag>>7)&1)].Emplace(FRotator(0,tag%360,0),pos(p,terrain(p)-.18)*100.,size);
  }

  if(pilotAudit)return;
  for(int j=0;j<4;j++)if(!groups[j].IsEmpty()){
   auto* comp=NewObject<UInstancedStaticMeshComponent>(owner);
   stand.trees[j]=comp;
   const int family=j%2;
   comp->SetStaticMesh(owner->CrownMeshes[j<2?j:13+j-2]);
   comp->SetMaterialByName(family?TEXT("M_HillPine"):TEXT("M_HillOak"),crowns[family]);
   comp->SetMaterialByName(TEXT("M_Annual"),sprays[family?5:2][0]);
   comp->SetCanEverAffectNavigation(false);comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   comp->SetCullDistances(142000,184000);comp->SetCastShadow(true);
   comp->InstancingRandomSeed=1+(key.X+24)*1257+(key.Y+24)*17+j;
   comp->AddInstances(groups[j],false,false,false);comp->RegisterComponent();
  }
 }
 void distantBlock(Builder& b,Bytes& src){
  P p=src.point();double w=src.f(),depth=src.f(),h=src.f(),theta=src.f();
  int style=src.i(),design=style%8,seed=style/8;
  if(removeSiteBox(p,h))return;
  h=boxRise(p,h);
  double z=terrain(p),top=z+h;
  P u(cos(theta),sin(theta)),v(-u.Y,u.X);
  P a=p-u*(w*.5)-v*(depth*.5),d=a+u*w,c=d+v*depth,l=c-u*w;
  b.color=FColor(uint8(85*(design%4)),uint8(22+seed*21),uint8(25+(seed*67)%216));
  int m=design>=4?BusinessSkin:VillaSkin;
  auto wall=[&](P start,P end,double len){
   double bottom=FMath::Min3(z,terrain(start),terrain(end))-1.85;
   b.face(m,pos(start,bottom),pos(end,bottom),pos(end,top),pos(start,top),
    P(0,FMath::Max(1.,FMath::RoundToDouble((top-bottom)/3.3))),P(FMath::Max(1.,FMath::RoundToDouble(len/(design>=4?2.68:3.46))),0));
  };
  wall(a,d,w);wall(d,c,depth);wall(c,l,w);wall(l,a,depth);
  b.ink(h>50?0xa2a6a6:seed<3?0x518b7f:seed==3?0x97675d:seed<6?0x677482:seed==7?0xbabeb1:0x969696);
  b.face(RoofSkin,pos(a,top),pos(d,top),pos(c,top),pos(l,top));
  b.color=FColor::White;
 }
 bool middleDistance(FIntPoint k,bool treesNeeded,bool district){
  Bytes src;
  if(!corrected(src,FString::Printf(TEXT("Landscape/%d_%d.bin"),k.X,k.Y),true)||src.i()!=0x53554d31||src.i()!=k.X||src.i()!=k.Y)return false;
  int nt=src.i(),nb=src.i(),nr=src.i();
  if(nt<0||nt>15625||nb<0||nb>20000||nr<0||nr>100000||src.b.Num()!=24+262144+nt*8+28*(nb+nr))return false;
  const uint8* fields=src.b.GetData()+src.n;src.n+=262144;
  if(treesNeeded)plantStand(k,src,nt);else src.n+=nt*8;
  if(!district)return true;
  Builder b(V(k.X*K,k.Y*K,0));
  for(int y=0;y<40;y++)for(int x=0;x<40;x++){
   auto site=[&](int dx,int dy){P q(k.X*K+25*(x+dx),k.Y*K+25*(y+dy));return pos(q,riverFloor(q,terrain(q)));};
   P uv=P(25*x+12,25*y+12)/1024.;
   b.face(GroundField,site(0,0),site(1,0),site(1,1),site(0,1),uv,uv+P(25.,25.)/1024.);
  }
  for(int j=0;j<nb;j++)distantBlock(b,src);
  restoredBox(b,k);
  distantVenues(b,k,1);
  distantPiers(b,k);
  railway(b,k,false);
  for(int j=0;j<nr;j++){
   P a=src.point();double ha=src.f();P d=src.point();double hd=src.f(),w=src.f();
   P u=(d-a).GetSafeNormal(),v=P(u.Y,-u.X)*w*.5;
   V l=pos(a+v,ha+.11),r=pos(a-v,ha+.11),e=pos(d+v,hd+.11),g=pos(d-v,hd+.11);
   b.face(Road,l,e,g,r);
   b.face(Concrete,e-V(0,0,1.85),l-V(0,0,1.85),l,e);
   b.face(Concrete,r-V(0,0,1.85),g-V(0,0,1.85),g,r);
  }
  auto* field=surfaceMaterial(fields,256);if(!field)return false;
  far.Add(k,b.finish(owner,false,field));
  return src.n==src.b.Num();
 }
 struct DistantTower{P p;double z,w,d,h;};
 TMap<FIntPoint,TArray<DistantTower>> towers;
 TMap<FIntPoint,TArray<uint8>> backdrop;
 TMap<FIntPoint,UProceduralMeshComponent*> outer;
 FIntPoint lastOuter=FIntPoint(100000,100000);
 void outerRing(FIntPoint mid,int allowance=0){
  // A second crossing can interrupt the previous batch, so lastOuter
  // identifies a fully settled ring only.
  lastOuter=FIntPoint(100000,100000);
  int built=0;
  auto wanted=[&](FIntPoint k){
   int r=FMath::Max(FMath::Abs(k.X-mid.X),FMath::Abs(k.Y-mid.Y));
   return r>4&&r<=9&&available.Contains(k);
  };
  for(auto it=outer.CreateIterator();it;++it)if(!wanted(it.Key())){
   const auto k=it.Key();
   if(allowance&&!far.Contains(k)&&!tiles.Contains(k)&&
      FMath::Max(FMath::Abs(k.X-mid.X),FMath::Abs(k.Y-mid.Y))<=4)continue;
   it.Value()->ClearAllMeshSections();it.Value()->DestroyComponent();it.RemoveCurrent();
  }
  for(int j=-9;j<=9;j++)for(int i=-9;i<=9;i++){
   FIntPoint k=mid+FIntPoint(i,j);if(!wanted(k)||outer.Contains(k))continue;
   if(allowance&&built>=allowance)return;
   ++built;
   Builder b(V(k.X*K,k.Y*K,0));
   const auto& land=backdrop.FindChecked(k);
   for(int y=0;y<25;y++)for(int x=0;x<25;x++){
    auto site=[&](int dx,int dy){P q(k.X*K+40*(x+dx),k.Y*K+40*(y+dy));return pos(q,riverFloor(q,terrain(q))-.48);};
    int code=land[x+25*y];
    b.ink(code==Water?0x547080:code==Park?0x354729:0x777473);
    b.face(Heritage,site(0,0),site(1,0),site(1,1),site(0,1));
   }
   if(const auto* list=towers.Find(k)){
    for(auto& t:*list){
     double z=terrain(t.p);
     b.ink(t.h>80?0x797e83:0x898b89);
     b.box(Heritage,t.p,z-9.,t.w*.84,t.d*.84,t.h+9.);
    }
   }
   distantVenues(b,k,2);
   outer.Add(k,b.finish(owner,false));
  }
  lastOuter=mid;
 }
