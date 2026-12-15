#include "MetroDriver.h"
#include "Footwear.h"
#include "SidewalkRepair.h"
#include "ShoeSound.h"
#include "TrailDeck.h"
#include "CoffeePlan.h"
#include "CoachDuty.h"
#include "CityBicycle.h"
#include "SeoulTaxi.h"
#include "SeoulFacade.h"
#include "UrbanSpan.h"
#include "Kerbside.h"
#include "CityFleet.h"
#include "CitySuspension.h"
#include "SeoulWeather.h"
#include "SeoulSeasons.h"
#include "Misc/ScopeExit.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SpotLightComponent.h"
#include "StreetMotion.h"
#include "CityRoutes.h"
#include "CityBus.h"
#include "ElevatedRail.h"
#include "Courier.h"
#include "TrailStride.h"
#include "HanBoat.h"
#include "Boulevard.h"
#include "Algo/BinarySearch.h"
#include "CityShift.h"
#include "CitySound.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "StreetTangents.h"
#include "StreetWear.h"
#include "StreetAttention.h"
#include "Crosswalk.h"
#include "SejongWalk.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"

namespace Metro {
using V=FVector;
using P=FVector2D;
constexpr double K=1000.;
FIntPoint cell(P p){return {FMath::FloorToInt(p.X/K),FMath::FloorToInt(p.Y/K)};}
FString path(const FString& f){return FPaths::ProjectContentDir()/TEXT("Metro")/f;}
V pos(P p,double h){return V(p.X,p.Y,h);}
double cross(P a,P b){return a.X*b.Y-a.Y*b.X;}
double project(P p,P a,P d){return FMath::Clamp(((p-a)|d)/FMath::Max(1.e-8,d.SizeSquared()),0.,1.);}
struct Bytes{
 TArray<uint8> b; int n=0;
 bool load(const FString& f,bool zipped=false){
  if(!zipped)return FFileHelper::LoadFileToArray(b,*path(f));
  TArray<uint8> src;
  if(!FFileHelper::LoadFileToArray(src,*path(f))||src.Num()<8)return false;
  int sz;FMemory::Memcpy(&sz,src.GetData(),4);if(sz<50000||sz>32000000)return false;
  b.SetNumUninitialized(sz);
  return FCompression::UncompressMemory(NAME_Zlib,b.GetData(),sz,src.GetData()+4,src.Num()-4);
 }
 template<class T> T get(){T v{};if(n+int(sizeof(T))<=b.Num()){FMemory::Memcpy(&v,b.GetData()+n,sizeof(T));n+=sizeof(T);}else n=b.Num()+1;return v;}
 int i(){return get<int>();}float f(){return get<float>();}
 P point(){double x=f();double y=f();return P(x,y);}
};
enum Mat{Ground,Park,Water,Road,Paint,Gold,Brick,Office,Shops,Roof,Concrete,Metal,Bark,Leaves,Signal,Glass,Clay,Light,Floor,Red,Moss,Slate,Tan,Hangul,Acrylic,Heritage,MetalTint,Curtain,Housing,Retail,PanelGlass,Masonry,Cement,GreenLight,Rubber,Displays,VillaSkin,BusinessSkin,GroundField,RoofSkin,Basin,TowerGlass,RedLight,AmberLight,Floodlit,BrakeLamp,RearDiode,AtriumPane,AtriumFinish,KyoboRibbon,CornerType,PalaceStone,ServiceLED,ServiceDecal,Wake,Boulevard,Wayfinding,SeoulFront,BlockPaint,Gable,ParkTrail,TimberWalk,CoffeeRoom,GwangSky,GwangText,CivicStone,Count};
const TCHAR* names[]={TEXT("Sidewalk"),TEXT("Meadow"),TEXT("Glass"),TEXT("RainRoad"),TEXT("LaneWhite"),TEXT("Yellow"),TEXT("Facade"),TEXT("Office"),TEXT("Shop"),TEXT("Stone"),TEXT("LightStone"),TEXT("Steel"),TEXT("Bronze"),TEXT("Leaf"),TEXT("Lamp"),TEXT("SilverSky"),TEXT("Roof25"),TEXT("StreetLED"),TEXT("Granite"),TEXT("Red"),TEXT("MossTile"),TEXT("BlueGrey"),TEXT("Clay"),TEXT("Hangul"),TEXT("Acrylic"),TEXT("Heritage"),TEXT("MetalTint"),TEXT("Curtain"),TEXT("Housing"),TEXT("Retail"),TEXT("ShopGlass"),TEXT("Masonry"),TEXT("Cement"),TEXT("LensGreen"),TEXT("Rubber"),TEXT("Displays"),TEXT("CityVilla"),TEXT("CityBusiness"),TEXT("SeasonField"),TEXT("RoofSkin"),TEXT("Basin"),TEXT("BeaconGlass"),TEXT("StopRed"),TEXT("SlowGold"),TEXT("Floodlit"),TEXT("StopRed"),TEXT("Diode"),TEXT("AtriumPane"),TEXT("AtriumFinish"),TEXT("KyoboRibbon"),TEXT("CornerType"),TEXT("PalaceStone"),TEXT("ServiceLED"),TEXT("ServiceDecal"),TEXT("Wake"),TEXT("Boulevard"),TEXT("Wayfinding"),TEXT("SeoulFront"),TEXT("BlockPaint"),TEXT("Gable"),TEXT("ParkTrail"),TEXT("TimberWalk"),TEXT("CoffeeRoom"),TEXT("GwangSky"),TEXT("GwangText"),TEXT("CivicStone")};
struct Builder{
 V base;
 FColor color=FColor::White;
 void ink(uint32 rgb){
  auto value=[](uint32 v){return uint8(FMath::Clamp(FMath::RoundToInt(255.*pow((v&255)/255.,2.2)),1,255));};
  color=FColor(value(rgb>>16),value(rgb>>8),value(rgb));
 }
 void axis(P u,int seed){color=FColor(uint8(127.5*(u.X+1)),uint8(127.5*(u.Y+1)),uint8(35+seed%11*18));}
 FProcMeshSection parts[Count];
 explicit Builder(V origin):base(origin){}
 void face(int m,V a,V b,V c,V d,P t0=P(0,0),P t1=P(1,1),bool triangle=false,bool up=false){
  auto& s=parts[m];V normal=((b-a)^(c-a)).GetSafeNormal();
  if(normal.IsNearlyZero())return;
  bool rev=up&&normal.Z<0;if(rev)normal=-normal;
  FProcMeshTangent tangent((b-a).GetSafeNormal(),true);
  auto add=[&](V v,P uv){
   auto& e=s.ProcVertexBuffer.AddDefaulted_GetRef();
   e.Position=(v-base)*100.;e.Normal=normal;e.Tangent=tangent;e.UV0=m==RoofSkin?P(v.X-base.X,v.Y-base.Y):uv;
   if(m==AtriumFinish||m==KyoboRibbon)e.UV0=P(FMath::Abs(normal.X)>.5?v.Y:v.X,v.Z);
   if(m==TowerGlass)e.UV0=P((v.X-base.X)*.83+(v.Y-base.Y)*.57,v.Z-base.Z);
   if(m==Floodlit){
    int site=base.X>10000?1:base.X>900?2:base.X< -2600?3:0;
    e.UV0=P(v.X-base.X,1000.*site+v.Z-base.Z);
   }
   e.Color=color;s.SectionLocalBox+=e.Position;
  };
  uint32 k=s.ProcVertexBuffer.Num();
  add(a,t0);add(b,P(t1.X,t0.Y));add(c,t1);
  s.ProcIndexBuffer.Append({k,k+(rev?1u:2u),k+(rev?2u:1u)});
  if(!triangle){add(d,P(t0.X,t1.Y));s.ProcIndexBuffer.Append({k,k+(rev?2u:3u),k+(rev?3u:2u)});}
 }
 void tri(int m,V a,V b,V c){face(m,a,b,c,c,P(0,0),P(1,1),true,true);}
 void beam(int m,P p,P u,double z,double w,double depth,double h){
  P v(u.Y,-u.X);P a=p-u*w*.5+v*depth*.5,b=a+u*w,c=b-v*depth,d=a-v*depth;
  auto panel=[&](P l,P r){face(m,pos(l,z),pos(r,z),pos(r,z+h),pos(l,z+h));};
  panel(a,b);panel(b,c);panel(c,d);panel(d,a);
  face(m,pos(a,z+h),pos(b,z+h),pos(c,z+h),pos(d,z+h));
  face(m,pos(d,z),pos(c,z),pos(b,z),pos(a,z));
 }
 void box(int m,P pt,double z,double sx,double sy,double dz){
  P a=pt-P(sx,sy)*.5,b=a+P(sx,0),c=b+P(0,sy),d=a+P(0,sy);
  auto side=[&](P l,P r){face(m,pos(l,z),pos(r,z),pos(r,z+dz),pos(l,z+dz),P(0,dz/9),P((r-l).Size()/12,0));};
  side(a,b);side(b,c);side(c,d);side(d,a);
  face(m,pos(a,z+dz),pos(b,z+dz),pos(c,z+dz),pos(d,z+dz));
 }
 UProceduralMeshComponent* finish(AMetroDriver* owner,bool shadow=true,UMaterialInterface* field=nullptr){
  auto* mesh=NewObject<UProceduralMeshComponent>(owner);
  mesh->SetCanEverAffectNavigation(false);mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  mesh->SetCastShadow(shadow);mesh->SetWorldLocation(base*100.);mesh->bUseAsyncCooking=true;
  int idx=0;
  for(int i=0;i<Count;++i)if(parts[i].ProcVertexBuffer.Num()){
   mesh->SetMaterial(idx,(i==GroundField&&field)?field:owner->Palette[i].Get());mesh->SetProcMeshSection(idx++,parts[i]);}
  mesh->RegisterComponent();return mesh;
 }
};
struct WalkPanel{
 P base,dir;double len,half,a,b,c,d;int rail;
 double height(double u,double v)const{return SeoulTrail::contact(u/len,.5+.5*v/half,a,b,c,d);}
};
struct Segment{P a,b;double w,za,zb;bool bridge,foot,one;int count=1,posted=0;};
#include "MetroCoffeeSite.inl"
struct Block{
 int cover=0;bool hip=false;
 bool mappedDoor=false;int districtModel=-1;
 const CoffeeSite* coffee=nullptr;
 bool skyPad=false,plantFitted=false;
 bool palace=false;
 int addressA=-1,addressB=-1,glyphCount=0,shafts=0;
 bool painted(int edge)const{return edge>=0&&(addressA==edge||addressB==edge);}
 Front::Profile skin{};double datum=0;int reported=0;P lo,hi;TArray<P> poly;TArray<int> ends;double top;int usage=0,variant=0,front=-1;bool retail=false;int special=0;
 bool hit(P p,double r)const{
  if(p.X<lo.X-r||p.Y<lo.Y-r||p.X>hi.X+r||p.Y>hi.Y+r)return false;
  int start=0;bool in=false;
  for(int end:ends){
   for(int j=start,k=end-1;j<end;k=j++){
    P a=poly[k],b=poly[j],d=b-a;
    if((p-a-d*project(p,a,d)).SizeSquared()<r*r)return true;
    if((a.Y>p.Y)!=(b.Y>p.Y)&&p.X<a.X+(p.Y-a.Y)*d.X/d.Y)in=!in;
   }start=end;
  }return in;
 }
};
#include "MetroResidence.inl"
#include "MetroRoof.inl"
struct Sign{
 const CoffeeSite* coffee=nullptr;
 P p,axis=P(1,0);double width=0,top=0;int level=0,type=0;
 TArray<uint16,TInlineAllocator<14>> ids;
};
struct Promenade{P a,b;};
struct AlleyHead{P at,n;double h=0;};
struct AlleyPole:AlleyHead{AlleyHead ends[2];V wall[3];int seed=0,runs=0,taps=0;};
struct KerbCar{P at,axis;int colour=0,plate=0,special=0;};
struct StreetNumber{
 int edge=-1;
 P place=P::ZeroVector,along=P(1,0);
 Sign street,number;
};
struct Tile{
 struct CurbSite{V q,u;uint32 seed;}; TArray<CurbSite> curb;
 TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> wetMaterials;
 TArray<StreetNumber> plates;
 int registrations=0,sloping=0;
 int featuredBlock=-1,publicFaces=0;
 TArray<P> markedCourts,cityMarks;
 TArray<V> publicFixtures;

 TArray<KerbCar> stationary;TMap<FIntPoint,TArray<int>> stationaryGrid;
 TArray<AlleyPole> alley;
 TMap<FIntPoint,TArray<int>> alleyIndex;
 TArray<V> deckLights;
 TArray<V> alleyLight;
 TArray<P> streetPiers;
 TArray<V> bulbs;TArray<P> posts;
 TArray<Promenade> pavements;
 TArray<Sign> signs;
 P origin;
 TArray<float> grid;TArray<uint8> land;
 double timberMetres=0.;
 TArray<WalkPanel> walkPanels;
 TMap<FIntPoint,TArray<int>> panelBins;
 TArray<Block> blocks;TArray<Segment> roads;
 TMap<FIntPoint,TArray<int>> boundsIndex;
 FIntPoint bin(P p)const{return FIntPoint(FMath::FloorToInt((p.X-origin.X)/32.),FMath::FloorToInt((p.Y-origin.Y)/32.));}
 void spatial(){
  for(int i=0;i<blocks.Num();i++){
   const auto& b=blocks[i];FIntPoint a=bin(b.lo-P(4,4)),d=bin(b.hi+P(4,4));
   for(int y=a.Y;y<=d.Y;y++)for(int x=a.X;x<=d.X;x++)boundsIndex.FindOrAdd(FIntPoint(x,y)).Add(i);
  }
 }
 UProceduralMeshComponent* mesh=nullptr;
 struct Bough{P at;int species;double scale;};
 TArray<Bough> boughs;
 UInstancedStaticMeshComponent* planted[12]{};
 void clear(){if(mesh){mesh->ClearAllMeshSections();mesh->DestroyComponent();}for(auto* trees:planted)if(trees){trees->ClearInstances();trees->DestroyComponent();}}
 double ground(P p)const{
  p=(p-origin)*.1;double x=FMath::Clamp(p.X,0.,99.99999),y=FMath::Clamp(p.Y,0.,99.99999);
  int i=int(y)*101+int(x);x-=int(x);y-=int(y);
  return (1-y)*((1-x)*grid[i]+x*grid[i+1])+y*((1-x)*grid[i+101]+x*grid[i+102]);
 }
 int type(P p)const{p-=origin;return land[FMath::Clamp(int(p.X),0,999)+FMath::Clamp(int(p.Y),0,999)*1000];}
};
struct Stop{FString name;P point;double yaw;};

}
using namespace Metro;

