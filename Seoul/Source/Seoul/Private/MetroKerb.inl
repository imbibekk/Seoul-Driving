// Parking records belong to the same 1 km cells as the road below them.
struct Bay{P at,axis;P side()const{return P(-axis.Y,axis.X);}};
Bay parking[25];
bool earlierKerb=false;
struct ShowCar {UStaticMeshComponent* mesh=nullptr;UMaterialInstanceDynamic* finish=nullptr;int colour=-1,plate=-1,model=0;};
TArray<ShowCar> stillCars;
P lastParking=P(1.e8,1.e8);
int visibleCars=0;
bool kerbData(){
 Bytes f;
 if(!f.load(TEXT("kerb.bin"))||f.i()!=0x504b5231||f.i()!=25||f.b.Num()!=408)return false;
 for(auto& bay:parking){
  bay.at=f.point();bay.axis=f.point();
  if(!available.Contains(cell(bay.at))||FMath::Abs(1.-bay.axis.SizeSquared())>.0001)return false;
 }
 if(earlierKerb)return true;
 auto* shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Seoul/Meshes/SM_CarWhite.SM_CarWhite"));
 auto* paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_KerbPaint.M_KerbPaint"));
 auto* parkLens=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_BrakeLens.M_BrakeLens"));
 auto* trim=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Silver.M_Silver"));
 if(!paint||!shape||!parkLens||!trim)return false;
 owner->ParkBase=shape;owner->ParkLenses.Add(parkLens);owner->ParkLenses.Add(trim);
 for(int i=0;i<96;i++){
  ShowCar& vehicle=stillCars.AddDefaulted_GetRef();
  auto* body=NewObject<UStaticMeshComponent>(owner);
  vehicle.mesh=body;
  body->SetStaticMesh(shape);body->SetCanEverAffectNavigation(false);body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  int slot=body->GetMaterialIndex(TEXT("M_CarWhite")),tail=body->GetMaterialIndex(TEXT("M_Diode")),led=body->GetMaterialIndex(TEXT("M_LED"));
  vehicle.plate=body->GetMaterialIndex(TEXT("M_Plate20"));
  if(slot<0||vehicle.plate<0||tail<0||led<0){
   UE_LOG(LogTemp,Error,TEXT("KERB_MATERIAL slots %d %d %d %d"),slot,vehicle.plate,tail,led);return false;
  }
  vehicle.finish=UMaterialInstanceDynamic::Create(paint,owner);
  owner->ParkPaint.Add(vehicle.finish);
  body->SetMaterial(slot,vehicle.finish);body->SetMaterial(tail,parkLens);body->SetMaterial(led,trim);
  body->SetVisibility(false);body->RegisterComponent();shadeMotor(body);
 }
 return true;
}
void kerbMarks(Builder& b,P at,P axis,bool target){
 P side(-axis.Y,axis.X);
 auto quad=[&](double x,double y,double w,double d,uint32 colour,double lift){
  auto point=[&](double u,double v){P p=at+axis*u+side*v;return pos(p,terrain(p)+lift);};
  b.ink(colour);b.face(Heritage,point(x,y),point(x+w,y),point(x+w,y+d),point(x,y+d));
 };
 double length=target?3.52:2.83,half=target?1.37:1.19;
 uint32 colour=target?0x79daba:0xe4e1cf;
 for(int j=-4;j<4;j++){
  double d=length*.25;
  auto paving=[&](double x,double y){P p=at+axis*x+side*y;return pos(p,terrain(p)+.112);};
  b.color=FColor::White;
  b.face(Road,paving(j*d,-half),paving((j+1)*d,-half),paving((j+1)*d,half),paving(j*d,half),P(j*d*.238,0.),P((j+1)*d*.238,half*.476));
 }
 for(double s:{-1.,1.}){
  quad(-length,s*half-.036,2*length,.072,colour,.132);
  quad(s*length-.04,-half,.08,2.*half,colour,.133);
  if(target)for(double sign:{-1.,1.}){
   double x=sign>0?length-.74:-length;
   quad(x,s*half-.071,.74,.142,0xfff9dc,.142);
  }
 }
 if(!target){
  for(double edge:{-1.,1.})for(double wheel:{-1.,1.}){
   quad(wheel*1.38-.44,edge*.774-.142,.88,.284,0x232426,.126);
  }
 }else{
  // A stencilled parking glyph at the end, clear of the steering guide.
  quad(-3.02,-.17,.4,.071,0xd7e3d6,.138);
  quad(-2.68,-.12,.064,.264,0xd7e3d6,.138);
  quad(-2.86,.09,.183,.06,0xd7e3d6,.138);
  quad(-2.87,-.12,.061,.264,0xd7e3d6,.138);
  for(int k=-3;k<=4;k++)quad(k*.69-.16,-.025,.32,.05,0x9fd2cb,.137);
  for(double x:{-3.19,2.94})quad(x,-.31,.043,.62,0xc0e7db,.137);
 }
 b.color=FColor::White;
}
bool kerbTile(Tile& tile,FIntPoint key,Builder& b){
 if(earlierKerb)return true;
 Bytes f;if(!f.load(FString::Printf(TEXT("Kerb/%d_%d.bin"),key.X,key.Y))||f.i()!=0x4b524231)return false;
 int n=f.i();if(n<0||n>5000||8+n*28!=f.b.Num())return false;
 for(int k=0;k<n;k++){
  KerbCar& q=tile.stationary.AddDefaulted_GetRef();
  q.at=f.point();q.axis=f.point();q.colour=f.i();q.plate=f.i();q.special=f.i();
  if(cell(q.at)!=key||FMath::Abs(1.-q.axis.SizeSquared())>.001||q.colour<0||q.colour>7||q.plate<0||q.plate>18||q.special<0||q.special>2)return false;
  tile.stationaryGrid.FindOrAdd(tile.bin(q.at)).Add(k);
  kerbMarks(b,q.at,q.axis,false);
 }
 for(auto& bay:parking)if(cell(bay.at)==key)kerbMarks(b,bay.at,bay.axis,true);
 return true;
}
bool blockedByCar(const Tile& tile,P p,double radius)const{
 if(!tile.stationary.Num())return false;
 double w=radius+2.65;
 FIntPoint lo=tile.bin(p-P(w,w)),hi=tile.bin(p+P(w,w));
 for(int j=lo.Y;j<=hi.Y;++j)for(int i=lo.X;i<=hi.X;++i){
  if(const auto* ids=tile.stationaryGrid.Find(FIntPoint(i,j)))for(int k:*ids){
   const KerbCar& q=tile.stationary[k];P d=p-q.at;
   auto model=CityFleet::chassis[CityFleet::parked(q.at.X,q.at.Y)];
   if(std::hypot(FMath::Max(0.,FMath::Abs(q.axis|d)-model.length),FMath::Max(0.,FMath::Abs(cross(q.axis,d))-model.width))<radius)return true;
  }
 }
 return false;
}
void showKerb(P posn){
 if(earlierKerb||(posn-lastParking).SizeSquared()<19.*19.)return;
 lastParking=posn;
 struct Near{const KerbCar* vehicle;double distance;};
 TArray<Near> sorted;
 for(auto& kv:tiles){
  const auto& tile=kv.Value;if((tile.origin+P(500,500)-posn).GetAbsMax()>699)continue;
  for(const auto& q:tile.stationary){
   double d=(q.at-posn).SizeSquared();if(d<181.*181.)sorted.Add({&q,d});
  }
 }
 sorted.Sort([](const Near& a,const Near& b){return a.distance<b.distance;});
 visibleCars=FMath::Min(stillCars.Num(),sorted.Num());
 for(int k=0;k<stillCars.Num();k++){
  ShowCar& carSlot=stillCars[k];auto* m=carSlot.mesh;
  if(k>=visibleCars){m->SetVisibility(false,true);continue;}
  const auto& q=*sorted[k].vehicle;
  int model=CityFleet::parked(q.at.X,q.at.Y);
  if(carSlot.model!=model){
   carSlot.model=model;carSlot.colour=-1;
   m->EmptyOverrideMaterials();
   m->SetStaticMesh(model?owner->FleetAssets[model*3].Get():owner->ParkBase.Get());
   if(!model)m->SetMaterialByName(TEXT("M_CarWhite"),carSlot.finish);
   carSlot.plate=m->GetMaterialIndex(TEXT("M_Plate20"));
   m->SetMaterialByName(TEXT("M_Diode"),owner->ParkLenses[0]);
   m->SetMaterialByName(TEXT("M_LED"),owner->ParkLenses[1]);
  }
  if(model&&carSlot.colour!=q.colour){
   applyFinish(m,q.colour);carSlot.colour=q.colour;
  }else if(carSlot.colour!=q.colour){
   carSlot.finish->SetVectorParameterValue(TEXT("Lacquer"),paintTint(q.colour));carSlot.colour=q.colour;
  }
  // Existing fictional private plate textures are reused, independent of camera distance.
  static const int plates[]={0,1,3,6,7,9,11,12,14,15,16,18};
  int n=plates[q.plate%12];
  FString tag=FString::Printf(TEXT("/Game/Seoul/Materials/M_Plate%02d.M_Plate%02d"),n,n);
  if(auto* reg=LoadObject<UMaterialInterface>(nullptr,*tag))m->SetMaterial(carSlot.plate,reg);
  P v(-q.axis.Y,q.axis.X);
  auto angle=[&](P direction){return FMath::RadiansToDegrees(atan((terrain(q.at+direction)-terrain(q.at-direction))*.5));};
  m->SetWorldLocationAndRotation(pos(q.at,terrain(q.at)+.132)*100.,FRotator(angle(q.axis),FMath::RadiansToDegrees(atan2(q.axis.Y,q.axis.X)),-angle(v)));
  m->SetVisibility(true,true);
 }
}