struct FMetroScene{
 AMetroDriver* owner=nullptr;
 TSet<FIntPoint> available;
 TMap<FIntPoint,Tile> tiles;
 TMap<FIntPoint,UProceduralMeshComponent*> far;
 TArray<Stop> stops;
 TArray<P> border;
 TArray<P> regions[25];
 int current=-1,reset=12;
 double updateIn=0;
 void locate(){
  current=-1;
  for(int i=0;i<25;i++)if(inside(here(),regions[i])){current=i;break;}
  updateIn=.65;
 }
 TArray<float> dem;
 int x0=0,y0=0,step=0,nx=0,ny=0;
 Hongdae::Motion car;
 P parked;double parkYaw=0;double lastZ=0;
 bool showKeys=false;
 bool map=false,aerial=false,first=false,ready=false,hide=false,checking=false;
 int selection=12,shot=0,stage=0;double clock=0,orbit=0,tilt=0,notice=0;
 FString review,msg;P here()const{return P(car.x,car.y);}
 double lens=72.,lensGoal=72.,elevation=0.;
 void frameLandmark(int n){
  lens=lensGoal=72.;elevation=0.;
  orbit=0;
  if(n==26||n==28||n==31){
   P centre=n==26?P(11086,6841):n==28?P(992,2525):P(-3242,6028);
   orbit=atan2(centre.Y-car.y,centre.X-car.x)-car.heading;
  }
 }
 #include "MetroHan.inl"
 double terrain(P p)const{
  double x=FMath::Clamp((p.X-x0)/step,0.,nx-1.00001),y=FMath::Clamp((p.Y-y0)/step,0.,ny-1.00001);
  int i=int(y)*nx+int(x);x-=int(x);y-=int(y);
  return (1-y)*((1-x)*dem[i]+x*dem[i+1])+y*((1-x)*dem[i+nx]+x*dem[i+nx+1]);
 }
 #include "MetroSurvey.inl"
 #include "MetroAtlas.inl"
 #include "MetroRegister.inl"
 #include "MetroPulse.inl"
 bool index(){
  Bytes shapes;
  if(!shapes.load(TEXT("districts.bin")))return false;
  for(auto& region:regions){
   int points=shapes.i();if(points<3||points>10000)return false;
   for(int j=0;j<points;j++)region.Add(shapes.point());
  }
  if(shapes.n!=shapes.b.Num())return false;
  Bytes data;if(!corrected(data,TEXT("world.bin")))return false;
  int num=data.i();if(num!=762)return false;
  for(int j=0;j<num;j++){int x=data.i(),y=data.i();available.Add(FIntPoint(x,y));data.n+=12;}
  int many=data.i();if(many<0||many>200000)return false;
  for(int j=0;j<many;j++){
   P pt=data.point();DistantTower t{pt,data.f(),data.f(),data.f(),data.f()};
   towers.FindOrAdd(cell(pt)).Add(t);
  }
  int pts=data.i();if(pts<=0||pts>500000)return false;
  for(int j=0;j<pts;j++)border.Add(data.point());
  x0=data.i();y0=data.i();step=data.i();nx=data.i();ny=data.i();
  if(nx!=841||ny!=721||step!=50)return false;
  for(int i=0;i<nx*ny;i++)dem.Add(data.f());
  if(!regionalData())return false;
  Bytes coarse;if(!coarse.load(TEXT("distance.bin")))return false;
  for(int i=0;i<num;i++){
   int x=coarse.i(),y=coarse.i(),count=coarse.i();
   FIntPoint k(x,y);if(!available.Contains(k)||count<0||count>5000)return false;
   auto& land=backdrop.FindOrAdd(k);
   for(int q=0;q<625;q++){int v=coarse.get<uint8>();if(v>2)return false;land.Add(v);}
   coarse.n+=count*20;
  }
  if(coarse.n!=coarse.b.Num()||backdrop.Num()!=num)return false;
  TArray<FString> rows;FFileHelper::LoadFileToStringArray(rows,*path(TEXT("index.txt")));
  for(auto& r:rows){TArray<FString> fs;r.ParseIntoArray(fs,TEXT("|"));
   if(fs.Num()==4)stops.Add(Stop{fs[0],P(FCString::Atod(*fs[1]),FCString::Atod(*fs[2])),FCString::Atod(*fs[3])});}
  return stops.Num()==32&&data.n==data.b.Num();
 }
 #include "MetroCorner.inl"
 bool olderHomes=false;
 #include "MetroFront.inl"
 #include "MetroSupport.inl"
 #include "MetroAlley.inl"
 #include "MetroFleet.inl"
 #include "MetroKerb.inl"
 #include "MetroCoffee.inl"
 #include "MetroStreets.inl"
 #include "MetroShoes.inl"
 #include "MetroPeople.inl"
 #include "MetroPulseSites.inl"
 #include "MetroLandscape.inl"
 #include "MetroBoulevard.inl"
 #include "MetroTimber.inl"
 bool build(FIntPoint key){
  if(tiles.Contains(key))return true;
  if(!available.Contains(key))return false;
  Bytes file;if(!corrected(file,FString::Printf(TEXT("%d_%d.bin"),key.X,key.Y),true))return false;
  if(file.i()!=0x4d545232||file.i()!=key.X||file.i()!=key.Y)return false;
  DistrictTile layer;
  if(!noDistricts&&!layer.read(key)){UE_LOG(LogTemp,Error,TEXT("DISTRICT_DATA_FAIL %d %d"),key.X,key.Y);return false;}
  Tile t;t.origin=P(key.X*K,key.Y*K);Builder b(pos(t.origin,0.));
  t.grid.SetNum(10201);t.land.SetNumUninitialized(1000000);if(file.b.Num()<50816)return false;
  FMemory::Memcpy(t.grid.GetData(),file.b.GetData()+file.n,40804);file.n+=40804;
  file.n+=10000;
  Bytes grid;
  if(!grid.load(FString::Printf(TEXT("Ground/%d_%d.bin"),key.X,key.Y),true)||grid.b.Num()!=4194304)return false;
  for(int y=0;y<1000;y++)for(int x=0;x<1000;x++){
   const uint8* mask=grid.b.GetData()+4*((y+12)*1024+x+12);
   t.land[x+y*1000]=mask[1]?2:mask[2]?1:0;
  }
  for(int y=0;y<100;y++)for(int x=0;x<100;x++){
   P a=t.origin+P(10*x,10*y);auto site=[&](int i,int j){P pt=a+P(i*10,j*10);return pos(pt,riverFloor(pt,t.grid[x+i+101*(y+j)]));};
   P uv=P(x*10+12,y*10+12)/1024.;
   b.face(GroundField,site(0,0),site(1,0),site(1,1),site(0,1),uv,uv+P(10.,10.)/1024.);
  }
  if(!earlierPalace&&key==FIntPoint(-1,-1))courtVisitors(t);
  int buildings=file.i();if(buildings<0||buildings>20000)return false;
  const auto* estateTile=estatesByTile.Find(key);
  int addedNames=0,addedLevels=0;
  RecordStream parcels;
  if(!omitRegister&&!parcels.start(key,buildings))return false;
  Bytes roofBytes;RoofPad pad;
  if(!roofBytes.load(FString::Printf(TEXT("Heights/%d_%d.bin"),key.X,key.Y))||roofBytes.i()!=0x524f4632)return false;
  int pads=roofBytes.i();
  if(pads<0||pads>buildings||roofBytes.b.Num()!=8+36*pads||(pads&&!pad.read(roofBytes,buildings)))return false;
  Bytes courts;int unbuilt=0,palaceIndex=-1;
  bool hasCourts=key==FIntPoint(1,-2)||(key.Y==-1&&key.X>=-1&&key.X<=1)||key==FIntPoint(-1,0)||key==FIntPoint(5,-2)||key==FIntPoint(6,7);
  if(hasCourts&&!earlierPalace){
   if(!courts.load(FString::Printf(TEXT("Courts/%d_%d.bin"),key.X,key.Y))||courts.i()!=0x47574731)return false;
   unbuilt=courts.i();palaceIndex=courts.i();
   if(unbuilt<1||unbuilt>buildings)return false;
   if(checking)UE_LOG(LogTemp,Display,TEXT("PALACE_TILE %d %d %d"),key.X,key.Y,unbuilt);
  }
  Bytes housing;
  if(!housing.load(FString::Printf(TEXT("Residences/%d_%d.bin"),key.X,key.Y))||housing.i()!=0x484f4d45)return false;
  int left=housing.i();Residence home;
  if(left<0||left>buildings||(left&&!home.read(housing,buildings)))return false;
  Bytes profiles;
  if(!profiles.load(FString::Printf(TEXT("Facades/%d_%d.bin"),key.X,key.Y))||profiles.i()!=0x46524e54||profiles.i()!=buildings||profiles.b.Num()!=8+12*buildings)return false;
  Bytes styles;
  if(buildings>0&&(!corrected(styles,FString::Printf(TEXT("Styles/%d_%d.bin"),key.X,key.Y))||styles.b.Num()!=4*buildings))return false;
  for(int i=0;i<buildings;i++){
   int storeys=styles.get<uint8>(),year=styles.get<uint8>(),structure=styles.get<uint8>(),design=styles.get<uint8>();
   double h=file.f();int kind=file.i(),nr=file.i(),np=file.i(),ni=file.i();
   if(nr<1||nr>5000||np<3||np>50000||ni%3||ni<3||ni>200000)return false;
   Block block;block.skin=profiles.get<Front::Profile>();if(!block.skin.valid())return false;block.reported=storeys;block.usage=kind;block.variant=design;block.lo=P(1.e8,1.e8);block.hi=-block.lo;
   for(int j=0;j<nr;j++){int end=file.i();if(end<=0||end>np)return false;block.ends.Add(end);}
   for(int j=0;j<np;j++){
    P p=file.point();block.poly.Add(p);
    block.lo.X=FMath::Min(block.lo.X,p.X);block.lo.Y=FMath::Min(block.lo.Y,p.Y);
    block.hi.X=FMath::Max(block.hi.X,p.X);block.hi.Y=FMath::Max(block.hi.Y,p.Y);
   }
   bool fitted=pads>0&&pad.id==i;
   RoofPad mount;
   if(fitted){
    mount=pad;if(!block.hit(pad.p,0.)||kind==4||kind==3||kind==5)return false;
    if(--pads&&(!pad.read(roofBytes,buildings)||pad.id<=i))return false;
   }
   P centre=(block.lo+block.hi)*.5;
   double base=terrain(centre);
   if(auto* fix=layer.levels.Find(i)){
    if(FMath::Abs(h-fix->before)>.006){UE_LOG(LogTemp,Error,TEXT("DISTRICT_HEIGHT_FAIL %d %d %d"),key.X,key.Y,i);return false;}
    h=fix->after;
   }
   if(auto* observation=layer.skin.Find(i)){
    auto& skin=block.skin;
    if(observation->body){
     skin.r=observation->body>>16;skin.g=(observation->body>>8)&255;skin.b=observation->body&255;
    }
    if(observation->kind==1){skin.family=0;skin.glass=86;skin.brick=0;}
    if(observation->kind==2){skin.family=4;skin.brick=1;}
    if(observation->kind==3||observation->kind==4){skin.family=2;skin.brick=0;}
    if(observation->kind==6){skin.family=1;skin.brick=0;}
    if(observation->kind==5&&!observation->body){skin.r=138;skin.g=106;skin.b=78;}
   }
   if(!priorSurvey&&((block.lo-P(58.21,160.35)).GetAbsMax()<.04||(block.lo-P(59.04,-22.75)).GetAbsMax()<.04)){
    block.skin.family=0;block.skin.bay=28;block.skin.glass=87;block.skin.brick=0;
    block.skin.r=89;block.skin.g=105;block.skin.b=116;block.usage=2;
   }
   if(!noDistricts)for(int j=0;j<25;j++)if(tours[j].key==key&&tours[j].index==i){
    block.districtModel=j;localDesign(block,j);break;
   }
   if(auto* lowered=stationRoofs.Find(key))if(auto* capHeight=lowered->Find(i))h=FMath::Min(h,*capHeight);
   int slopes=0;StreetNumber plate;
   if(!parcels.read(t,block,i,slopes,h,plate))return false;
   block.datum=base;block.top=base+h;
   if(!parcels.finish(i,slopes,block,b,kind!=4&&kind!=5&&!specialBlock(block)))return false;
   bool residence=left&&home.serial==i;
   Residence selectedHome;
   if(residence){
    if(kind!=3||home.edges[0]>=block.ends[0]||home.edges[1]>=block.ends[0])return false;
    selectedHome=home;
    if(--left&&(!home.read(housing,buildings)||home.serial<=i))return false;
   }
   if(estateTile)if(const auto* estate=estateTile->Find(i)){
    if(estate->levels&&!block.reported){block.reported=estate->levels;addedLevels++;}
    if(estate->count&&residence&&!selectedHome.letters&&selectedHome.numbers){
     selectedHome.letters=estate->count;
     for(int n=0;n<estate->count;n++)selectedHome.codes[selectedHome.numbers+n]=estate->glyphs[n];
     addedNames++;
    }
   }
   residence=residence&&!olderHomes&&!previousFront;
   if(unbuilt&&i==palaceIndex){
    int meshSize=courts.i();P site=courts.point();double top=courts.f(),recorded=courts.f();P low=courts.point();
    if(meshSize<1||meshSize>100000||courts.b.Num()-courts.n<40*meshSize||(low-block.lo).Size()>.02||FMath::Abs(h-recorded)>.02||residence)return false;
    if((site-centre).Size()>80.||top<1.||top>50.)return false;
    block.palace=true;block.usage=4;block.top=base+top;
    auto vertex=[&](){P xy=courts.point();return pos(xy,base+courts.f());};
    for(int j=0;j<meshSize;j++){
     b.ink(courts.i());V a=vertex(),d=vertex(),e=vertex();
     b.face(Floodlit,a,d,e,e,P(0,0),P(1,1),true);
    }
    b.color=FColor::White;
    for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))return false;
    if(--unbuilt){palaceIndex=courts.i();if(palaceIndex<=i||palaceIndex>=buildings)return false;}
    t.blocks.Add(MoveTemp(block));continue;
   }
   block.special=specialBlock(block);
   if(block.special){
    for(int j=0;j<ni;j+=3){
     int l=file.i(),m=file.i(),r=file.i();
     if(!block.poly.IsValidIndex(l)||!block.poly.IsValidIndex(m)||!block.poly.IsValidIndex(r))return false;
     if(block.special==1)b.tri(RoofSkin,pos(block.poly[l],87.12),pos(block.poly[m],87.12),pos(block.poly[r],87.12));
    }
    replaced++;t.blocks.Add(MoveTemp(block));continue;
   }
   if(kind==5){
    // The source encodes gate canopies as independent shelter roofs. Their
    // modern steel support posts would block the historical gate passages.
    bool redundant=!earlierPalace&&key.Y==-1&&((key.X==-1&&((i>=2145&&i<=2148)||(i>=2159&&i<=2162)))||(key.X==0&&i==1715));
    if(redundant){
     for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))return false;
     block.poly.Reset();block.ends.Reset();t.blocks.Add(MoveTemp(block));continue;
    }
    for(int j=0;j<ni;j+=3){
     int a=file.i(),k=file.i(),l=file.i();
     if(!block.poly.IsValidIndex(a)||!block.poly.IsValidIndex(k)||!block.poly.IsValidIndex(l))return false;
     b.tri(Metal,pos(block.poly[a],block.top),pos(block.poly[k],block.top),pos(block.poly[l],block.top));
    }
    for(int j=0,k=block.ends[0]-1;j<block.ends[0];k=j++){
     P a=block.poly[k],d=block.poly[j],delta=d-a;
     if(delta.Size()<.2)continue;
     b.beam(Metal,(a+d)*.5,delta.GetSafeNormal(),block.top-.17,delta.Size(),.22,.24);
     b.box(Metal,a,terrain(a),.13,.13,h);
    }
    block.poly.Reset();block.ends.Reset();t.blocks.Add(MoveTemp(block));continue;
   }
   int finish=design;
   int cap=kind==4?Slate:RoofSkin;
   uint32 roofColor=h>50?0xa2a6a6:finish<3?0x518b7f:finish==3?0x97675d:finish<6?0x677482:finish==7?0xbabeb1:0x969696;
   if(residence){
    block.addressA=selectedHome.edges[0];block.addressB=selectedHome.edges[1];
    block.glyphCount=selectedHome.numbers+selectedHome.letters;block.shafts=selectedHome.roofCount;
    if(!block.hip)selectedHome.roof(b,block);
    if(block.shafts&&h>21.)roofColor=(selectedHome.scheme%3==0?0x819990:selectedHome.scheme%3==1?0x6f8782:0x989892);
   }
   if(block.hip){
    block.plantFitted=true;
   }else if(fitted&&!earlierRoofs){
    RoofWorks equipment(b,mount,block.top);
    block.plantFitted=true;block.skyPad=mount.tier==4;
    if(block.skyPad)equipment.garden(block,t.deckLights);
    else equipment.services(block);
    constexpr uint32 finishes[]={0x458373,0x637674,0x4d857d,0x7c9690,0x7e9684,0x9da5a0,0x918f85,0x528875,0xb0b3af,0x969b98};
    roofColor=mount.paint?uint32(mount.paint):finishes[(mount.seed/109)%10];
    if(h>49&&!mount.paint)roofColor=finishes[5+mount.seed%5];
    b.color=FColor::White;
   }else if(!block.shafts&&h>7&&kind!=4&&(block.hi-block.lo).GetMin()>10&&block.hit(centre,0.)){
    double d=h>32?4.:2.;
    b.box(Concrete,centre,block.top-.1,d*1.24,d,d*.73);
    b.box(Metal,centre,block.top+d*.73-.1,d*1.32,d+.3,.23);
    if(h>45)b.box(Metal,centre+P(.45,1.2),block.top+d*.73,.18,.18,4.);
   }
   for(int j=0;j<ni;j+=3){
    int l=file.i(),m=file.i(),r=file.i();if(l<0||m<0||r<0||l>=np||m>=np||r>=np)return false;
    if(const auto* observation=layer.skin.Find(i))if(observation->roof)roofColor=observation->roof;
    if(block.districtModel==0)roofColor=0x416456;
    if(block.hip)continue;
    if(block.cover==6&&!layer.skin.Contains(i)&&!mount.paint)roofColor=0x738387;
    if(cap==RoofSkin)b.ink(roofColor);
    b.tri(cap,pos(block.poly[l],block.top),pos(block.poly[m],block.top),pos(block.poly[r],block.top));
   }
   b.color=FColor::White;
   for(const auto& shopSite:coffeeSites)if(shopSite.tx==key.X&&shopSite.ty==key.Y&&shopSite.building==i){block.coffee=&shopSite;break;}
   double bestFront=1.e8;
   int begin=0;
   for(int end:block.ends){
    double area=0.;for(int j=begin,k=end-1;j<end;k=j++)area+=cross(block.poly[k],block.poly[j]);
    for(int j=begin,k=end-1;j<end;k=j++){
     P a=block.poly[k],d=block.poly[j];if((area<0)==(begin==0))Swap(a,d);
     double len=(d-a).Size();if(len<.035)continue;
     double az=terrain(a)-.6,dz=terrain(d)-.6;
     double split=FMath::Min(base+3.65,block.top);
     int style=(year&&year<185)?(design%5):design;
     bool shop=kind==1||kind==2;
     auto wall=[&](int mat,double bottomA,double bottomB,double top,P uv,P uv2){
      if(top>FMath::Min(bottomA,bottomB))b.face(mat,pos(a,bottomA),pos(d,bottomB),pos(d,top),pos(a,top),uv,uv2);};
     P u=(d-a)/len;
     if(!begin&&j==plate.edge&&!block.coffee){
      plate.along=u;
      if(len<3.64 || FMath::Abs(cross(plate.place-a,u))>.015)return false;
      if(block.top-terrain(plate.place)>2.19)t.plates.Add(plate);
      if(!shop){block.front=j;bestFront=-1.e9;}
     }
     if(!shop&&!begin&&len>3.35){
      P q=(a+d)*.5+P(u.Y,-u.X)*1.4-t.origin;
      int idx=FMath::Clamp(int(q.X)+12,0,1023)+1024*FMath::Clamp(int(q.Y)+12,0,1023);
      const uint8* mask=grid.b.GetData()+4*idx;
      double score=mask[3]-.86*FMath::Min(20.,len);
      if(mask[0]&&score<bestFront){block.front=j;bestFront=score;}
     }
     if(block.coffee&&!begin&&block.coffee->edge==j){
      if((u|block.coffee->axis())<.999||FMath::Abs(cross(block.coffee->origin()-a,u))>.01)return false;
      coffeeShell(b,block,a,d,az,dz);continue;
     }
     if(!previousFront&&kind!=4&&len>=1.3){
      if(!begin&&block.painted(j)){
       selectedHome.address(b,a,d,base,block.top,FMath::Min(az,dz)-.07);
       if(h>21&&len<=21.4)continue;
      }
      shell(b,block,a,d,az,dz);
      continue;
     }
     if(shop&&len>1.5){
      b.axis(u,style);
      wall(Retail,az,dz,split,P(0,1),P(FMath::Max(1.,FMath::RoundToDouble(len/5.)),0));
      b.color=FColor::White;az=dz=split;
     }
     int floors=FMath::Max(1,FMath::RoundToInt((block.top-az)/3.27));
     if(storeys>0&&h/storeys>1.85&&h/storeys<6.5)floors=FMath::Max(1,storeys-int(shop));
     bool tower=kind==2||(h>22&&kind==1)||(structure==1&&h>28);
     double count=FMath::Max(1.,FMath::RoundToDouble(len/(tower?2.68:3.46)));
     if(kind==4)wall(Red,az,dz,block.top,P(0,0),P(1,1));
     else if(len<1.3)wall(Cement,az,dz,block.top,P(0,0),P(len/3.,h/3.));
     else if(tower&&design==10){
      b.axis(u,style);wall(Curtain,az,dz,block.top,P(0,floors),P(count,0));b.color=FColor::White;
     }else{
      bool commercial=tower||(shop&&design%3!=0)||(structure==1&&kind!=3&&kind!=6);
      int villa=structure==0?(design%3==2?2:0):kind==3?(design%2?1:3):
        (year&&year<194)?(design%2?0:3):design%4;
      int office=(year&&year<194)?0:design%4;
      b.color=FColor(uint8(85*(commercial?office:villa)),uint8(22+design*21),uint8(25+(design*67)%216));
      wall(commercial?BusinessSkin:VillaSkin,az,dz,block.top,P(0,floors),P(count,0));
      b.color=FColor::White;
      if(len>3.5&&shop&&block.top>split+.3)b.beam(Metal,(a+d)*.5,u,split-.1,len+.015,.32,.21);
     }
    }
    begin=end;
   }
   if(kind==4){
    for(int j=0,k=block.ends[0]-1;j<block.ends[0];k=j++){
     P a=block.poly[k],d=block.poly[j];
     P outward=((a+d)*.5-centre).GetSafeNormal();
     b.face(Slate,pos(a+outward,block.top-.6),pos(d+outward,block.top-.6),pos(d,block.top+.15),pos(a,block.top+.15),P(0,0),P(1,1),false,true);
    }
   }
   t.blocks.Add(MoveTemp(block));
  }
  if(!parcels.done())return false;
  if(checking&&(addedNames||addedLevels))UE_LOG(LogTemp,Display,TEXT("ESTATE_DATA %d %d names %d levels %d"),key.X,key.Y,addedNames,addedLevels);
  if(checking)UE_LOG(LogTemp,Display,TEXT("LEDGER_TILE %d %d records %d hips %d plates %d"),key.X,key.Y,t.registrations,t.sloping,t.plates.Num());
  if(unbuilt||courts.n!=courts.b.Num())return false;
  if(pads||roofBytes.n!=roofBytes.b.Num())return false;
  if(left||housing.n!=housing.b.Num())return false;
  int roads=file.i();if(roads<0||roads>20000)return false;
  Bytes roadDesign;
  if(!corrected(roadDesign,FString::Printf(TEXT("Boulevard/%d_%d.bin"),key.X,key.Y))||roadDesign.i()!=0x424c5631||roadDesign.i()!=roads)return false;
  for(int i=0;i<roads;i++){
   PaintPlan design;if(!design.read(roadDesign))return false;
   double width=file.f();int flags=file.i(),lanes=file.i(),nodes=file.i();
   if(nodes<2||nodes>100000||width<.1||width>50)return false;
   bool foot=flags&1,deck=flags&2,major=flags&4,oneway=flags&8;
   int trailColor=layer.paths.FindRef(i);
   // Join the two surveyed carriageways at one median. Extra approach lanes
   // widen away from the through lanes at the ITS link transitions.
   bool onSquare=!priorSurvey&&((key==FIntPoint(0,-1)&&(i==309||i==342||i==464||i==485))||(key==FIntPoint(0,0)&&(i==195||i==221)));
   bool southboundSquare=onSquare&&(key.Y<0?(i==309||i==464):i==195);
   bool junction=onSquare&&key.Y<0&&(i==464||i==485);
   if(onSquare&&(!major||!oneway||deck||lanes!=(southboundSquare?3:4)+int(junction)))return false;
   auto approach=[&](double y){return onSquare&&!junction?3.2*FMath::SmoothStep(24.95,52.81,-y):0.;};
   auto median=[&](double y){
    return y<0.?13.58+.0272*y:13.58+.0268*y;
   };
   P a=file.point();double ya=file.f();double distance=0;P previousNormal(0,0);
   for(int j=1;j<nodes;j++){
    P end=file.point();double yb=file.f();P delta=end-a;
    double length=delta.Size();
    if(length>.08){
     P dir=delta/length,side(-dir.Y,dir.X);double half=.5*width;
     double rise=.094+(i%11)*.001+(major?.017:0.);
     double ha=deck&&ya>-1000?ya:terrain(a),hb=deck&&yb>-1000?yb:terrain(end);
     auto squareX=[&](P q,double lateral){
      double fitted=median(q.Y)+(southboundSquare?-lateral:lateral);
      // Tie back into the unchanged junctions instead of cutting across their end caps.
      double mix=FMath::SmoothStep(155.,258.,q.Y);
      return FMath::Lerp(fitted,q.X+(southboundSquare?-1.:1.)*(lateral-half),mix);
     };
     if(onSquare){
      // Road queries use the same longitudinal samples as the mesh.
      int slices=FMath::Max(1,FMath::CeilToInt(length/5.));
      auto centre=[&](P q){return P(squareX(q,half+.5*approach(q.Y)),q.Y);};
      for(int sl=0;sl<slices;sl++){
       double f0=double(sl)/slices,f1=double(sl+1)/slices;
       P v0=a+delta*f0,v1=a+delta*f1;
       double taper=approach((v0.Y+v1.Y)*.5);
       t.roads.Add({centre(v0),centre(v1),half+taper*.5,FMath::Lerp(ha,hb,f0),FMath::Lerp(ha,hb,f1),deck,foot,oneway,lanes+int(taper>2.9),design.limit});
      }
     }else t.roads.Add({a,end,half,ha,hb,deck,foot,oneway,lanes,design.limit});
     auto joint=[side](P v){
      if(v.IsNearlyZero()||(v|side)<.21)return side;
      return (v+side)/(1.+(v|side));
     };
     P startAxis=joint(previousNormal),endAxis=side;
     if(j+1<nodes){int addr=file.n;P fwd=(file.point()-end).GetSafeNormal();file.n=addr;endAxis=joint(P(-fwd.Y,fwd.X));}
     previousNormal=side;
     const bool woodPath=foot&&width<=5.8&&t.type(a+delta*.5)==1;
     if(woodPath&&timberPath(t,b,a,dir,length,half,distance)){distance+=length;a=end;ya=yb;continue;}
     int cuts=FMath::Max(1,FMath::CeilToInt(length/(woodPath?1.58:5.)));
     for(int q=0;q<cuts;q++){
      double from=length*q/cuts,to=length*(q+1)/cuts;
      if(!deck&&foot&&channelGap(a+.5*(from+to)*dir))continue;
      P run=design.nearest(distance+from,distance+to);
      auto pt=[&](double s,double offset,double bias){
       P edge=(oldPaint||(foot&&!woodPath)||deck||length<half*.53)?side:FMath::Lerp(startAxis,endAxis,FMath::Clamp(s/length,0.,1.));
       P p=a+dir*s+edge*offset;
       if(onSquare){
        double y=a.Y+dir.Y*s;
        double lateral=offset+half;
        if(offset>=half-.001)lateral+=approach(y);
        p=P(squareX(a+dir*s,lateral),y);
       }
       double z=terrain(p);
       if(deck)z=FMath::Max(z,FMath::Lerp(ha,hb,s/length));
       return pos(p,z+rise+bias);
      };
      auto ribbon=[&](int m,double l,double r,double dz,double extra){
       double x=from-extra,y=to+extra;
       b.face(m,pt(x,l,dz),pt(y,l,dz),pt(y,r,dz),pt(x,r,dz),P((distance+x)/4,l/4),P((distance+y)/4,r/4));};
      if(woodPath){
       // Rounded shoulders. Maintain a short overlap at curves to avoid bright seams.
       double x=from-.018,y=to+.018;
       double crown=.137-rise;
       auto edgeBand=[&](double l,double r,double zl,double zr){
        b.face(ParkTrail,pt(x,l,crown+zl),pt(y,l,crown+zl),pt(y,r,crown+zr),pt(x,r,crown+zr),
         P((distance+x)/4.,l/half),P((distance+y)/4.,r/half));
       };
       edgeBand(-half,0.,-.022,0.);edgeBand(0.,half,0.,-.022);
       edgeBand(-half-.22,-half,-.204,-.022);edgeBand(half,half+.22,-.022,-.204);
       continue;
      }
      double flare=approach(a.Y+dir.Y*(from+to)*.5);
      int bands=onSquare?lanes:FMath::Max(1,FMath::CeilToInt(width/4.));
      for(int band=0;band<bands;band++){
       double l=-half+width*band/bands,r=-half+width*(band+1)/bands;
       if(foot&&trailColor&&!deck){
        b.ink(trailColor);
        b.face(Heritage,pt(from-.04,l,-.022),pt(to+.04,l,-.022),pt(to+.04,r,-.022),pt(from-.04,r,-.022),P(0,0),P(1,1),false,true);
        if(trailColor==0xb5a698&&band==0&&r-l>.62){
         b.ink(0x8e8478);ribbon(Heritage,l,l+.092,-.016,.02);
         if(bands==1)ribbon(Heritage,r-.092,r,-.016,.02);
        }
        b.color=FColor::White;
       }else if(foot||oldPaint)ribbon(foot?Floor:Road,l,r,foot?-.05:0.,.11);
       else{
        double x=from-.043,y=to+.043;
        if(flare>.01){
         auto edgeAt=[&](double s,double off){
          V point=pt(s,off,0.);
          if(off>=half-.001)point.X+=(southboundSquare?1.:-1.)*approach(point.Y);
          return point;
         };
         applyLane(b,edgeAt(x,l),edgeAt(y,l),edgeAt(y,r),edgeAt(x,r),distance+x,distance+y,l-1.6,r-1.6,run,design,width+3.2,lanes+1,true,true,false);
         if(band==bands-1)applyLane(b,edgeAt(x,half),edgeAt(y,half),pt(y,half,0.),pt(x,half,0.),distance+x,distance+y,half-1.6,half-1.6+flare,run,design,width+3.2,lanes+1,true,true,false);
        }else applyLane(b,pt(x,l,0),pt(y,l,0),pt(y,r,0),pt(x,r,0),distance+x,distance+y,l,r,run,design,width,lanes,oneway,major,deck);
       }
      }
      if(deck&&!foot&&width>=5.5){
       b.face(Slate,pt(from,half,-1.25),pt(to,half,-1.25),pt(to,-half,-1.25),pt(from,-half,-1.25));
       if(major&&int((distance+to)/41.)>int((distance+from)/41.)){
        double along=41.*int((distance+to)/41.)-distance;
        P anchor=a+dir*along;
        double floorZ=terrain(anchor)-1.,capZ=FMath::Lerp(ha,hb,along/length)+rise-1.16;
        const bool wetPier=t.type(anchor)==2||channelGap(anchor)||channelGap(anchor+dir*14.)||channelGap(anchor-dir*14.);
        if(capZ-floorZ>3.&&!wetPier){
         streetSupport(b,t,grid,anchor,side,width,capZ);
        }else if(capZ-floorZ>3.){
         floorZ=FMath::Min(floorZ,riverFloor(anchor,terrain(anchor))-1.);
         b.beam(Concrete,anchor,side,floorZ,width*.43,2.45,capZ-floorZ-1.);
         b.beam(Concrete,anchor,side,capZ-1.36,width*.61,2.53,.59);
         b.beam(Concrete,anchor,side,capZ-.85,width*.87,2.68,.85);
         b.beam(Slate,anchor,side,capZ-.22,width*.89,2.73,.12);
         if(channelGap(anchor+dir*14.)||channelGap(anchor-dir*14.)){
          double water=Han::surface(anchor.X);
          b.beam(Light,anchor,side,capZ-.25,width*.9,2.755,.068);
          b.beam(Slate,anchor,side,water-.81,width*.48,3.05,1.16);
          b.beam(Concrete,anchor,side,water+.35,width*.47,2.96,.21);
          for(double edge:{-1.,1.}){
           P nose=anchor+side*(edge*width*.216);
           b.beam(Slate,nose,dir,water+.56,.72,.12,capZ-water-2.);
           b.beam(Light,nose+side*(edge*.084),dir,capZ-1.91,.41,.065,.471);
          }
         }
        }
       }
      }
      if(!foot&&width>=5.5){
       for(double sign:{-1.,1.}){
        double e=sign*(half-.24);
        if(oldPaint)ribbon(Paint,e-.057,e+.057,.023,.015);
        if(deck){
         double l=sign*half;
         auto fascia=[&](int mat,double offset,double low,double high){
          double s0=sign>0?to:from,s1=sign>0?from:to;
          b.face(mat,pt(s0,offset,low),pt(s1,offset,low),pt(s1,offset,high),pt(s0,offset,high));
         };
         fascia(Concrete,l,-1.25,-.05);
         fascia(Metal,l+sign*.025,-1.25,-1.08);
         if(major&&!channelGap(a+dir*((from+to)*.5))&&FMath::Min(ha-terrain(a),hb-terrain(end))>5.){
          double web=l*.635;
          fascia(Slate,web,-1.84,-1.236);fascia(Metal,web-sign*.104,-1.84,-1.248);
          ribbon(Metal,web-.19,web+.19,-1.84,.018);
          b.face(Slate,pt(from,web+.19,-1.85),pt(to,web+.19,-1.85),pt(to,web-.19,-1.85),pt(from,web-.19,-1.85));
         }
         if(major&&channelGap(a+dir*((from+to)*.5))){
          b.ink(0x47727a);fascia(MetalTint,l+sign*.025,-1.06,-.32);
          fascia(Light,l+sign*.045,-.39,-.331);
          for(double off:{-.69,.69}){
           double y=off*half;
           fascia(Slate,y,-1.84,-1.23);
           ribbon(Metal,y-.21,y+.21,-1.845,.006);
          }
         }
         fascia(Slate,l+sign*.025,-.26,-.14);
         b.face(Concrete,pt(to,l,-.05),pt(from,l,-.05),pt(from,l,.55),pt(to,l,.55));
         b.face(Concrete,pt(from,l,-.05),pt(to,l,-.05),pt(to,l,.55),pt(from,l,.55));
         ribbon(Metal,l-.14,l+.14,.55,.015);
        }
       }
       if(!deck&&major&&(oldPaint?(length>17&&from>4.&&to<length-4.):(run.Y>run.X&&distance+from>run.X+.3&&distance+to<run.Y-.3))){
        for(double sign:{-1.,1.}){
         double e=sign*(half+.13);
         ribbon(Concrete,e-.112,e+.112,.102,.006);
         V lowA=pt(from,e,-.16),lowB=pt(to,e,-.16),upA=pt(from,e,.106),upB=pt(to,e,.106);
         b.face(Concrete,lowA,lowB,upB,upA);b.face(Concrete,lowB,lowA,upA,upB);
         if(width>=10&&oldPaint){
          double c=sign*(half+.75);
          ribbon(Gold,c-.125,c+.125,.007,.004);
         }
        }
       }
       if(oldPaint&&!oneway&&width>=7)ribbon(Gold,-.083,.083,.029,.015);
       for(int lane=1;oldPaint&&lane<lanes;lane++){
        if((lane*2==lanes&&!oneway)||fmod(distance+from,9.)>=4.3)continue;
        double s=-half+width*lane/lanes;ribbon(Paint,s-.065,s+.065,.024,.01);
       }
      }
     }
     if(major&&!foot&&(length>22||deck||(width>=8.&&int((distance+length)/29.)>int(distance/29.)))){
      int poles=FMath::Max(1,int(length/31.));
      for(int j2=0;j2<poles;j2++){
       double k=(j2+.5)/poles;
       double sign=oneway?1:((j2+j+i)%2?-1:1);
       P post=a+delta*k+side*(deck?half:half+.37)*sign;
       if(onSquare)post.X=squareX(a+delta*k,width+approach(post.Y)+.54);
       double z=terrain(post);
       if(deck)z=FMath::Max(z,FMath::Lerp(ha,hb,k));
       bool surveyedLamp=false;
       if(nativeSites&&!deck)if(auto* fixed=lampSites.Find(key))for(P site:*fixed)
        if((post-site).SizeSquared()<81.){surveyedLamp=true;break;}
       if(!surveyedLamp&&(!deck||j%4==0)){
       b.box(Metal,post,z,.146,.146,8.25);
       b.box(Slate,post,z,.28,.28,.81);
       b.box(Concrete,post,z+.66,.295,.295,.102);
       b.beam(Metal,post-side*sign*1.2,side,z+8.09,2.65,.13,.18);
       b.beam(Slate,post-side*sign*2.36,side,z+7.94,1.16,.43,.2);
       b.beam(Light,post-side*sign*2.36,side,z+7.885,1.04,.39,.072);
       t.posts.Add(post);t.bulbs.Add(pos(post-side*sign*2.36,z+7.88));
       }
       if(deck&&j2==0){
        for(double rail:{-1.,1.}){
         P at=a+side*half*rail;
         for(double h:{.65,.98,1.18}){
          V A=pos(at,ha+h),B=pos(at+delta,hb+h),dz(0,0,.075);
          b.face(Metal,A,B,B+dz,A+dz);b.face(Metal,B,A,A+dz,B+dz);
         }
         for(double step2=0;step2<length;step2+=3.)b.box(Metal,at+dir*step2,FMath::Lerp(ha,hb,step2/length)+.51,.105,.105,.75);
        }
       }
      }
     }
     distance+=length;
    }
    a=end;ya=yb;
   }
  }
  if(roadDesign.n!=roadDesign.b.Num())return false;
  // Park tree positions are inferred. The street survey below has priority.
  TArray<FTransform> batches[11];auto& tr=batches[0];
  for(int y=5;y<995;y+=16)for(int x=5;x<995;x+=16){
   uint32 seed=(uint32(x+key.X*1000)*713u+uint32(y+key.Y*1000)*521u+uint32(x*y)*173u)%997;
   if(seed%5==0)continue;
   int sx=x+seed%10,sy=y+(seed/13)%10;
   const uint8* mask=grid.b.GetData()+4*((sy+12)*1024+sx+12);
   if(!mask[2]||mask[3]<84||mask[0]<76)continue;
   P p=t.origin+P(sx,sy);
   if((p-P(-13,68)).GetAbsMax()<285||courtClearing(p)||districtClear(p))continue;
   double size=.71+.056*(seed%11);
   tr.Emplace(FRotator(0,(seed*113)%360,0),pos(p,terrain(p)-.22)*100,V(size));
  }
  // Ferns on verified green ground, held clear of road and water margins.
  TArray<FTransform> herbs;
  for(int y=2;y<999;y+=5)for(int x=2;x<999;x+=5){
   uint32 mix=uint32(x+1000*key.X)*0x9e3779b9u+uint32(y+1000*key.Y)*0x85ebca6bu;
   mix=(mix^(mix>>16))*0x7feb352du;mix^=mix>>15;
   if(mix%5==0)continue;
   int sx=x+int((mix>>5)%5)-2,sy=y+int((mix>>11)%5)-2;
   const uint8* mask=grid.b.GetData()+4*((sy+12)*1024+sx+12);
   if(mask[2]<128||mask[1]||mask[3]<48||mask[0]<76)continue;
   P at=t.origin+P(sx+.5,sy+.5);
   if(courtClearing(at)||districtClear(at)||(at-P(-13,68)).GetAbsMax()<285)continue;
   double scale=.49+.007*((mix>>7)%128);
   double tiltX=terrain(at+P(.5,0))-terrain(at-P(.5,0));
   double tiltY=terrain(at+P(0,.5))-terrain(at-P(0,.5));
   auto axis=V(-tiltX,-tiltY,1.).GetSafeNormal();
   auto turn=FQuat::FindBetweenNormals(V::UpVector,axis)*FQuat(V::UpVector,(mix%360)*PI/180.);
   herbs.Emplace(turn,pos(at,terrain(at)+.015)*100.,V(scale,scale,scale*.86));
  }
  if(herbs.Num()){
   auto* comp=NewObject<UInstancedStaticMeshComponent>(owner);
   comp->SetStaticMesh(owner->CrownMeshes[15]);comp->SetMaterialByName(TEXT("M_Annual"),sprays[2][1]);
   comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);comp->SetCanEverAffectNavigation(false);
   comp->SetCullDistances(6100,8300);comp->SetCastShadow(true);
   comp->InstancingRandomSeed=1+(key.X+24)*1257+(key.Y+24)*17+13;
   comp->AddInstances(herbs,false,false,false);comp->RegisterComponent();t.planted[11]=comp;
  }
  t.spatial();
  int nt=file.i();if(nt<0||nt>50000)return false;
  if(nt>0||tr.Num()){

   for(int j=0;j<nt;j++){
    P p=file.point();int species=int(file.f());if(species<0||species>10)return false;
    double size=.68+.07*(j%5);if(species==7)size=.43;else if(species==3)size*=1.07;else if(species==1)size*=.91;
    // Surveyed medians can fall inside a continuous generated carriageway.
    P offset=p-t.origin;
    int tx=FMath::FloorToInt(offset.X)+12,ty=FMath::FloorToInt(offset.Y)+12;
    if(tx>=1&&ty>=1&&tx<1023&&ty<1023){
     auto* road=grid.b.GetData()+4*(ty*1024+tx)+3;
     bool hidden=!(road[0]|road[-4]|road[4]|road[-4096]|road[4096]);
     if(!nativeSites&&hidden)continue;
     if(nativeSites){
      bool borderPoint=offset.X<18||offset.X>982||offset.Y<18||offset.Y>982;
      if(hidden&&(borderPoint||t.type(p)==2||!pulseClear(t,p,.74)))continue;
      if(!hidden&&!borderPoint&&!pulseClear(t,p,.09)){++treesUnsafe;continue;}
      if(hidden)++treesReturned;
     }
    }
    t.boughs.Add(Tile::Bough{p,species,size});t.posts.Add(p);batches[species].Emplace(FRotator(0,(j*113)%360,0),pos(p,terrain(p))*100,pulseSize(p,species,size,false));
   }
   auto plant=[&](double x,double y,double size){
    P pt(x,y);if(cell(pt)!=key)return;
    t.posts.Add(pt);tr.Emplace(FRotator(0,int((x+y)*787)%360,0),pos(pt,terrain(pt)+.12)*100,V(size));
   };
   if(FMath::Abs(key.X)<2&&FMath::Abs(key.Y)<2){
    if(!priorSurvey){
     for(auto& q:plazaTrees){
      if(cell(q.p)!=key)continue;
      bool duplicate=false;
      for(auto& existing:t.boughs)if((existing.at-q.p).SizeSquared()<5.76){duplicate=true;break;}
      if(duplicate)continue;
      int type=q.species;
      // Species documented in the square planting plan. Positions assigned within beds are estimates.
      if(nativeSites){const int palette25[]={2,10,2,5,0,3,6,2,5,10};type=palette25[int(FMath::Abs(q.p.X*71.+q.p.Y*43.))%10];}
      t.posts.Add(q.p);t.boughs.Add(Tile::Bough{q.p,type,q.size});
      batches[type].Emplace(FRotator(0,int(q.p.Y*186)%360,0),pos(q.p,.17)*100,pulseSize(q.p,type,q.size,true));
     }
    }else for(int y=-92;y<395;y+=13){plant(y<200?-49:-26,y,.99);if(y<190&&y%58<30)plant(-40,y,.82);}
    if(!nativeSites)for(int y=-130;y<(originalCorner?400:275);y+=17)plant(35.+.031*y,y,.92);
    if(!nativeSites)for(int x=-250;x<300;x+=16){plant(x,-241,1.08);if(x<-50||x>40)plant(x,-158,.92);}
   }
   mappedItems(t,layer,b,batches);
   streetForest(t,key,batches);
  }
  int features=file.i();if(features<0||features>20000){t.clear();return false;}
  for(int j=0;j<features;j++){
   P p=file.point();int type=int(file.f());
   double z=terrain(p);
   if(type<=2)if(const auto* mark=layer.marks.Find(j)){
    districtPaint(b,*mark);t.cityMarks.Add(mark->p);continue;
   }
   if(type==3)continue;
   if(type==5){t.bulbs.Add(pos(p,z+7.19));b.box(Metal,p,z,.14,.14,7.2);b.box(Light,p,z+7.2,.44,.5,.12);continue;}
   double best=14.;P u(1,0),mid=p;double w=0;
   for(auto& road:t.roads){
    if(road.foot||road.bridge||road.w<2)continue;
    P d=road.b-road.a;P c=road.a+d*project(p,road.a,d);double r=(c-p).Size();
    if(r<best){best=r;mid=c;u=d.GetSafeNormal();w=road.w;}
   }
   if(w<2)continue;
   P v(-u.Y,u.X);
   if(type<=2){
    for(double x=-w+.45;x<w-.5;x+=.87){
     auto q=[&](double a,double c){P pt=mid+v*c+u*a;return pos(pt,terrain(pt)+.19);};
     b.face(Paint,q(-1.56,x),q(1.56,x),q(1.56,x+.43),q(-1.56,x+.43));
    }
   }
   // Controlled approaches are rendered by signals() with live phase state.
  }
  if(file.n!=file.b.Num()||!kerbTile(t,key,b)||!readAlleys(t,key)||!readShops(t,key)||!roadNames(b,key)||!boards(b,key)){t.clear();return false;}
  auto* material=surfaceMaterial(grid.b.GetData(),1024);
  if(!material){t.clear();return false;}
  measuredFurniture(t,key,b);
  districtFronts(t,layer,b);districtGround(t,layer,b);
  if(layer.data.n!=layer.data.b.Num()){t.clear();return false;}
  curbSites(t,b);t.mesh=b.finish(owner,true,material);transferLight(t,key,material);tiles.Add(key,MoveTemp(t));return true;
 }
 // A 480 m look-ahead keeps both sides of a tile seam resident before crossing.
 bool stream(P p,bool full=false){
  FIntPoint mid=cell(p);TSet<FIntPoint> need;
  for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
   FIntPoint k=mid+FIntPoint(i,j);
   double dx=FMath::Max(0.,FMath::Abs(p.X-(k.X+.5)*K)-500.);
   double dy=FMath::Max(0.,FMath::Abs(p.Y-(k.Y+.5)*K)-500.);
   if(available.Contains(k)&&FMath::Max(dx,dy)<(aerial?990.:480.))need.Add(k);
  }
  for(auto it=tiles.CreateIterator();it;++it)if(!need.Contains(it.Key())){it.Value().clear();it.RemoveCurrent();}
  if(!build(mid)){UE_LOG(LogTemp,Error,TEXT("CITY_TILE_BAD %d %d"),mid.X,mid.Y);return false;}
  for(auto k:need)if(!tiles.Contains(k)){if(!build(k)){UE_LOG(LogTemp,Error,TEXT("CITY_TILE_BAD %d %d"),k.X,k.Y);return false;}if(!full)break;}
  auto inRange=[&](FIntPoint k,int radius){return FMath::Abs(k.X-mid.X)<=radius&&FMath::Abs(k.Y-mid.Y)<=radius;};
  for(auto it=far.CreateIterator();it;++it)if(tiles.Contains(it.Key())||!inRange(it.Key(),4)){
   it.Value()->ClearAllMeshSections();it.Value()->DestroyComponent();it.RemoveCurrent();
  }
  for(auto it=stands.CreateIterator();it;++it)if(!inRange(it.Key(),2)){it.Value().clear();it.RemoveCurrent();}
  for(int j=-4;j<=4;j++)for(int i=-4;i<=4;i++){
   auto k=mid+FIntPoint(i,j);
   if(!available.Contains(k))continue;
   bool treesNeeded=inRange(k,2)&&!stands.Contains(k);
   bool district=!tiles.Contains(k)&&!far.Contains(k);
   if((treesNeeded||district)&&!middleDistance(k,treesNeeded,district))return false;
  }
  if(lastOuter!=mid)outerRing(mid);
  railGeometry(p);
  if(checking&&full){
   int total=0;for(auto& entry:stands)for(auto* c:entry.Value.trees)if(c)total+=c->GetInstanceCount();
   UE_LOG(LogTemp,Display,TEXT("LANDSCAPE_READY near %d far %d stands %d crowns %d"),tiles.Num(),far.Num(),stands.Num(),total);
  }
  return true;
 }
 bool within(P p)const{return inside(p,border);}
 static bool inside(P p,const TArray<P>& polygon){
  bool in=false;for(int i=0,j=polygon.Num()-1;i<polygon.Num();j=i++){
   P a=polygon[j],b=polygon[i];if((a.Y>p.Y)!=(b.Y>p.Y)&&p.X<a.X+(p.Y-a.Y)*(b.X-a.X)/(b.Y-a.Y))in=!in;
  }return in;
 }
 #include "MetroTerrace.inl"
 double surface(P p,bool& deck,bool snap=false)const{
  const double landZ=terrain(p);double h=landZ;deck=false;
  double best=1.e8;
  for(auto& item:tiles){
   auto& t=item.Value;if((t.origin+P(500,500)-p).GetAbsMax()>531)continue;
   for(const auto& s:t.roads){
    if(!s.bridge)continue;
    P a=s.b-s.a;double u=project(p,s.a,a);double dist=(s.a+u*a-p).Size();
    if(dist>s.w+.3)continue;
    double height=FMath::Max(landZ,FMath::Lerp(s.za,s.zb,u));
    if(!snap&&FMath::Abs(height-lastZ)>1.85)continue;
    double score=dist+(snap?0.:FMath::Abs(height-lastZ));
    if(score<best){best=score;deck=true;h=height;}
   }
  }double level=h+.137+(deck?0.:raised(p));
  if(!deck){level=timberHeight(p,level);if(car.walking)courtFloor(p,.24,&level);}
  if(car.walking&&!deck)if(const auto* spot=nearCoffee(p)){
   P q=spot->local(p);
   if(q.Y>=0.||FMath::Abs(q.X)<.95)level=coffeeLevel(*spot);
  }
  return level;
 }
 bool free(P p,double r,bool onDeck=false)const{
  const Tile* tile=tiles.Find(cell(p));if(!tile||(!onDeck&&tile->type(p)==2))return false;
  if((!onDeck&&(trunkHit(p,r)||timberFence(p,r)))||!courtFloor(p,r)||hitsColumn(p,r)||cornerBlocked(p,r)||(!onDeck&&plazaBlocked(p,r)))return false;
  if((p-P(11086.765,6841.645)).Size()<44+r||(p-P(992.27,2525.45)).Size()<10+r)return false;
  if((p-P(-3242.255,6028.14)).GetAbsMax()<32+r)return false;
  if(FMath::Abs(p.Y+216.4)<6+r&&p.X>-198&&p.X<218)return false;
  for(P at:{P(-7.72,120.4),P(-4.37,337.50)})if((p-at).GetAbsMax()<4.9+r)return false;
  for(auto& item:tiles){
   if((item.Value.origin+P(500,500)-p).GetAbsMax()>738)continue;
   if(!onDeck&&blockedByCar(item.Value,p,r))return false;
   if(!onDeck)for(V fixture:item.Value.publicFixtures)if((P(fixture.X,fixture.Y)-p).SizeSquared()<FMath::Square(fixture.Z+r))return false;
   if(!onDeck&&item.Value.alley.Num()){
    const Tile& zone=item.Value;
    FIntPoint lo=zone.bin(p-P(r+.85,r+.85)),hi=zone.bin(p+P(r+.85,r+.85));
    for(int j=lo.Y;j<=hi.Y;++j)for(int i=lo.X;i<=hi.X;++i)
     if(const auto* list=zone.alleyIndex.Find(FIntPoint(i,j)))for(int id:*list)
     {
      const auto& pole=zone.alley[id];
      if((pole.at-p).SizeSquared()<FMath::Square(r+.223))return false;
      if(pole.seed%5<2&&(pole.at+pole.n*.489-p).SizeSquared()<FMath::Square(r+.30))return false;
     }
   }
   if(!onDeck)for(P post:item.Value.streetPiers)if((p-post).SizeSquared()<FMath::Square(1.06+r))return false;
   if(auto* list=item.Value.boundsIndex.Find(item.Value.bin(p)))
    for(int i:*list){
     auto& b=item.Value.blocks[i];
     if(b.special==2||(b.palace&&gatePass(item.Key,i,p,r)))continue;
     if(b.special==1&&r<.5){
      auto a=SejongWalk::local(p.X,p.Y);
      if(a.u>=.1+r&&a.u<=SejongWalk::width-.1-r&&a.d<14.)continue;
     }
     if(b.coffee&&car.walking&&b.coffee->permits(p,r))continue;
     if(b.hit(p,r))return false;
    }
  }
  return true;
 }
 #include "MetroCrossing.inl"
 #include "MetroTraffic.inl"
 #include "MetroBus.inl"
 #include "MetroDuty.inl"
 #include "MetroNavigation.inl"
 #include "MetroShift.inl"
 #include "MetroAvatar.inl"
 #include "MetroRail.inl"
 #include "MetroRailReview.inl"
 #include "MetroRiver.inl"
 #include "MetroRiverReview.inl"
 #include "MetroBoulevardReview.inl"
 bool jump(P target,int selected){
  if(!available.Contains(cell(target))||!within(target))return false;
  if((target-here()).Size()>2300.&&GEngine)GEngine->ForceGarbageCollection(false);
  P old=here();if(!stream(target,true)){stream(old,true);return false;}
  double best=1.e12,angle=0,spawnHeight=0;P goal=target;
  for(auto& item:tiles)for(auto& s:item.Value.roads){
   if(s.foot||s.w<1.45)continue;
   P d=s.b-s.a;P posn=s.a+d*FMath::Clamp(project(target,s.a,d),.06,.94);
   double cost=(posn-target).Size()+FMath::Max(0.,3.-s.w)*2;
   if(cost>=best||cost>1100||!within(posn))continue;
   P forward=d.GetSafeNormal();
   if(!free(posn,1.05,s.bridge)||!free(posn+forward*1.75,.93,s.bridge)||!free(posn-forward*1.75,.93,s.bridge))continue;
   P lane=posn+P(-forward.Y,forward.X)*laneOffset(s);
   if(s.w>(oldPaint?3.:2.74)&&within(lane)&&free(lane,1.05,s.bridge)&&free(lane+forward*2.,1.,s.bridge)&&free(lane-forward*2.,1.,s.bridge))posn=lane;
   best=cost;goal=posn;angle=atan2(d.Y,d.X);
   // Lock to the selected carriageway even if an overpass crosses its footprint.
   spawnHeight=terrain(goal);
   if(s.bridge)spawnHeight=FMath::Max(spawnHeight,FMath::Lerp(s.za,s.zb,project(goal,s.a,d)));
  }
  if(best>=1.e12){stream(old,true);return false;}
  if(driverBrake){
   auto* body=owner->CarBody.Get();
   int slot=body->GetMaterialIndex(FName(TEXT("M_Diode")));
   if(slot>=0)body->SetMaterial(slot,owner->Palette[RearDiode].Get());
   driverBrake=false;
  }
  endJob();hideHero();headView=checking&&!shiftReview;zoomed=false;retireBus();withBus=false;passage={};clearRoute();selection=selected;car=Hongdae::Motion{};car.metropolitan=true;
  car.x=goal.X;car.y=goal.Y;car.heading=angle;orbit=0;tilt=0;first=cabRequested&&!checking;if(aerial)frameLandmark(selected);
  for(auto& m:traffic)m.retire();
  resetZebras();refill=0;generation=0;postCentre=P(1.e8,1.e8);resetPeople();
  parked=goal;parkYaw=angle;personal.motion={};blinker={};tracking=0;
  locate();reset=selected>=0?selected:current>=0?current:12;
  bool deck=false;lastZ=spawnHeight+.137;lastZ=surface(goal,deck);stream(goal,true);readLimit();
  if(auto* pc=Cast<APlayerController>(owner->GetController()))if(pc->PlayerCameraManager)pc->PlayerCameraManager->SetGameCameraCutThisFrame();
  return true;
 }
 void drive(double dt,Hongdae::Input keys){
  CityFleet::tune(bayIndex>=0?0:personal.model,car,keys);
  if(!car.walking){
   if((here()-limitSample).SizeSquared()>1.44||FMath::Abs(car.heading-limitAngle)>.19)readLimit();
   keys.drive=SeoulBoulevard::throttle(dt,car.speed,keys.drive,roadLimit,assistLimit,keys.brake);
  }
  if(!car.walking&&car.speed>=0.&&keys.drive>=0.){
   double gap=stopBeforeStripes(here(),P(cos(car.heading),sin(car.heading)),lastZ,car.speed);
   if(gap<car.speed*car.speed/18.+car.speed*FMath::Min(dt,.15)+.38){keys.brake=true;keys.drive=0.;}
  }
  if(keys.brake!=driverBrake){
   driverBrake=keys.brake;
   auto* body=owner->CarBody.Get();
   int slot=body->GetMaterialIndex(FName(TEXT("M_Diode")));
   if(slot>=0)body->SetMaterial(slot,owner->Palette[driverBrake?BrakeLamp:RearDiode].Get());
   if(checking&&driverBrake&&slot>=0)UE_LOG(LogTemp,Display,TEXT("PLAYER_BRAKING illuminated"));
  }
  tripPedal=keys.drive;
  P lastPoint=here();double oldHeading=car.heading,priorSpeed=car.speed;
  car.Step(dt,keys,[&](double x,double y){
   P p(x,y);bool deck=false;double h=surface(p,deck);
   if(!deck&&hitsDock(p,car.walking?.24:.89))return false;
   if(busBlock(p,car.walking?.25:1.96)||FMath::Abs(h-lastZ)>.85||!within(p)||!free(p,car.walking?.24:.92,deck))return false;
   if(!car.walking&&hitsPerson(p,here(),P(cos(car.heading),sin(car.heading)),h))return false;
   for(auto& m:traffic)if(m.live&&FMath::Abs(h-m.z)<2.5){
    P delta=p-m.point;P f=m.direction();
    if(FMath::Abs(delta|f)<(car.walking?2.5:4.25)&&FMath::Abs(cross(delta,f))<(car.walking?1.22:1.9)&&(p-m.point).SizeSquared()<(here()-m.point).SizeSquared())return false;
   }
   auto bounds=CityFleet::chassis[personal.model];
   if(!car.walking){
    P f(cos(car.heading),sin(car.heading));
    double nose=personal.model==2?1.17:1.49;
    if(!free(p+f*nose,.85,deck)||!free(p-f*nose,.85,deck))return false;
   }else if(!withBus&&!job.live()&&!Hongdae::VehicleVolume{parked.X,parked.Y,0.,parkYaw,bounds.length,bounds.width,bounds.height}.outside(p.X,p.Y,.245))return false;
   lastZ=h;return true;
  });
  if(!car.walking){
   double distance=(here()-lastPoint)|P(cos(oldHeading),sin(oldHeading));
   double curve=FMath::Abs(distance)>.0001?std::remainder(car.heading-oldHeading,2.*PI)/distance:tan(car.steer*.52)/car.wheelbase;
   blinker.update(dt,car.steer);
   personal.roll(distance,curve,dt,car.speed,priorSpeed);
  }
 }
 double woodlandEV=0.;
 void camera(float dt){
  P p=here();bool deck=false;
  details(p);showKerb(p);cycleStands(p);
  owner->SetActorLocation(pos(p,lastZ)*100.);
  if(!car.walking){
   parked=p;parkYaw=car.heading;
   P f(cos(parkYaw),sin(parkYaw));
   P side(-f.Y,f.X);
   auto d=SeoulMotor::hub[personal.design];double ground[4];
   for(int k=0;k<4;k++){
    P xyHub=p+f*(k<2?d.front:d.rear)+side*(k%2?d.track:-d.track);
    ground[k]=lastZ+FMath::Clamp(surface(xyHub,deck)-lastZ,-.39,.39);
   }
   double front=.5*(ground[0]+ground[1]),back=.5*(ground[2]+ground[3]);
   double slope=(front-back)/(d.front-d.rear);
   double bank=(ground[1]+ground[3]-ground[0]-ground[2])/(4.*d.track);
   personal.stance(owner->CarBody,p,front-d.front*slope,parkYaw,slope,bank,ground);
  }
  owner->CarBody->SetVisibility(!job.live()&&!withBus&&(!riding)&&(car.walking||!first||aerial),true);
  personal.indicators(owner,blinker.output());
  lightStreet();coffeeUpdate(dt);
  if(tracking&&!car.walking&&!aerial&&!first&&!photo&&!job.live()&&!withBus&&!riding&&!onTrain&&!onBoat&&bayIndex<0){
   hideCab();motorLens();return;
  }
  double shadeTarget=0.;
  if(car.walking&&!aerial&&heightSlot<0&&mood==0){
   if(const Tile* nearby=tiles.Find(cell(p));nearby&&nearby->type(p)==1){
    int foliage=0;
    for(int j=0;j<8;++j){
     double theta=j*PI*.25;
     if(trunkHit(p+P(cos(theta),sin(theta))*4.,3.65))++foliage;
    }
    shadeTarget=FMath::Min(1.11,.33+foliage*.17);
   }
  }
  woodlandEV=dt>0.?FMath::Lerp(woodlandEV,shadeTarget,1.-exp(-dt*3.)):shadeTarget;
  owner->Eye->PostProcessSettings.AutoExposureBias=roadEV+woodlandEV;
  if(seatMode()&&showCab(dt))return;
  hideCab();
  if(dutyMode){if(dutyView==1)dutyCab(dt);else{stowDutyCab();dutyCam();}return;}
  if(streetEye(dt))return;
  if(riding){busCamera();return;}
  double a=car.heading+orbit;
  V dir(cos(a),sin(a),0),eye=pos(p,lastZ+1.65),target;
  if(aerial){
   bool tall=(p-P(11086,6841)).Size()<370;
   eye=pos(p,lastZ+(tall?437.:227.)+elevation)-dir*(tall?711.:321.);
   target=pos(p,lastZ+(tall?278.:reset==28||reset==31?123.:38.));
  }
  else if(first||car.walking){eye.Z+=car.walking?0.:personal.model==3?.02:personal.model==1?-.21:-.36;target=eye+dir*12.+V(0,0,(tilt+(car.walking?stepGrade*.69:0.))*12.);}
  else{
   double arm=personal.model==3?8.78:7.65;
   for(double s=1.7;s<arm;s+=.45)if(!free(p-P(dir.X,dir.Y)*s,.18,true)||(lastZ<terrain(p)+3.&&trunkHit(p-P(dir.X,dir.Y)*s,.26))){arm=s-.4;break;}
   eye=pos(p,lastZ+1.1+arm*.28+(personal.model==3?1.:0.))-dir*arm;
   eye.Z=FMath::Max(eye.Z,terrain(P(eye.X,eye.Y))+1.15);
   target=pos(p,lastZ+.5+tilt*12.+(personal.model==3?.6:0.))+dir*7.;
  }
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());owner->Eye->SetFieldOfView(aerial?float(lens):79.f);
 }
 P initial;double simTime=0;
 #include "MetroParking.inl"
 #include "MetroFleetReview.inl"
 #include "MetroService.inl"
 #include "MetroAudio.inl"
 #include "MetroPhoto.inl"
 #include "MetroDriveReview.inl"
 #include "MetroLight.inl"
 #include "MetroLightStudy.inl"
 #include "MetroWeather.inl"
 #include "MetroSeasons.inl"
 #include "MetroLeafFall.inl"
 #include "MetroCockpit.inl"
 #include "MetroCabReview.inl"
 #include "MetroHomes.inl"
 #include "MetroPalace.inl"
 #include "MetroTaxi.inl"
 #include "MetroHeights.inl"
 #include "MetroMotors.inl"
 #include "MetroCycles.inl"
 #include "MetroAddresses.inl"
 #include "MetroSeasonReview.inl"
 #include "MetroParks.inl"
 #include "MetroCoffeeReview.inl"
 #include "MetroCrowdReview.inl"
 #include "MetroSkyReview.inl"
 #include "MetroWalkReview.inl"
 #include "MetroCornerReview.inl"
 #include "MetroBusReview.inl"
 #include "MetroDutyReview.inl"
 #include "MetroShiftReview.inl"
 #include "MetroPlazaReview.inl"
 #include "MetroPulsePlay.inl"
 #include "MetroPulseReview.inl"
 #include "MetroAtlasReview.inl"
 #include "MetroLocalWalks.inl"
 #include "MetroTowers.inl"
 void reviewTick(double dt);
};

AMetroGameMode::AMetroGameMode(){DefaultPawnClass=AMetroDriver::StaticClass();HUDClass=AMetroHUD::StaticClass();}
AMetroDriver::AMetroDriver(){
 PrimaryActorTick.bCanEverTick=true;
 SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Centre")));
 StreetMix=CreateDefaultSubobject<UAudioComponent>(TEXT("StreetMix"));StreetMix->SetupAttachment(RootComponent);
 StreetMix->bAutoActivate=false;StreetMix->bAllowSpatialization=false;
 Eye=CreateDefaultSubobject<UCameraComponent>(TEXT("View"));Eye->SetupAttachment(RootComponent);
 CarBody=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CityCar"));CarBody->SetupAttachment(RootComponent);
 CarBody->SetAbsolute(true,true,true);CarBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void AMetroDriver::BeginPlay(){
 Super::BeginPlay();
 City=MakeShared<FMetroScene>();auto& s=*City;s.owner=this;
 s.baselineLight=FParse::Param(FCommandLine::Get(),TEXT("BeforeLightStudy"));
 s.checking=FParse::Param(FCommandLine::Get(),TEXT("MetroReview"))&&IsRunningGame();
 CarBody->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Seoul/Meshes/SM_CarPaint.SM_CarPaint")));
 Atlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Seoul/SeoulAtlas.SeoulAtlas"));
 for(auto name:Metro::names){
  FString ref=FString::Printf(TEXT("/Game/Seoul/Materials/M_%s.M_%s"),name,name);
  Palette.Add(LoadObject<UMaterialInterface>(nullptr,*ref));}
 CrownMeshes.Add(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Seoul/Meshes/SM_WildOakA.SM_WildOakA")));
 CrownMeshes.Add(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Seoul/Meshes/SM_WildPineA.SM_WildPineA")));
 s.film=FParse::Param(FCommandLine::Get(),TEXT("StreetFilm"))&&IsRunningGame();
 s.runReview=FParse::Param(FCommandLine::Get(),TEXT("RunReview"))&&IsRunningGame();
 s.runCapture=s.runReview&&FParse::Param(FCommandLine::Get(),TEXT("RunFilm"));
 s.lightReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("LightReview"));
 s.checkWalking=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CrossReview"));
 s.captureWalk=s.checkWalking&&FParse::Param(FCommandLine::Get(),TEXT("CrossFilm"));
 s.cornerReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CornerReview"));
 s.originalCorner=s.cornerReview&&FParse::Param(FCommandLine::Get(),TEXT("BeforeCorner"));
 s.courtFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CourtFilm"));
 s.busFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BusFilm"));
 s.busReview=s.busFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BusReview")));
 s.shiftFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ShiftFilm"));
 s.shiftReview=s.shiftFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ShiftReview")));
 s.parade=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("AllOrders"));
 s.inTraffic=s.parade&&FParse::Param(FCommandLine::Get(),TEXT("ShiftTraffic"));
 s.railReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("RailReview"));
 s.railFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("RailFilm"));
 s.hanReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HanReview"));
 s.hanFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HanFilm"));
 s.blvdReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BoulevardReview"));
 s.blvdFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BoulevardFilm"));
 s.fleetFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("FleetFilm"));
 s.seasonFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SeasonFilm"));
 s.seasonReview=s.seasonFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SeasonReview")));
 s.weatherFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("WeatherFilm"));
 s.weatherReview=s.weatherFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("WeatherReview")));
 s.fleetReview=s.fleetFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("FleetReview")));
 s.kerbFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ParkingFilm"));
 s.parkingTest=s.kerbFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ParkingReview")));
 s.earlierKerb=FParse::Param(FCommandLine::Get(),TEXT("EarlierKerb"));
 s.alleyTour=FParse::Param(FCommandLine::Get(),TEXT("AlleyTour"));
 s.plainAlleys=FParse::Param(FCommandLine::Get(),TEXT("EarlierAlleys"));
 s.previousFront=FParse::Param(FCommandLine::Get(),TEXT("EarlierFronts"));
 s.oldPaint=s.blvdReview&&FParse::Param(FCommandLine::Get(),TEXT("EarlierPaint"));
 s.photoFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("FrontFilm"));
 s.photoReview=s.photoFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ArchitectureReview")));
 s.cabFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CockpitFilm"));
 s.cabReview=s.cabFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CockpitReview")));
 s.estateFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("EstateFilm"));
 s.estateReview=s.estateFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("EstateReview")));
 s.olderHomes=s.estateReview&&FParse::Param(FCommandLine::Get(),TEXT("EarlierHomes"));
 s.addressReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("AddressReview"));
 s.palaceFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PalaceFilm"));
 s.palaceHike=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PalaceHike"));
 s.palaceReview=s.palaceHike||s.palaceFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PalaceReview")));
 s.earlierPalace=s.palaceReview&&FParse::Param(FCommandLine::Get(),TEXT("EarlierPalace"));
 s.taxiFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("TaxiFilm"));
 s.taxiReview=s.taxiFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("TaxiReview")));
 s.heightFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HeightFilm"));
 s.heightReview=s.heightFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HeightReview")));
 s.earlierRoofs=s.heightReview&&FParse::Param(FCommandLine::Get(),TEXT("EarlierRoofs"));
 s.motorFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("MotorFilm"));
 s.motorReview=s.motorFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("MotorReview")));
 s.linkReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BikeLinks"));
 s.cycleFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BikeFilm"));
 s.cycleReview=s.linkReview||s.cycleFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BikeReview")));
 s.parkFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ParkFilm"));
 s.parkReview=s.parkFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ParkReview")));
 s.coffeeFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CoffeeFilm"));
 s.coffeeReview=s.coffeeFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CoffeeReview")));
 s.crowdFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CrowdFilm"));
 s.crowdReview=s.crowdFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CrowdReview")));
 s.dutyFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("DutyFilm"));
 s.dutyReview=s.dutyFilm||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("DutyReview")));
 s.checking|=s.dutyReview||s.crowdReview||s.coffeeReview||s.parkReview||s.cycleReview||s.motorReview||s.heightReview||s.taxiReview||s.palaceReview||s.addressReview||s.estateReview||s.cabReview||s.seasonReview||s.weatherReview||s.fleetReview||s.parkingTest||s.photoReview||s.blvdReview||s.blvdFilm||s.hanReview||s.hanFilm||s.railFilm||s.railReview||s.shiftReview||s.busReview||s.courtFilm||s.cornerReview||s.film||s.runReview||s.lightReview||s.checkWalking;
 s.surveyReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SurveyReview"));
 s.priorSurvey=s.surveyReview&&FParse::Param(FCommandLine::Get(),TEXT("BeforeSurvey"));
 s.pulseReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PulseReview"));
 s.nativeSites=!s.priorSurvey;
 s.atlasReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("DistrictReview"));
 s.noDistricts=s.priorSurvey||FParse::Param(FCommandLine::Get(),TEXT("BeforeDistricts"));
 s.omitRegister=s.noDistricts||FParse::Param(FCommandLine::Get(),TEXT("BeforeRegister"));
 s.checkAllLanes=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("LaneStarts"));s.checking|=s.checkAllLanes;
 s.registerTest=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("LaneReview"));s.checking|=s.atlasReview||s.registerTest;
 s.studyLight=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("LightStudy"));
 s.checking|=s.studyLight||s.surveyReview||s.pulseReview;
 s.oldFeet=FParse::Param(FCommandLine::Get(),TEXT("OriginalShoes"));
 if(!s.readClearing()||!s.readEstateSurvey()||!s.readLocalWalks()||!s.readDistrictVisits()||!s.pulseInput()||!s.readSurvey()||!s.index()||!s.readAddresses()||!s.loadFleet()||!s.kerbData()||!s.loadRoads()||CrownMeshes.Contains(nullptr)||!Atlas||Palette.Contains(nullptr)||!CarBody->GetStaticMesh()||!s.lighting()||!s.heritage()||!s.readCorner()||!s.readWalks()||!s.wardrobe()||!s.weatherData()||!s.seasonsData()||!s.loadZebras()||!s.setupBuses()||!s.loadHero()||!s.loadCycles()||!s.loadShift()||!s.readRail()||!s.readHan()){
  UE_LOG(LogTemp,Error,TEXT("CITY_DATA_ERROR Atlas %d materials %d"),int(Atlas!=nullptr),Palette.Num());
  if(s.checking)FPlatformMisc::RequestExit(false);
  return;
 }
 s.landmarks();s.fleet();if(s.nativeSites)s.squarePaths();
 s.ready=s.jump(s.stops[12].point,12);
 int32 visit=0;
 if(s.ready&&FParse::Value(FCommandLine::Get(),TEXT("SeasonTrip="),visit)&&visit>=1&&visit<=8)s.takeTrip(visit-1);
 int32 atHour=-1;
 if(s.ready&&FParse::Value(FCommandLine::Get(),TEXT("WeatherHour="),atHour)&&atHour>=0&&atHour<8784)s.setHour(atHour);
 if(s.ready&&FParse::Param(FCommandLine::Get(),TEXT("DriverSeat")))s.first=s.cabRequested=true;
 if(s.checking){
  s.review=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("MetroReview")/FGuid::NewGuid().ToString());
  IFileManager::Get().MakeDirectory(*s.review,true);
  if(!s.ready)FPlatformMisc::RequestExit(false);
 }
 if(s.ready){
  int32 motorIndex=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("RoadCar="),motorIndex)&&motorIndex>=1&&motorIndex<=6){
   s.selectCar(motorIndex-1,6);s.illuminate(0);s.tracking=1;
  }
  if(!s.checking&&FParse::Param(FCommandLine::Get(),TEXT("Gwanghwamun")))s.jump(s.stops[25].point,25);
  if(!s.checking&&FParse::Param(FCommandLine::Get(),TEXT("PlazaWalk")))s.plazaStart();
  int32 townVisit=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("LocalWalk="),townVisit)&&townVisit>=1&&townVisit<=25)s.nextLane(townVisit-1);
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("DistrictWalk="),townVisit)&&townVisit>=1&&townVisit<=25)
   if(!s.districtStart(townVisit-1))s.flash(TEXT("Choose a district on the map"));
  int32 requestedTime=3320;
  bool specified=FParse::Value(FCommandLine::Get(),TEXT("SeoulHour="),requestedTime);
  if(!s.checking&&s.dateIndex<0&&(specified||!FParse::Param(FCommandLine::Get(),TEXT("ClassicSky")))){
   for(int i=0;i<7;i++)if(s.sceneHours[i]==requestedTime)s.scenePick=i;
   s.pulseHour(requestedTime);
  }
  s.camera(0);s.startAudio();
  int32 busDistrict=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("BusDriver="),busDistrict)&&busDistrict>0&&busDistrict<=25)
   if(!s.startDuty(s.dutyList[busDistrict-1]))s.flash(TEXT("Departure unavailable"));
  int32 streetDistrict=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("StreetWalk="),streetDistrict)&&streetDistrict>0&&streetDistrict<=25)
   if(!s.streetStart(streetDistrict-1))s.flash(TEXT("Street unavailable"));
  int32 coffeeDistrict=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("Coffee="),coffeeDistrict)&&coffeeDistrict>0&&coffeeDistrict<=25)
   if(!s.coffeeStart(coffeeDistrict-1))s.flash(TEXT("Coffee shop unavailable"));
  int32 parkDistrict=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("ParkWalk="),parkDistrict)&&parkDistrict>0&&parkDistrict<=25)
   if(!s.parkStart(parkDistrict-1))s.flash(TEXT("Trail unavailable"));
  int32 rideDistrict=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("BikeTrip="),rideDistrict)&&rideDistrict>=1&&rideDistrict<=25){
   s.illuminate(0);s.beginLink(rideDistrict-1);
  }
  int32 station=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("BikeStation="),station)){
   s.illuminate(0);
   if(!s.startBike(s.dockNumber(station)))s.flash(TEXT("Bike station unavailable"));
  }
  if(!s.checking&&FParse::Param(FCommandLine::Get(),TEXT("Taxi")))s.taxiBoard();
  int32 heightStart=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("Rooftop="),heightStart)&&heightStart>=1&&heightStart<=25){
   s.illuminate(0);s.goHeight(heightStart-1);
  }
  int32 royalStop=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("Palace="),royalStop)&&royalStop>=1&&royalStop<=12){
   s.illuminate(0);s.seeControls=true;s.goPalace(royalStop-1);
  }
  int32 zone=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("Apartment="),zone)&&zone>=1&&zone<=25){
   s.illuminate(0);s.seeControls=true;s.visitEstate(zone-1);
  }
 }
 UE_LOG(LogTemp,Display,TEXT("FRONT_READY panels %d trim %d prior %d"),s.newFacades,s.detailsDrawn,int(s.previousFront));
 UE_LOG(LogTemp,Display,TEXT("CITY_READY %d at %.2f %.2f"),int(s.ready),s.car.x,s.car.y);
}
struct FCityLayout{
 double left,top,size,list,row,w;
 FCityLayout(double X,double Y){
  size=FMath::Min(X*.68,Y*.95);left=(X-size*1.41)*.5;top=(Y-size)*.5;
  list=left+size+.035*size;row=size*.034;w=size*.37;
 }
 P screen(P p)const{return P(left,top)+(p+P(20000,19000))*(size/40000.);}
 int pick(P mouse)const{
  if(mouse.X>=list&&mouse.X<=list+w&&mouse.Y>=top+size*.1)return int((mouse.Y-top-size*.1)/row);
  return -1;
 }
};
void AMetroDriver::Tick(float dt){
 Super::Tick(dt);if(!City||!City->ready)return;auto& s=*City;
 if(s.studyLight){s.lightStudyTick(dt);return;}
 if(s.dutyReview){s.dutyCheck(dt);return;}
 if(s.crowdReview){s.crowdTest(dt);return;}
 if(s.coffeeReview){s.coffeeTest(dt);return;}
 if(s.parkReview){s.parkTest(dt);return;}
 if(s.linkReview){s.trialLinks();return;}
 if(s.cycleReview){s.bikeTest(dt);return;}
 if(s.motorReview){s.motorTest(dt);return;}
 if(s.heightReview){s.heightTest(dt);return;}
 if(s.taxiReview){s.taxiTest(dt);return;}
 if(s.palaceReview){s.palaceTest(dt);return;}
 if(s.addressReview){s.addressTest(dt);return;}
 if(s.estateReview){s.estateTest(dt);return;}
 if(s.cabReview){s.checkCab(dt);return;}
 if(s.seasonReview){s.seasonTest(dt);return;}
 if(s.weatherReview){s.weatherTest(dt);return;}
 if(s.fleetReview){s.inspectFleet(dt);return;}
 if(s.kerbFilm){s.filmParking(dt);return;}
 if(s.parkingTest){s.reviewParking(dt);return;}
 if(s.photoReview){s.photoTest(dt);return;}
 if(s.blvdFilm){s.streetFilm(dt);return;}
 if(s.blvdReview){s.streetCheck(dt);return;}
 if(s.hanFilm){s.recordHan(dt);return;}
 if(s.hanReview){s.inspectHan(dt);return;}
 if(s.railFilm){s.recordTrains(dt);return;}
 if(s.railReview){s.inspectTrains(dt);return;}
 if(s.shiftReview){s.reviewShift(dt);return;}
 if(s.busFilm){s.recordBus(dt);return;}
 if(s.busReview){s.inspectBus(dt);return;}
 if(s.courtFilm){s.recordCourt(dt);return;}
 if(s.cornerReview){s.inspectCorner(dt);return;}
 if(s.checkWalking){s.inspectCrossings(dt);return;}
 if(s.lightReview){s.checkLight(dt);return;}
 if(s.runReview){s.trial(dt);return;}
 if(s.film){s.record(dt);return;}
 if(s.checkAllLanes){s.auditLaneStarts();return;}
 if(s.registerTest){s.checkLanes(dt);return;}
 if(s.atlasReview){s.districtTest(dt);return;}
 if(s.pulseReview){s.pulseTest(dt);return;}
 if(s.surveyReview){s.surveyTest(dt);return;}
 if(s.checking){s.reviewTick(dt);return;}
 ON_SCOPE_EXIT { if(!s.seatMode())s.hideCab();s.cycleYear();s.leafFall(dt);if(s.dateIndex>=0||s.veil->IsVisible())s.rainField(dt); };
 auto* pc=Cast<APlayerController>(GetController());if(!pc)return;
 auto press=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto down=[pc](FKey k){return pc->IsInputKeyDown(k);};
 auto toggle=[&](){
  s.map=!s.map;s.homeDigits.Reset();pc->bShowMouseCursor=s.map;
  if(s.map)s.selection=s.current>=0?s.current:12;
  if(s.map)pc->SetInputMode(FInputModeGameAndUI());else pc->SetInputMode(FInputModeGameOnly());
 };
 if(s.dutyMode){s.dutyKeys(pc,dt);return;}
 if(s.rental>=0){s.bikeInput(pc,dt);return;}
 if(s.heightSlot>=0){s.heightKeys(pc,dt);return;}
 if(s.taxi.state!=SeoulTaxi::Free){s.taxiInput(pc,dt);return;}
 if(!s.almanac&&!s.photo&&!s.dispatch&&!s.schedule&&!s.railMenu&&!s.riverBoard&&!s.onBoat&&!s.onTrain&&!s.riding&&s.bayIndex<0&&s.passage.slot<0&&press(EKeys::Y)&&(s.map||down(EKeys::LeftShift)||down(EKeys::RightShift))){
  if(s.withBus||s.job.live()||s.routing()){s.flash(TEXT("Finish the route first"));return;}
  int district=s.map?s.selection:s.current;
  int index=s.closestDock(s.here());
  if(s.map||(s.here()-s.docks[index].centre).Size()>100.)index=s.cycleStops[district>=0&&district<25?district:12];
  if(s.map)toggle();
  if(!s.startBike(index))s.flash(TEXT("Bike unavailable"));
  return;
 }
 if(!s.almanac&&!s.photo&&!s.dispatch&&!s.schedule&&!s.railMenu&&!s.riverBoard&&!s.onBoat&&!s.onTrain&&!s.riding&&s.bayIndex<0&&s.passage.slot<0&&press(EKeys::F)&&(s.map||down(EKeys::LeftShift)||down(EKeys::RightShift))){
  int district=s.map?s.selection:s.current;
  if(s.map)toggle();
  if(s.withBus||s.job.live()||s.routing())s.flash(TEXT("Finish the current route first"));
  else if(!s.goHeight(district<0||district>=25?12:district))s.flash(TEXT("Rooftop unavailable"));
  return;
 }
 if(!s.almanac&&!s.photo&&!s.map&&!s.dispatch&&!s.schedule&&!s.railMenu&&!s.riverBoard&&!s.onBoat&&!s.onTrain&&!s.riding&&s.bayIndex<0&&s.passage.slot<0&&press(EKeys::T)&&(down(EKeys::LeftShift)||down(EKeys::RightShift))){
  if(s.withBus||s.job.live()||s.routing())s.flash(TEXT("Finish the current route first"));
  else s.taxiBoard();
  return;
 }
 if(!s.almanac&&!s.photo&&!s.map&&!s.dispatch&&!s.schedule&&!s.railMenu&&!s.riverBoard&&!s.onBoat&&!s.onTrain&&!s.riding&&s.bayIndex<0&&s.passage.slot<0&&s.pulseControl(pc,dt))return;
 if(s.almanac||(!s.photo&&!s.map&&!s.dispatch&&!s.schedule&&!s.railMenu&&!s.riverBoard&&!s.onBoat&&!s.onTrain&&!s.riding&&s.bayIndex<0&&s.passage.slot<0&&press(EKeys::J)&&(down(EKeys::LeftShift)||down(EKeys::RightShift)))){s.calendarInput(pc,dt);s.audio(0,false);return;}
 if(s.photo){s.lensInput(pc,dt);return;}
 if(s.bayIndex>=0){
  if(press(EKeys::J)){s.illuminate((s.mood+1)%3);s.lightStreet();}
  if(press(EKeys::N)){s.muted=!s.muted;StreetMix->SetVolumeMultiplier(s.muted?0.f:.8f);}
  s.audio(double(down(EKeys::W))-double(down(EKeys::S)),down(EKeys::SpaceBar));
  s.parkingInput(pc,dt);return;
 }
 if(s.bayIndex<0&&!s.dispatch&&!s.onBoat&&!s.riverBoard&&!s.onTrain&&!s.railMenu&&!s.schedule&&!s.map&&!s.riding&&s.passage.slot<0&&press(EKeys::C)){
  if(!s.car.walking&&!s.withBus&&!s.job.live()&&(down(EKeys::LeftShift)||down(EKeys::RightShift))){s.changeLens();s.camera(0);return;}
  if(s.withBus||s.job.live()||s.routing())s.flash(TEXT("Finish the route before using photo mode"),2.);
  else s.enterLens();
  return;
 }
 if(s.dispatch){s.boardInput(pc);return;}
 if(s.riverBoard||s.onBoat){s.riverInput(pc,dt);return;}
 if(!s.map&&!s.onTrain&&!s.railMenu&&!s.schedule&&s.passage.slot<0&&press(EKeys::O)){s.riverBoard=true;return;}
 if(s.railMenu||s.onTrain){s.railInput(pc,dt);return;}
 if(!s.map&&!s.schedule&&s.passage.slot<0&&press(EKeys::I)){s.railMenu=true;return;}
 if(!s.schedule&&s.passage.slot<0&&press(EKeys::P)){
  s.openBoard();if(s.map){s.browse=FMath::Clamp(s.selection,0,24);toggle();}
  return;
 }
 if(s.schedule){s.scheduleKeys(pc);return;}
 if(!s.map&&s.passage.slot<0&&press(EKeys::G)){s.schedule=true;s.findLine.Empty();s.searchBus();return;}
 s.notice-=dt;
 if(s.passage.slot>=0){
  s.throughDoor(dt);s.audio(0.,false);s.bustle(dt);s.footfall(dt);s.camera(dt);return;
 }
 if(press(EKeys::J)){
  s.illuminate((s.mood+1)%3);s.autoHour=false;
  s.flash(s.mood==0?TEXT("Daylight"):s.mood==1?TEXT("After rain"):TEXT("Blue hour"));
  s.lightStreet();
 }
 if(press(EKeys::N)){
  s.muted=!s.muted;StreetMix->SetVolumeMultiplier(s.muted?0.f:.8f);
  s.msg=s.muted?TEXT("Street audio off"):TEXT("Street audio on");s.notice=1.8;
 }
 s.audio(double(down(EKeys::W))-double(down(EKeys::S)),down(EKeys::SpaceBar));
 if(press(EKeys::H)){UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Seoul/Hongdae")));return;}
 if(press(EKeys::Tab)||press(EKeys::M)||(s.map&&press(EKeys::Escape)))toggle();
 if(!s.map&&!s.job.live()&&!s.withBus&&!s.riding&&!s.car.walking&&press(EKeys::Z)){
  s.swapCar(down(EKeys::LeftShift)||down(EKeys::RightShift));return;
 }
 if(!s.map&&!s.job.live()&&!s.routing()&&!s.withBus&&!s.riding&&press(EKeys::X)){
  if(!s.openBay(s.current<0?12:s.current))s.flash(TEXT("No parking session"),2.);
  return;
 }
 auto go=[&](P target,int ix){
  if(!s.riding&&!s.job.live()&&(down(EKeys::LeftShift)||down(EKeys::RightShift))){
   if(s.guide(target,ix>=0?s.stops[ix].name:FString(TEXT("Map pin")))){
    if(s.map)toggle();
    s.aerial=false;s.orbit=0;s.flash(TEXT("Route set"),1.8);
   }
   return;
  }
  if(s.jump(target,ix)){
   s.msg=ix>=0?s.stops[ix].name:TEXT("Street selected");s.notice=2.;
   if(s.map)toggle();
  }else{s.msg=TEXT("Choose a street closer to a road");s.notice=3.;}
 };
 if(s.map){
  if(press(EKeys::I)){
   if(s.withBus||s.job.live()||s.routing()||s.riding){s.flash(TEXT("Finish the route first"));return;}
   int town=s.selection;
   bool local=down(EKeys::LeftShift)||down(EKeys::RightShift);if(town>=0&&town<25&&(local?s.nextLane(town):s.districtStart(town))){toggle();s.flash(s.stops[town].name+FString(local?TEXT("   /   Neighborhood walk"):TEXT("   /   District walk")),2.5);}
   else s.flash(TEXT("Select a district first"));
   return;
  }
  if(press(EKeys::D)){
   if(s.withBus||s.job.live()||s.routing()||s.riding){s.flash(TEXT("Finish the route first"));return;}
   if(s.selection>=0&&s.selection<25){int id=s.selection;toggle();s.startDuty(s.dutyList[id]);}
   return;
  }
  if(press(EKeys::L)){
   if(s.withBus||s.job.live()||s.routing()||s.riding){s.flash(TEXT("Finish the route first"));return;}
   if(s.selection>=0&&s.selection<25&&s.streetStart(s.selection)){toggle();s.flash(TEXT("Street walk   /   R   Return to district"));}
   else s.flash(TEXT("Street unavailable"));
   return;
  }
  if(press(EKeys::K)){
   if(s.withBus||s.job.live()||s.routing()||s.riding){s.flash(TEXT("Finish the route first"));return;}
   if(s.selection>=0&&s.selection<25&&s.coffeeStart(s.selection)){toggle();s.flash(TEXT("Walk in   /   E at the counter"));}
   else s.flash(TEXT("Cafe unavailable"));
   return;
  }
  if(press(EKeys::G)){
   if(s.withBus||s.job.live()||s.routing()||s.riding){s.flash(TEXT("Finish the route first"));return;}
   if(s.selection>=0&&s.selection<25&&s.parkStart(s.selection)){toggle();s.flash(TEXT("Park walk   /   R   Return to district"));}
   else s.flash(TEXT("Trail unavailable"));
   return;
  }
  const FKey digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
  const FKey pad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
  for(int j=0;j<10;j++)if(press(digits[j])||press(pad[j])){s.digitHome(j);s.notice=0;}
  if(press(EKeys::BackSpace)){s.digitHome(-1);s.notice=0;}
  if(press(EKeys::Up)||press(EKeys::Down)||press(EKeys::U)||press(EKeys::LeftMouseButton))s.homeDigits.Reset();
  if(press(EKeys::Enter)&&!s.homeDigits.IsEmpty()){
   if(s.goHome(down(EKeys::LeftShift)||down(EKeys::RightShift)))toggle();
   return;
  }
  if(press(EKeys::U)&&s.chooseBus(s.selection)){toggle();return;}
  if(press(EKeys::Up))s.selection=(s.selection+24)%25;
  if(press(EKeys::Down))s.selection=(s.selection+1)%25;
  if(press(EKeys::Enter)&&s.selection>=0)go(s.stops[s.selection].point,s.selection);
  float x,y;
  if(press(EKeys::LeftMouseButton)&&pc->GetMousePosition(x,y)){
   int w,h;pc->GetViewportSize(w,h);FCityLayout l(w,h);int ix=l.pick(P(x,y));
   if(ix>=0&&ix<25)go(s.stops[ix].point,ix);
   else if(x>=l.left&&x<l.left+l.size&&y>=l.top&&y<l.top+l.size){
    P p=(P(x,y)-P(l.left,l.top))*(40000/l.size)-P(20000,19000);
    int n=-1;for(int i=0;i<25;i++)if((s.stops[i].point-p).Size()<550)n=i;
    go(n<0?p:s.stops[n].point,n);
   }
  }
  return;
 }
 FKey hot[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven};
 for(int i=0;i<7;i++)if(press(hot[i]))go(s.stops[25+i].point,25+i);
 if(press(EKeys::Nine)||press(EKeys::Zero)||press(EKeys::K)){
  int destination=press(EKeys::Nine)?0:press(EKeys::Zero)?1:2;
  if(!s.visitCourt(destination))s.flash(TEXT("Approach blocked"),2.);
  return;
 }
 if(press(EKeys::Eight))go(s.stops[16].point,16);
 if(s.job.live()&&press(EKeys::R)){s.beginJob(s.job.id);return;}
 if(s.job.live()&&press(EKeys::Escape)){s.jump(s.here(),-1);return;}
 if(press(EKeys::R)){int n=s.reset;go(s.stops[n].point,n);}
 if(press(EKeys::Y)&&!s.boardBus())s.flash(TEXT("Wait by the open front door"),2.);
 if(s.riding){
  if(press(EKeys::V))s.viewBus=(s.viewBus+1)%4;
  if(press(EKeys::B))s.hide=!s.hide;
  if(press(EKeys::Q)&&!s.car.walking&&!s.aerial){
  s.assistLimit=!s.assistLimit;
  s.flash(s.assistLimit?TEXT("Speed limiter on where mapped"):TEXT("Speed limiter off"),1.8);
 }
 if(press(EKeys::L))s.showKeys=!s.showKeys;
  s.rideTick(dt);return;
 }
 if(press(EKeys::U)){if(!s.chooseBus())s.flash(TEXT("No nearby bus"),2.);return;}
 if(s.withBus&&press(EKeys::E)&&s.entryDoor()<0){s.jump(s.here(),-1);return;}
 if(!s.car.walking&&!s.withBus&&!s.job.live()&&!s.aerial)s.blinkKeys(pc);
 if(press(EKeys::F)){s.tracking=0;s.aerial=!s.aerial;s.car.speed=0;s.orbit=s.tilt=0;if(s.aerial)s.frameLandmark(s.reset);}
 if(s.aerial){
  s.lensGoal=FMath::Clamp(s.lensGoal+(int(press(EKeys::MouseScrollDown))-int(press(EKeys::MouseScrollUp)))*6.+(int(down(EKeys::S))-int(down(EKeys::W)))*36.*dt,29.,90.);
  s.lens=FMath::Lerp(s.lens,s.lensGoal,1.-exp(-10.*dt));
  s.elevation=FMath::Clamp(s.elevation+(int(down(EKeys::Up))-int(down(EKeys::Down)))*122.*dt,-86.,375.);
  s.orbit+=(int(down(EKeys::D))-int(down(EKeys::A)))*dt*.47;
 }
 if(!s.job.live()&&press(EKeys::T)){
  if(s.routing()){s.clearRoute();s.flash(TEXT("Route cleared"),1.4);}
  else if(s.beginRun()){s.aerial=false;s.orbit=0;}
 }
 if(press(EKeys::Q)&&!s.car.walking&&!s.aerial){
  s.assistLimit=!s.assistLimit;
  s.flash(s.assistLimit?TEXT("Speed limiter on where mapped"):TEXT("Speed limiter off"),1.8);
 }
 if(press(EKeys::L))s.showKeys=!s.showKeys;
 if(press(EKeys::V)){s.tracking=0;
  if(s.car.walking)s.headView=!s.headView;
  else{
   bool modelled=!(down(EKeys::LeftShift)||down(EKeys::RightShift));
   s.first=!s.first||s.cabRequested!=modelled;s.cabRequested=modelled&&s.first;s.orbit=s.tilt=0;
  }
 }
 if(s.seatMode()&&press(EKeys::BackSpace))s.wipeOnce=true;
 if(s.car.walking&&!s.aerial&&(press(EKeys::MouseScrollUp)||press(EKeys::MouseScrollDown)))s.zoomed=press(EKeys::MouseScrollUp);
 if(press(EKeys::B))s.hide=!s.hide;
 if(press(EKeys::E)&&!s.aerial){
  if(s.serveCoffee())return;
  if(s.useJob())return;
  if(s.entryDoor()>=0){s.useDoor();return;}
  if(s.car.walking){
   if((s.here()-s.parked).Size()<5){s.car.walking=false;s.car.speed=0;s.car.x=s.parked.X;s.car.y=s.parked.Y;s.car.heading=s.parkYaw;s.lastZ=CarBody->GetComponentLocation().Z*.01;}
   else{s.notice=2.;s.msg=TEXT("Move closer to the car");}
  }else if(FMath::Abs(s.car.speed)<1.){
   for(double sign:{1.,-1.}){
    P p=s.here()+P(-sin(s.car.heading),cos(s.car.heading))*1.75*sign;
    bool deck=false;double z=s.surface(p,deck);
    if(!s.busBlock(p,.32)&&s.free(p,.3,deck)&&FMath::Abs(z-s.lastZ)<1.2){s.car.walking=true;s.tracking=0;s.blinker={};s.car.speed=0;s.car.x=p.X;s.car.y=p.Y;s.lastZ=z;break;}
   }
  }else{s.notice=2;s.msg=TEXT("Stop before getting out");}
 }
 float dx=0,dy=0;pc->GetInputMouseDelta(dx,dy);
 if(s.job.hand())dx=dy=0;
 if(s.car.walking&&!s.aerial&&!down(EKeys::LeftMouseButton)){
  s.car.lookOnFoot(dx);if(!s.job.hand()&&s.job.step!=FMetroScene::Duty::Pickup)s.orbit*=exp(-4.*dt);
 }
 else if(down(EKeys::LeftMouseButton)||s.aerial)s.orbit+=dx*.004;
 else s.orbit*=exp(-5*dt);
 if(s.car.walking||down(EKeys::LeftMouseButton))s.tilt=FMath::Clamp(s.tilt-dy*.003,-.75,1.5);
 else s.tilt*=exp(-5*dt);
 if(!s.aerial){
  Hongdae::Input keys;keys.drive=double(down(EKeys::W))-double(down(EKeys::S));keys.turn=double(down(EKeys::D))-double(down(EKeys::A));keys.run=down(EKeys::LeftShift);keys.brake=down(EKeys::SpaceBar);
  s.guiding=s.waiting=false;
  if(!s.job.hand()){
   if(s.job.step==FMetroScene::Duty::Moving&&keys.brake)s.assistStep(dt,keys.run);
   else s.drive(dt,keys);
  }
 }
 s.tickOrder(dt);s.stream(s.here());s.navigator(dt);s.updateIn-=dt;if(s.updateIn<=0)s.locate();s.bustle(dt);s.footfall(dt);s.camera(dt);
}
void AMetroHUD::DrawHUD(){
 Super::DrawHUD();
 auto* driver=Cast<AMetroDriver>(GetOwningPawn());if(!Canvas||!driver||!driver->City)return;
 auto& s=*driver->City;const double w=Canvas->SizeX,h=Canvas->SizeY;
 const FLinearColor dark(.004,.011,.022,.91),mint(.24,1.,.75),white(.94,.97,1.),gray(.61,.74,.84);
 auto line=[&](FString msg,double x,double y,FLinearColor color,float scale=1.f){DrawText(msg,color,x,y,nullptr,scale);};
 if(!s.ready){line(TEXT("Seoul map unavailable. Check the Metro data folder."),32,38,white,1.2);return;}
 #include "MetroDutyHUD.inl"
 #include "MetroBikeHUD.inl"
 if(!s.hide&&!s.map&&!s.photo&&!s.aerial&&!s.car.walking){
  int mode=s.blinker.output();
  for(int side:{-1,1})if(mode==side||mode==2){
   double x=w*.5+side*45.,y=h-103.;
   for(int tip:{-1,1})DrawLine(x,y,x-side*10,y+tip*8,mint,3);
   DrawLine(x,y,x-side*20,y,mint,3);
  }
 }
 #include "MetroHeightHUD.inl"
 #include "MetroWeatherHUD.inl"
 #include "MetroPhotoHUD.inl"
 #include "MetroRiverHUD.inl"
 #include "MetroRailHUD.inl"
 #include "MetroDispatch.inl"
 #include "MetroTaxiHUD.inl"
 #include "MetroTimetable.inl"
 if(s.map){
  FCityLayout l(w,h);double k=l.size/710;DrawRect(dark,0,0,w,h);
  DrawTexture(driver->Atlas,l.left,l.top,l.size,l.size,0,0,1,1);
  line(TEXT("SEOUL   /   25 DISTRICTS"),l.left+24*k,l.top+21*k,white,1.44*k);
  line(TEXT("Click   Travel     Shift + click   Route     Y   Bike     D   Drive bus"),l.left+24*k,l.top+49*k,mint,k);
  if(s.routing()){
   P prev=l.screen(s.here());
   for(const auto& q:s.gps.track){
    if(q.s<s.gpsS)continue;
    P it=l.screen(s.pt(q.p));
    if((it-prev).SizeSquared()<1.)continue;
    DrawLine(prev.X,prev.Y,it.X,it.Y,mint,3*k);prev=it;
   }
   DrawRect(mint,prev.X-5,prev.Y-5,10,10);
  }
  auto* home=s.findHome();
  FString code=s.homeDigits;
  while(code.Len()<5)code.AppendChar('_');
  DrawRect(dark,l.left+14*k,l.top+73*k,331*k,53*k);
  line(TEXT("Apartment code    ")+code+(home?FString(TEXT("     "))+s.stops[home->district].name:FString()),l.left+24*k,l.top+79*k,mint,k*1.01);
  line(s.homeDigits.IsEmpty()?TEXT("Type five digits from the apartment directory"):TEXT("Enter  Travel    Shift + Enter  Route    Backspace  Edit"),l.left+24*k,l.top+102*k,gray,k*.865);
  if(home){
   auto pin=l.screen(home->point);
   DrawRect(dark,pin.X-9*k,pin.Y-9*k,18*k,18*k);DrawRect(mint,pin.X-6*k,pin.Y-6*k,12*k,12*k);
  }
  P dot=l.screen(s.here());DrawRect(FLinearColor(.04,.01,.01),dot.X-6,dot.Y-6,12,12);DrawRect(FLinearColor(1,.43,.08),dot.X-4,dot.Y-4,8,8);
  line(TEXT("I  Landmark     Shift+I  Neighborhood"),l.list,l.top+19*k,mint,k*.97);
  line(TEXT("Enter Car  L Walk  K Cafe  G Park  F Roof  U Bus"),l.list,l.top+42*k,gray,k*.79);
  float x=0,y=0;PlayerOwner->GetMousePosition(x,y);int hover=l.pick(P(x,y));
  for(int i=0;i<25;i++){
   double top=l.top+l.size*.1+i*l.row;
   bool chosen=i==s.selection||i==hover;
   if(chosen)DrawRect(FLinearColor(.02,.17,.17,.85),l.list,top,l.w,l.row-1);
   line(FString::Printf(TEXT("%02d"),i+1),l.list+8*k,top+3*k,chosen?mint:gray,.86*k);
   line(s.stops[i].name,l.list+42*k,top+2*k,chosen?mint:white,k);
  }
  line(TEXT("OpenStreetMap contributors  /  MOLIT  /  Seoul Open Data  /  Mapzen"),l.left+16*k,l.top+l.size-25*k,gray,.79*k);
  if(s.notice>0)line(s.msg,l.list,l.top+l.size-25*k,mint,k);
  return;
 }
 if(s.hide)return;
 double f=FMath::Clamp(FMath::Min(w/1370.,h/775.),.68,2.5);
 #include "MetroParkingHUD.inl"
 if(s.cabVisible&&!s.showKeys&&!s.job.live()&&!s.routing()){
  if(s.notice>0){DrawRect(dark,24*f,24*f,362*f,37*f);line(s.msg,38*f,34*f,white,1.06*f);}
  else if(s.stopBeforeStripes(s.here(),P(cos(s.car.heading),sin(s.car.heading)),s.lastZ,s.car.speed)<38.)
   line(TEXT("Yield to pedestrians"),38*f,34*f,FLinearColor(1.,.54,.123),1.1*f);
  return;
 }
 if(s.baristaId>=0&&s.car.walking&&!s.aerial&&s.nearCoffee(s.here(),3.1)&&s.heightSlot<0&&!s.job.live()){
  const auto& cafe=coffeeSites[s.baristaId];
  const bool close=s.orderPoint()!=nullptr;
  FString prompt=close?TEXT("E   Order coffee"):TEXT("Walk to the counter");
  if(s.brewAge>=0.)prompt=s.sipAge>=0.?TEXT("Enjoy your coffee"):s.brewAge<4.?TEXT("Preparing coffee..."):close?TEXT("E   Drink coffee"):TEXT("Collect at the counter");
  else if(s.tasted&(1u<<s.baristaId))prompt=close?TEXT("E   Order again"):TEXT("Walk outside to explore");
  DrawRect(dark,24*f,23*f,329*f,71*f);
  DrawRect(FLinearColor(.87,.44,.176),24*f,23*f,4*f,71*f);
  line(cafe.name,42*f,32*f,white,1.27*f);
  line(FString::Printf(TEXT("%02d / 25"),s.ordersDone),267*f,35*f,mint,.95*f);
  line(prompt,42*f,63*f,gray,1.03*f);
  if(s.brewAge>=0.&&s.sipAge<0.)DrawRect(mint,28*f,91*f,325*f*FMath::Min(1.,s.brewAge/4.),3*f);
  if(s.showKeys)line(TEXT("Tab  Map   V  Camera   R  Drive   B  Hide"),28*f,h-44*f,white,f);
  return;
 }
 #include "MetroRadar.inl"
 #include "MetroPulseHUD.inl"
 if(!s.showKeys)return;
 DrawRect(dark,22*f,22*f,382*f,72*f);
 line(TEXT("SEOUL    /    AFTER DARK"),38*f,31*f,mint,1.14*f);
 FString place=s.current>=0?s.stops[s.current].name:FString(TEXT("Seoul"));
 if(s.notice>0)place=s.msg;
 if(!s.car.walking&&!s.aerial)line(TEXT("Shift+Y   Bikes     Shift+C   Car cameras     ,   Left     .   Right     /   Hazards"),410*f,44*f,white,1.04*f);
 if(s.cabVisible)line(TEXT("Shift + V   Road view     Backspace   Wipe"),38*f,141*f,white,1.04*f);
 line(place+FString::Printf(TEXT("     %02d km/h"),FMath::RoundToInt(FMath::Abs(s.car.speed)*3.6)),38*f,58*f,white,1.15*f);
 DrawRect(dark,22*f,h-80*f,1030*f,60*f);
 if(s.aerial)line(TEXT("A D  Orbit      W S  Zoom      Up Down  Height      F  Return      Tab  Map      B  Hide"),37*f,h-73*f,white,1.03*f);
 else line(TEXT("WASD  Move      Space  Brake      E  Car      F  Aerial      V  Cockpit      Tab  Map      H  Hongdae      R  Reset      B  Hide      N  Sound      J  Light      C  Photo"),37*f,h-73*f,white,1.03*f);
 line(TEXT("1  Gwanghwamun    2  Jamsil    3  Mapo    4  Namsan    5  Hongik    6  Teheran-ro    7  Yeouido    8  Nowon     9  Kyobo     0  Gojong     K  Woldae"),37*f,h-49*f,mint,.98*f);
}
void FMetroScene::reviewTick(double dt){
 clock+=dt;
 auto fail=[&](const TCHAR* reason){UE_LOG(LogTemp,Error,TEXT("CITY_FAILED %s shot %d"),reason,shot);FPlatformMisc::RequestExit(false);};
 if(stage==0){
  if(shot==0){
   if(!jump(P(20.,8.),-1)||cell(here()).Y!=0){fail(TEXT("seam start"));return;}
   Hongdae::Input k;k.drive=1;
   for(int i=0;i<47;i++){drive(.05,k);stream(here());}
   if(cell(here()).Y!=-1||car.speed<2.){fail(TEXT("seam drive"));return;}
   UE_LOG(LogTemp,Display,TEXT("CITY_SEAM_OK %.2f %.2f"),car.x,car.y);
  }
  if(FParse::Param(FCommandLine::Get(),TEXT("BasinReview"))){
   if(shot==1)shot=3;
   if(shot==4)shot=12;
   if(shot==13)shot=25;
   if(shot==29)shot=31;
  }
  if(shot==32){
   map=true;stage=1;clock=0;return;
  }
  if(shot>32){UE_LOG(LogTemp,Display,TEXT("NETWORK_LIVE metres %.2f transitions %d red_ticks %d queue_ticks %d"),trafficMetres,passes,redWaits,queued);UE_LOG(LogTemp,Display,TEXT("CITY_REVIEW_OK %s"),*review);stage=3;FPlatformMisc::RequestExit(false);return;}
  aerial=shot<25?shot%2==0:shot==26||shot==28||shot==31;
  if(!jump(stops[shot].point,shot)){fail(TEXT("district start"));return;}
  pulseHour(sceneHours[shot%7]);
  UE_LOG(LogTemp,Display,TEXT("PULSE_CITY %d KST %d restored %d suppressed %d historical %d lamps %d heads %d shelters %d"),shot,moment,treesReturned,treesUnsafe,totalMeasured,streetMatches,poleMatches,checkedShelters);
  if(shot<25&&current!=shot){fail(TEXT("district mismatch"));return;}
  if(shot==26||shot==28||shot==31){
   P centre=shot==26?P(11086,6841):shot==28?P(992,2525):P(-3242,6028);
   orbit=atan2(centre.Y-car.y,centre.X-car.x)-car.heading;
  }
  simTime=0;initial=here();hide=shot!=25;camera(0);
  UE_LOG(LogTemp,Display,TEXT("CITY_STOP %d %s x %.2f y %.2f tiles %d"),shot,*stops[shot].name,car.x,car.y,tiles.Num());
  stage=1;clock=0;
 }else if(stage==1){
  if(!map){bustle(dt);footfall(dt);lightStreet();}
  if(!map&&shot<25&&simTime<1.25){
   double elapsed=FMath::Min(FMath::Min(dt,.08),1.25-simTime);
   Hongdae::Input k;k.drive=1;drive(elapsed,k);stream(here());camera(dt);simTime+=elapsed;
  }
  if(clock>(map?1.2:2.4)&&(shot>=25||simTime>=1.25)){
   if(shot<25){
    double travelled=(here()-initial).Size();
    UE_LOG(LogTemp,Display,TEXT("CITY_TRAVEL %d %.2f"),shot,travelled);
    if(travelled<.5){fail(TEXT("drive"));return;}
   }
   FString file=review/FString::Printf(TEXT("City_%02d.png"),shot);
   FScreenshotRequest::RequestScreenshot(file,map||shot==25,false);stage=2;clock=0;
  }
 }else if(stage==2){
  FString file=review/FString::Printf(TEXT("City_%02d.png"),shot);
  if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>2000){stage=0;clock=0;shot++;}
  else if(clock>16){fail(TEXT("capture"));stage=3;}
 }
}
