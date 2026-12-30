#include "MetroDriver.h"
#include "Footwear.h"
#include "SidewalkRepair.h"
#include "ShoeSound.h"
#include "TrailDeck.h"
#include "TrailClearance.h"
#include "CoffeePlan.h"
#include "CoachDuty.h"
#include "CityBicycle.h"
#include "SeoulTaxi.h"
#include "SeoulFacade.h"
#include "StreetFrontage.h"
#include "CityFootings.h"
#include "UrbanSpan.h"
#include "Kerbside.h"
#include "CityFleet.h"
#include "CitySuspension.h"
#include "SeoulWeather.h"
#include "SeoulSeasons.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"
#include "MetroStreamWork.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "InputKeyEventArgs.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SpotLightComponent.h"
#include "StreetMotion.h"
#include "WalkingPace.h"
#include "CityRoutes.h"
#include "CoveredAccess.h"
#include "CanopyRoads.h"
namespace SeoulRoads::Shelters {
#include "CanopySites.inl"
}
#include "PilotDriver.h"
#include "MetroSamilNet.inl"
namespace SeoulPairs {
#include "MetroPairsData.inl"
}
namespace SeoulSeongsu {
#include "MetroSeongsuData.inl"
}
namespace SeoulDdp {
#include "MetroDdpData.inl"
}
namespace SeoulShelter {
#include "MetroShelterData.inl"
}
namespace SeoulJongno {
#include "MetroJongnoData.inl"
}
#include "StreetFlow.h"
#include "StreetBend.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/App.h"
#include "RoadLevels.h"
#include "StreetAcoustics.h"
#include "StationHall.h"
#include "StationSound.h"
#include "MetroSinwolNet.inl"
#include "MetroSeoripulNet.inl"
#include "MetroNamsanNet.inl"
#include "MetroDeckOpenings.inl"
#include "MetroRailData.inl"
#include "MetroRailEndData.inl"
#include "MetroPlatformData.inl"
#include "MetroCourtPaths.inl"
#include "MetroReturnStreetsData.inl"
#include "MetroPriorityData.inl"
#include "MetroArrival.inl"
#include "MetroFootbridgesData.inl"
#include "MetroWaterData.inl"
#include "RoadGuidance.h"
#include "MetroSchedule.h"
#include "HangangSchedule.h"
#include "CityField.h"
#include "RoadStencil.h"
#include "PilotPaint.h"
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

#if PLATFORM_MAC
void CurbVoice(const char* line);
#else
static void CurbVoice(const char*){}
#endif
#include "MetroGroundingData.inl"
#include "MetroStreetFitsData.inl"
#include "MetroUtilityClearance.inl"
#include "MetroVisitorPaint.inl"
#include "MetroVisitorAreas.inl"
#include "MetroHumpData.inl"
#include "MetroVisitorDashes.inl"
#include "MetroCrosswalkFitData.inl"
#include "MetroCrossingSeatsData.inl"
#include "MetroHeightsData.inl"
#include "MetroCivicData.inl"
#include "MetroBusWords.inl"
#include "MetroPlacesData.inl"
#include "MetroVenueData.inl"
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
  int sz;FMemory::Memcpy(&sz,src.GetData(),4);if(sz<(f.StartsWith(TEXT("Field/"))?8:50000)||sz>32000000)return false;
  b.SetNumUninitialized(sz);
  return FCompression::UncompressMemory(NAME_Zlib,b.GetData(),sz,src.GetData()+4,src.Num()-4);
 }
 template<class T> T get(){T v{};if(n+int(sizeof(T))<=b.Num()){FMemory::Memcpy(&v,b.GetData()+n,sizeof(T));n+=sizeof(T);}else n=b.Num()+1;return v;}
 int i(){return get<int>();}float f(){return get<float>();}
 P point(){double x=f();double y=f();return P(x,y);}
};
enum Mat{Ground,Park,Water,Road,Paint,Gold,Brick,Office,Shops,Roof,Concrete,Metal,Bark,Leaves,Signal,Glass,Clay,Light,Floor,Red,Moss,Slate,Tan,Hangul,Acrylic,Heritage,MetalTint,Curtain,Housing,Retail,PanelGlass,Masonry,Cement,GreenLight,Rubber,Displays,VillaSkin,BusinessSkin,GroundField,RoofSkin,Basin,TowerGlass,RedLight,AmberLight,Floodlit,BrakeLamp,RearDiode,AtriumPane,AtriumFinish,KyoboRibbon,CornerType,PalaceStone,ServiceLED,ServiceDecal,Wake,Boulevard,Wayfinding,SeoulFront,BlockPaint,Gable,ParkTrail,TimberWalk,CoffeeRoom,GwangSky,GwangText,CivicStone,DeckGlass,FestivalPoint,FieldPaint,Count};
const TCHAR* names[]={TEXT("Sidewalk"),TEXT("Meadow"),TEXT("Glass"),TEXT("RainRoad"),TEXT("LaneWhite"),TEXT("Yellow"),TEXT("Facade"),TEXT("Office"),TEXT("Shop"),TEXT("Stone"),TEXT("LightStone"),TEXT("Steel"),TEXT("Bronze"),TEXT("Leaf"),TEXT("Lamp"),TEXT("SilverSky"),TEXT("Roof25"),TEXT("StreetLED"),TEXT("Granite"),TEXT("Red"),TEXT("MossTile"),TEXT("BlueGrey"),TEXT("Clay"),TEXT("Hangul"),TEXT("Acrylic"),TEXT("Heritage"),TEXT("MetalTint"),TEXT("Curtain"),TEXT("Housing"),TEXT("Retail"),TEXT("ShopGlass"),TEXT("Masonry"),TEXT("Cement"),TEXT("LensGreen"),TEXT("Rubber"),TEXT("Displays"),TEXT("CityVilla"),TEXT("CityBusiness"),TEXT("PavementField"),TEXT("RoofSkin"),TEXT("Basin"),TEXT("BeaconGlass"),TEXT("StopRed"),TEXT("SlowGold"),TEXT("Floodlit"),TEXT("StopRed"),TEXT("Diode"),TEXT("AtriumPane"),TEXT("AtriumFinish"),TEXT("KyoboRibbon"),TEXT("CornerType"),TEXT("PalaceStone"),TEXT("ServiceLED"),TEXT("ServiceDecal"),TEXT("Wake"),TEXT("Boulevard"),TEXT("Wayfinding"),TEXT("SeoulFront"),TEXT("BlockPaint"),TEXT("Gable"),TEXT("ParkTrail"),TEXT("TimberWalk"),TEXT("CoffeeRoom"),TEXT("GwangSky"),TEXT("GwangText"),TEXT("CivicStone"),TEXT("DeckGlass"),TEXT("FestivalPoint"),TEXT("FieldPaint")};
#include "MetroLandingGeometry.inl"
struct Builder{
 V base;
 const StreetRecess* setback=nullptr;
 FColor color=FColor::White;
 void ink(uint32 rgb){
  auto value=[](uint32 v){return uint8(FMath::Clamp(FMath::RoundToInt(255.*pow((v&255)/255.,2.2)),1,255));};
  color=FColor(value(rgb>>16),value(rgb>>8),value(rgb));
 }
 void axis(P u,int seed){color=FColor(uint8(127.5*(u.X+1)),uint8(127.5*(u.Y+1)),uint8(35+seed%11*18));}
 FProcMeshSection parts[Count];
 // The shader reuses the green channel for edge lines, deck masks and
 // drain suppression. Track elevated geometry before decorating paint.
 TSet<int> elevatedFaces;
 struct LanePatch {int road,begin,end;};
 TArray<LanePatch> upperPaint;
 explicit Builder(V origin):base(origin){}
 void face(int m,V a,V b,V c,V d,P t0=P(0,0),P t1=P(1,1),bool triangle=false,bool up=false){
  if(setback){
   a=setback->transform(a);b=setback->transform(b);c=setback->transform(c);d=setback->transform(d);
  }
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
 UProceduralMeshComponent* finish(AMetroDriver* owner,bool shadow=true,UMaterialInterface* field=nullptr,bool deferRegistration=false){
  auto* mesh=NewObject<UProceduralMeshComponent>(owner);
  mesh->SetCanEverAffectNavigation(false);mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  mesh->SetCastShadow(shadow);mesh->SetWorldLocation(base*100.);mesh->bUseAsyncCooking=true;
  // The completed tile owns these CPU buffers. Move the large sections
  // before registration. Set the final section normally to refresh bounds.
  int idx=0,lastPart=-1;
  for(int i=0;i<Count;++i)if(parts[i].ProcVertexBuffer.Num())lastPart=i;
  for(int i=0;i<Count;++i)if(parts[i].ProcVertexBuffer.Num()){
   mesh->SetMaterial(idx,(i==GroundField&&field)?field:owner->Palette[i].Get());
   if(deferRegistration&&i!=lastPart){
    mesh->SetProcMeshSection(idx,FProcMeshSection{});
    *mesh->GetProcMeshSection(idx)=MoveTemp(parts[i]);
   }else mesh->SetProcMeshSection(idx,parts[i]);
   ++idx;
  }
  if(!deferRegistration)mesh->RegisterComponent();
  return mesh;
 }
};
// Cleared, individually tagged river paths. Each collision panel describes
// the same four mitered corners and the same diagonal as the rendered slab.
struct WaterPanel {
 P start,u;
 double metres,half,low,high,skew0,skew1;
 int run;
 P at(double f,double offset)const{
  return start+u*(f*metres+FMath::Lerp(skew0,skew1,f)*offset)+P(-u.Y,u.X)*offset;
 }
 double level(double f)const{return FMath::Lerp(low,high,f);}
 bool hit(P p,double padding,double& top)const{
  const P d=p-start;
  const double x=d|u,y=u.X*d.Y-u.Y*d.X;
  if(FMath::Abs(y)>half-padding+.00001)return false;
  const double left=skew0*y,right=metres+skew1*y;
  if(x<left-.0001||x>right+.0001)return false;
  // ABC spans the edge at -half. ACD spans the one at +half.
  const double k=.5+.5*y/half;
  const double diagonal=FMath::Lerp(-skew0*half,metres+skew1*half,k);
  const double along=x<diagonal?(x-left)/(metres+(skew1-skew0)*half)
                            :1.-(right-x)/(metres-(skew1-skew0)*half);
  top=level(FMath::Clamp(along,0.,1.));
  return true;
 }
};
struct WalkPanel{
 P base,dir;double len,half,a,b,c,d;int rail;
 double height(double u,double v)const{return SeoulTrail::contact(u/len,.5+.5*v/half,a,b,c,d);}
};
struct Segment{P a,b;double w,za,zb;bool bridge,foot,one;int count=1,posted=0;double walkHeight=0.;int grade=0,crest=0;};
#include "MetroCoffeeSite.inl"
#include "StreetSurvey.inl"
#include "MetroTechPlan.inl"
struct Block{
 bool tech=false;
 SeoulPlaces::Model place=SeoulPlaces::Generic;
 int cover=0;uint8 highestSign=0;bool hip=false,overStreet=false,onRailDeck=false,coveredAccess=false,parkingPodium=false,underGarage=false;
 bool mappedDoor=false;int districtModel=-1;uint8 yearStamp=0,structure=3;
 const CoffeeSite* coffee=nullptr;
 bool skyPad=false,plantFitted=false,civicCap=false;
 bool palace=false;
 int addressA=-1,addressB=-1,glyphCount=0,shafts=0;
 bool painted(int edge)const{return edge>=0&&(addressA==edge||addressB==edge);}
 Front::Profile skin{};double datum=0;int reported=0;P lo,hi;TArray<P> poly;TArray<int> ends;double top;int usage=0,variant=0,front=-1;bool retail=false;int special=0;
 bool hit(P p,double r,bool upper=false)const{
  if(underGarage&&upper)return false;
  if(p.X<lo.X-r||p.Y<lo.Y-r||p.X>hi.X+r||p.Y>hi.Y+r)return false;
  if(coveredAccess&&SeoulRoads::Venezia::inside({p.X,p.Y},r))return false;
  if(upper&&parkingPodium&&SeoulRoads::Venezia::upperBay({p.X,p.Y},r))return false;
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
 P p,axis=P(1,0);double width=0,top=0;int level=0,type=0,parcel=-1;
 Front::ShopBand fit{};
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
 int fittedSections=0;
 TArray<V> tunnelLamps;
 TArray<TPair<P,P>> fieldPanels;
 TMap<FIntPoint,TArray<Promenade>> medianBus;
 TArray<Promenade> laneBoundaries;
 int paintArrows=0;TArray<TPair<P,P>> appliedDirections;
 int paintLabels=0,paintPaths=0,bluePaths=0,busSegments=0;
 struct Joint{P p,u;double half,z;};TArray<Joint> joints;
 struct CurbSite{V q,u;uint32 seed;}; TArray<CurbSite> curb;
 TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> wetMaterials;
 TArray<StreetNumber> plates;
 int registrations=0,sloping=0;
 int featuredBlock=-1,publicFaces=0;
 TArray<P> markedCourts;
 struct SeenMark{int pin;P p,u;double length,width;bool yellow;};
 TArray<SeenMark> cityMarks;
 TArray<int> crossingCuts;
 TArray<int> humpRows;
 struct Priority {const SeoulPriority::Zone* zone;double start;};
 TMap<int,Priority> priority;
 TMap<int,double> paving;
 TArray<int> dashed;int dividerFaces=0;
 int pairStrokes=0,pairDrawn=0,pairPosts=0,pairSections=0;
 TArray<V> publicFixtures;

 TArray<KerbCar> stationary;TMap<FIntPoint,TArray<int>> stationaryGrid;
 TArray<AlleyPole> alley;
 TMap<FIntPoint,TArray<int>> alleyIndex;
 TArray<V> deckLights;
 TArray<V> alleyLight;
 TArray<P> streetPiers;
 TArray<V> bulbs;TArray<P> posts;TMap<FIntPoint,TArray<V>> elevatedPosts;
 struct Edge{V a,c;};
 TMap<FIntPoint,TArray<Edge>> guard;
 TArray<Edge> landings;
 TArray<Promenade> pavements;
 TArray<Sign> signs;
 P origin;
 TArray<float> grid;TArray<uint8> land;
 double timberMetres=0.;
 TArray<WalkPanel> walkPanels;
 TArray<WaterPanel> waterPanels;
 TMap<FIntPoint,TArray<int>> waterBins;
 TMap<FIntPoint,TArray<int>> panelBins;
 TArray<Block> blocks;TArray<Segment> roads,entryFootprints;TMap<FIntPoint,TArray<int>> pathBins,vehicleBins;
 // Index the original, ordered bridge spans. Select among actual overlaps at runtime.
 TMap<FIntPoint,TArray<int>> bridgeBins;
 TMap<int,int> forkArms,landingRoads;
 void indexBridges(){
  for(int j=0;j<roads.Num();j++){
   const auto& span=roads[j];if(!span.bridge||span.grade)continue;
   const double radius=span.w+.31+(forkArms.Contains(j)?3.75:0.);
   P pad(radius,radius);
   auto lo=bin(P(FMath::Min(span.a.X,span.b.X),FMath::Min(span.a.Y,span.b.Y))-pad);
   auto hi=bin(P(FMath::Max(span.a.X,span.b.X),FMath::Max(span.a.Y,span.b.Y))+pad);
   for(int y=lo.Y;y<=hi.Y;y++)for(int x=lo.X;x<=hi.X;x++)bridgeBins.FindOrAdd({x,y}).Add(j);
  }
 }
 TArray<uint8> noWaiting;
 TMap<FIntPoint,TArray<int>> boundsIndex;
 FIntPoint bin(P p)const{return FIntPoint(FMath::FloorToInt((p.X-origin.X)/32.),FMath::FloorToInt((p.Y-origin.Y)/32.));}
 void spatial(){
  for(int i=0;i<blocks.Num();i++){
   const auto& b=blocks[i];
   if(b.overStreet)continue; // The undercroft is open on the street level.
   FIntPoint a=bin(b.lo-P(4,4)),d=bin(b.hi+P(4,4));
   for(int y=a.Y;y<=d.Y;y++)for(int x=a.X;x<=d.X;x++)boundsIndex.FindOrAdd(FIntPoint(x,y)).Add(i);
  }
 }
 UProceduralMeshComponent* mesh=nullptr;
 UProceduralMeshComponent* stripes=nullptr;
 struct Bough{P at;int species;double scale;double span=0.;};
 TArray<Bough> boughs;
 TArray<uint32> greenCells; // 1 m land cells accepted by the fern mask.
 int streetTrees=0;
 struct TreeBed{P p,u;bool stone,pine;double radius;};
 TArray<TreeBed> beds;
 UInstancedStaticMeshComponent* planted[45]{};
 void clear(){
  if(stripes){stripes->ClearAllMeshSections();stripes->DestroyComponent();stripes=nullptr;}
  if(mesh){mesh->ClearAllMeshSections();mesh->DestroyComponent();}for(auto* trees:planted)if(trees){trees->ClearInstances();trees->DestroyComponent();}}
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
 SeoulLevels::Ground spanGround;
 AMetroDriver* owner=nullptr;
 TSet<FIntPoint> available;
 TMap<FIntPoint,Tile> tiles;
 TMap<FIntPoint,UProceduralMeshComponent*> far;
 TArray<Stop> stops;
 TArray<P> border;TMap<int,TArray<int>> borderRows;
 TArray<P> regions[25];
 #include "MetroDistrictLabels.inl"
 int current=-1,reset=12;
 double updateIn=0;
 void locate(){
  current=-1;
  for(int i=0;i<25;i++)if(inside(here(),regions[i])){current=i;break;}
  nearestDong=dongAt(here());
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
 double sampledTerrain(P p)const{
  double x=FMath::Clamp((p.X-x0)/step,0.,nx-1.00001),y=FMath::Clamp((p.Y-y0)/step,0.,ny-1.00001);
  int i=int(y)*nx+int(x);x-=int(x);y-=int(y);
  return (1-y)*((1-x)*dem[i]+x*dem[i+1])+y*((1-x)*dem[i+nx]+x*dem[i+nx+1]);
 }
 // The 50 m relief sample cuts through Yongma's competition wall.
 // Blend a compact level apron into the hillside. The landing height is
 // estimated at the centre of the footpath facing the facade.
 double parkApron(P point,double raw)const{
  if(beforePlaces||point.X<10032.||point.X>10112.||point.Y<22.||point.Y>111.)return raw;
  const P u=P(12.56,26.57).GetSafeNormal(),v(-u.Y,u.X);
  const P d=point-P(10074.,68.7);
  double along=FMath::SmoothStep(18.,38.,FMath::Abs(d|u));
  double depth=FMath::SmoothStep(15.,31.,FMath::Abs(d|v));
  return FMath::Lerp(sampledTerrain(P(10062.,72.)),raw,FMath::Max(along,depth));
 }
 double terrain(P p)const{
  double level=samilGrade(p,parkApron(p,levels.joinTerrain({p.X,p.Y},sampledTerrain(p))));
  return namsanActive?level+spanGround.at(p.X,p.Y)+SeoulNamsan::bank(p.X,p.Y)+(gyoActive?SeoulGyo::lift(p.X,p.Y):0.):level;
 }
 #include "MetroSurvey.inl"
 #include "MetroAtlas.inl"
 #include "MetroRegister.inl"
 #include "MetroPulse.inl"
 #include "MetroMunicipal.inl"
 #include "MetroIslands.inl"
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
  if(!checkedSkyline())return false;
  int pts=data.i();if(pts<=0||pts>500000)return false;
  for(int j=0;j<pts;j++)border.Add(data.point());
  for(int i=0,j=pts-1;i<pts;j=i++){
   int lo=FMath::FloorToInt(border[j].Y/32.),hi=FMath::FloorToInt(border[i].Y/32.);
   if(lo>hi)Swap(lo,hi);
   if(lo< -2000||hi>2000)return false;
   for(int row=lo;row<=hi;row++)borderRows.FindOrAdd(row).Add(i);
  }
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
 #include "MetroSkyArchitecture.inl"
 #include "MetroShopFrames.inl"
 #include "MetroStreetKit.inl"
 #include "MetroApproach.inl"
 #include "MetroStreets.inl"
 #include "MetroShoes.inl"
 #include "MetroPeople.inl"
 #include "MetroPulseSites.inl"
 #include "MetroLandscape.inl"
 #include "MetroBoulevard.inl"
 #include "MetroStreetPaint.inl"
 #include "MetroHump.inl"
 #include "MetroDividers.inl"
 #include "MetroSamil.inl"
 #include "MetroFieldPaint.inl"
 #include "MetroPairs.inl"
 #include "MetroMeasuredStreet.inl"
 #include "MetroAvenue.inl"
 #include "MetroStreetLevel.inl"
 #include "MetroCanopies.inl"
 #include "MetroShelters.inl"
 #include "MetroDdp.inl"
 #include "MetroSeongsu.inl"
 #include "MetroVenezia.inl"
 #include "MetroSinwol.inl"
 #include "MetroSeoripul.inl"
 #include "MetroNamsan.inl"
 #include "MetroHangangBridge.inl"
 #include "MetroRoadEdges.inl"
 #include "MetroBankDeck.inl"
 #include "MetroDeckTrees.inl"
 #include "MetroMarket.inl"
 #include "MetroCrossingSurface.inl"
 #include "MetroSchool.inl"
 #include "MetroFootbridges.inl"
 #include "MetroWaterWalk.inl"
 #include "MetroTech.inl"
 #include "MetroConnections.inl"
 #include "MetroTimber.inl"
 #include "MetroGrounding.inl"
 #include "MetroStreetFits.inl"
 #include "MetroPlaces.inl"
 #include "MetroElevations.inl"
 #include "MetroPlacesFront.inl"
 #include "MetroSanctuary.inl"
 #include "MetroCivic.inl"
 #include "MetroVenues.inl"
 #include "MetroArena.inl"
 #include "MetroLandings.inl"
 #include "MetroVenueWalls.inl"
 FStreetWork pendingStreet;
 FIntPoint pendingKey=FIntPoint::ZeroValue;
 double streetUntil=0.;
 bool sliceExpired()const{return streetUntil>0.&&FPlatformTime::Seconds()>=streetUntil;}
 bool build(FIntPoint key,bool sliced=false){
  if(tiles.Contains(key))return true;
  if(pendingStreet.handle&&pendingKey!=key)pendingStreet.cancel();
  if(!pendingStreet.handle){
   pendingKey=key;
   pendingStreet=prepareStreet(key);
  }
  streetUntil=sliced?FPlatformTime::Seconds()+.003:0.;
  const bool ok=pendingStreet.advance();
  streetUntil=0.;
  return ok;
 }
 FStreetWork prepareStreet(FIntPoint key){
  if(tiles.Contains(key))co_return true;
  if(!available.Contains(key))co_return false;
  Bytes file;if(!corrected(file,FString::Printf(TEXT("%d_%d.bin"),key.X,key.Y),true))co_return false;
  if(file.i()!=0x4d545232||file.i()!=key.X||file.i()!=key.Y)co_return false;
  DistrictTile layer;
  if(!noDistricts&&!layer.read(key)){UE_LOG(LogTemp,Error,TEXT("DISTRICT_DATA_FAIL %d %d"),key.X,key.Y);co_return false;}
  FootwayTile footways;
  if(!priorSurvey&&!oldPaint&&!footways.read(key,layer))co_return false;
  const auto* changes=levels.tile(key.X,key.Y);
  Tile t;t.origin=P(key.X*K,key.Y*K);Builder b(pos(t.origin,0.));
  struct OldEdge {P a,delta;double oldHalf,newHalf;uint64 way;};
  TArray<OldEdge> formerEdges;
  TArray<Block> formerBases;
  t.grid.SetNum(10201);t.land.SetNumUninitialized(1000000);if(file.b.Num()<50816)co_return false;
  FMemory::Memcpy(t.grid.GetData(),file.b.GetData()+file.n,40804);file.n+=40804;
  file.n+=10000;
  Bytes grid;
  if(!grid.load(FString::Printf(TEXT("Ground/%d_%d.bin"),key.X,key.Y),true)||grid.b.Num()!=4194304)co_return false;
  if(namsanActive&&!bankPavement(t.origin,grid))co_return false;
  if(sliceExpired())co_await std::suspend_always{};
  for(int y=0;y<1000;y++)for(int x=0;x<1000;x++){
   const uint8* mask=grid.b.GetData()+4*((y+12)*1024+x+12);
   t.land[x+y*1000]=mask[1]?2:mask[2]?1:0;
  }
  for(int y=0;y<100;y++)for(int x=0;x<100;x++){
   if(changes&&changes->cut.contains(x+y*100))continue;
   P a=t.origin+P(10*x,10*y);auto site=[&](int i,int j){P pt=a+P(i*10,j*10);return pos(pt,riverFloor(pt,samilGrade(pt,parkApron(pt,levels.joinTerrain({pt.X,pt.Y},t.grid[x+i+101*(y+j)])))));};
   P uv=P(x*10+12,y*10+12)/1024.;
   if(namsanActive&&((key==FIntPoint(0,4)&&x>=87&&x<=97&&y>=16&&y<=42)||
      (gyoActive&&SeoulGyo::region(a.X,a.Y,10.))))
    nokCell(b,a,uv,site(0,0),site(1,0),site(1,1),site(0,1));
   else if(namsanActive&&spanGround.covered(a.X+5.,a.Y+5.))
    nokCell(b,a,uv,site(0,0),site(1,0),site(1,1),site(0,1),2);
   else b.face(GroundField,site(0,0),site(1,0),site(1,1),site(0,1),uv,uv+P(10.,10.)/1024.);
  }
  if(changes)cutGround(*changes,t,b);
  if(!earlierPalace&&key==FIntPoint(-1,-1))courtVisitors(t);
  int buildings=file.i();if(buildings<0||buildings>20000)co_return false;
  const auto* estateTile=estatesByTile.Find(key);
  int addedNames=0,addedLevels=0;
  RecordStream parcels;
  if(!omitRegister&&!parcels.start(key,buildings))co_return false;
  Bytes roofBytes;RoofPad pad;
  if(!roofBytes.load(FString::Printf(TEXT("Heights/%d_%d.bin"),key.X,key.Y))||roofBytes.i()!=0x524f4632)co_return false;
  int pads=roofBytes.i();
  if(pads<0||pads>buildings||roofBytes.b.Num()!=8+36*pads||(pads&&!pad.read(roofBytes,buildings)))co_return false;
  Bytes courts;int unbuilt=0,palaceIndex=-1;
  bool hasCourts=key==FIntPoint(1,-2)||(key.Y==-1&&key.X>=-1&&key.X<=1)||key==FIntPoint(-1,0)||key==FIntPoint(5,-2)||key==FIntPoint(6,7);
  if(hasCourts&&!earlierPalace){
   if(!courts.load(FString::Printf(TEXT("Courts/%d_%d.bin"),key.X,key.Y))||courts.i()!=0x47574731)co_return false;
   unbuilt=courts.i();palaceIndex=courts.i();
   if(unbuilt<1||unbuilt>buildings)co_return false;
   if(checking)UE_LOG(LogTemp,Display,TEXT("PALACE_TILE %d %d %d"),key.X,key.Y,unbuilt);
  }
  Bytes housing;
  if(!housing.load(FString::Printf(TEXT("Residences/%d_%d.bin"),key.X,key.Y))||housing.i()!=0x484f4d45)co_return false;
  int left=housing.i();Residence home;
  if(left<0||left>buildings||(left&&!home.read(housing,buildings)))co_return false;
  Bytes profiles;
  if(!profiles.load(FString::Printf(TEXT("Facades/%d_%d.bin"),key.X,key.Y))||profiles.i()!=0x46524e54||profiles.i()!=buildings||profiles.b.Num()!=8+12*buildings)co_return false;
  Bytes styles;
  if(buildings>0&&(!corrected(styles,FString::Printf(TEXT("Styles/%d_%d.bin"),key.X,key.Y))||styles.b.Num()!=4*buildings))co_return false;
  const auto* residuals=roadOverlaps.Find(key);
  const auto* shells=raisedBuildings.Find(key);
  int spansMade=0;
  for(int i=0;i<buildings;i++){
   if((i%48)==0&&sliceExpired())co_await std::suspend_always{};
   int storeys=styles.get<uint8>(),year=styles.get<uint8>(),structure=styles.get<uint8>(),design=styles.get<uint8>();
   double h=file.f();int kind=file.i(),nr=file.i(),np=file.i(),ni=file.i();
   if(nr<1||nr>5000||np<3||np>50000||ni%3||ni<3||ni>200000)co_return false;
   Block block;block.skin=profiles.get<Front::Profile>();if(!block.skin.valid())co_return false;block.reported=storeys;block.yearStamp=year;block.structure=structure;block.usage=kind;block.variant=design;block.lo=P(1.e8,1.e8);block.hi=-block.lo;
   for(int j=0;j<nr;j++){int end=file.i();if(end<=0||end>np)co_return false;block.ends.Add(end);}
   for(int j=0;j<np;j++){
    P p=file.point();block.poly.Add(p);
    block.lo.X=FMath::Min(block.lo.X,p.X);block.lo.Y=FMath::Min(block.lo.Y,p.Y);
    block.hi.X=FMath::Max(block.hi.X,p.X);block.hi.Y=FMath::Max(block.hi.Y,p.Y);
   }
   const auto* recess=namsanActive?StreetRecess::at(key,i):nullptr;
   if(recess&&(np!=recess->points||nr!=1||(block.lo-recess->low).GetAbsMax()>.02||
       (block.hi-recess->high).GetAbsMax()>.02))co_return false;
   TGuardValue<const StreetRecess*> recessScope(b.setback,recess);
   bool fitted=pads>0&&pad.id==i;
   RoofPad mount;
   if(fitted){
    mount=pad;if(!block.hit(pad.p,0.)||kind==4||kind==3||kind==5)co_return false;
    if(--pads&&(!pad.read(roofBytes,buildings)||pad.id<=i))co_return false;
   }
   P centre=(block.lo+block.hi)*.5;
   double base=terrain(centre);
   bool onRailPad=false;
   if(network.separatedDecks&&key==FIntPoint(4,-7)&&i==925){
    // The original long low solid covers both directions of Opaesan.
    const auto& box=SeoulCrests::roofBounds;
    if(kind!=0||nr!=1||np!=7||fitted||h>3.22||
       (block.lo-P(box[0],box[1])).GetAbsMax()>.023||
       (block.hi-P(box[2],box[3])).GetAbsMax()>.023||
       !(SeoulCrests::roofBase>base&&SeoulCrests::roofBase<base+4.7))co_return false;
    base=SeoulCrests::roofBase;onRailPad=block.onRailDeck=true;
   }
   if(network.separatedDecks&&key==FIntPoint(8,-4)){
    for(const auto& seat:SeoulRoads::Shelters::overpass){
     if(seat.block!=i)continue;
     if(kind!=0||nr!=1||np!=seat.n||fitted||h>3.22||
        (block.lo-P(seat.x0,seat.y0)).GetAbsMax()>.023||
        (block.hi-P(seat.x1,seat.y1)).GetAbsMax()>.023||
        !(seat.base>base&&seat.base<base+3.51))co_return false;
     base=seat.base;onRailPad=block.onRailDeck=true;
    }
   }
   if(auto* fix=layer.levels.Find(i)){
    if(FMath::Abs(h-fix->before)>.006){UE_LOG(LogTemp,Error,TEXT("DISTRICT_HEIGHT_FAIL %d %d %d"),key.X,key.Y,i);co_return false;}
    h=fix->after;
   }
   if(!elevationReview(block,key,i,kind,h))co_return false;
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
   if(!parcels.read(t,block,i,slopes,h,plate))co_return false;
   block.datum=base;block.top=base+h;
   if(!originalRoutes)if(const auto* lot=SeoulRoads::Venezia::parcel(key.X,key.Y,i)){
    if(!SeoulRoads::Venezia::fits(*lot,np,{block.lo.X,block.lo.Y},{block.hi.X,block.hi.Y})||
       block.ends.Num()!=1||h<12.)co_return false;
    block.coveredAccess=true;
    block.parkingPodium=namsanActive&&key==FIntPoint(3,0)&&i==95;
    if(block.parkingPodium)parkingAisles(b);
   }
   // The GIS ring covers both lanes for 77 m at the west end of the
   // Eunpyeong tunnel. CanopySites contains its roof at the graded road
   // elevation. Consume the original triangles and keep the parcel index.
   const bool portalRoof=network.separatedDecks&&key==FIntPoint(-7,-2)&&i==684;
   const SeoulRoads::Terminal::Base* garage=nullptr;
   if(network.separatedDecks&&key==FIntPoint(2,7)){
    for(auto& entry:SeoulRoads::Terminal::bases)if(entry.block==i)garage=&entry;
   }
   const auto* openStreet=originalRoutes?nullptr:streetOpening(key,i);
   const auto* openBase=namsanActive?courtyardBase(key,i):nullptr;
   // Consume the automatic roof estimates, retaining the height register
   // and the address. The three stone halls have dedicated roof profiles.
   if(!identifyPlace(block,key,i))co_return false;
   const bool hall=college(block);
   const auto* venue=checkedSite(key,i);
   const bool lineTwo=namsanActive&&key==FIntPoint(5,2)&&i==4;
   if(!parcels.finish(i,slopes,block,b,!lineTwo&&kind!=4&&kind!=5&&!specialBlock(block)&&!portalRoof&&!garage&&!openStreet&&!hall&&!venue&&!openBase&&
      !(namsanActive&&key==FIntPoint(0,1)&&i==1400)))co_return false;
   if(venue){
    if(garage||portalRoof||openStreet||(left&&home.serial==i)||!buildVenue(b,*venue,block,file,ni)){
     UE_LOG(LogTemp,Error,TEXT("VENUE_FOOTPRINT_MISMATCH %d_%d %d kind=%d vertices=%d"),key.X,key.Y,i,kind,np);
     co_return false;
    }
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(lineTwo){
    if(garage||openStreet||portalRoof||kind!=0||(left&&home.serial==i)||!campusStation(b,block,file,ni)){
     UE_LOG(LogTemp,Error,TEXT("PLATFORM_FOOTPRINT_FAIL kind=%d n=%d ni=%d"),kind,np,ni);
     co_return false;
    }
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(namsanActive&&key==FIntPoint(0,1)&&i==1400){
    if(garage||openStreet||portalRoof||kind!=6||nr!=1||np!=4||(left&&home.serial==i)||
       !namsanToll(t,b,block,file,ni))co_return false;
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(samilActive&&key==FIntPoint(1,2)&&i==135){
    if(garage||openStreet||portalRoof||kind!=0||nr!=1||np!=4||(left&&home.serial==i)||
       !samilToll(t,b,block,file,ni))co_return false;
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(openStreet){
    const auto& row=*openStreet;
    if(garage||portalRoof||fitted||(left&&home.serial==i)||nr!=1||row.n!=np||kind!=row.use||
       (block.lo-P(row.x0,row.y0)).GetAbsMax()>.025||(block.hi-P(row.x1,row.y1)).GetAbsMax()>.025||
       block.districtModel>=0||block.coffee||block.coveredAccess)co_return false;
    for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))co_return false;
    block.poly.Reset();block.ends.Reset();block.overStreet=true;
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(const auto* openingSite=reviewedPassage(key,i)){
    if(garage||portalRoof||block.hip||block.cover||plate.edge>=0||(left&&home.serial==i)||
       !openPassage(*openingSite,block,file,ni,b))co_return false;
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(garage){
    if(nr!=1||np!=4||garage->kind!=kind||(left&&home.serial==i))co_return false;
    for(int j=0;j<4;j++)if((xy(block.poly[j])-garage->ring[j]).length()>.016)co_return false;
    // The deck, its approach and the covered ground route are independent.
    // Preserve both GIS office wings under the upper aisles. The remaining
    // low footprint is the open bus platform, covered by the parking slab.
    block.top=SeoulRoads::Terminal::Plaza-1.29;
    for(int j=0;j<ni;j+=3){
     int l=file.i(),m=file.i(),r=file.i();
     if(!block.poly.IsValidIndex(l)||!block.poly.IsValidIndex(m)||!block.poly.IsValidIndex(r))co_return false;
     if(kind==1)b.tri(Cement,pos(block.poly[l],block.top),pos(block.poly[m],block.top),pos(block.poly[r],block.top));
    }
    if(kind==1){
     block.underGarage=true;
     for(int k=0;k<4;k++){
      P a=block.poly[k],d=block.poly[(k+1)%4];
      if(block.top-FMath::Max(terrain(a),terrain(d))<1.2)co_return false;
      panel(b,block,a,d,terrain(a)-.18,terrain(d)-.18,block.top,FMath::Max(1,FMath::RoundToInt((a-d).Size()/3.5)),3.25,false,false);
     }
    }else{
     block.overStreet=true;
     block.ends.Reset();block.poly.Reset();
    }
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(portalRoof){
    if(kind!=0||np!=6||nr!=1||fitted||(left&&home.serial==i)||
       (block.lo-P(-6682.08,-1499.91)).GetAbsMax()>.025||
       (block.hi-P(-6624.85,-1431.33)).GetAbsMax()>.025)co_return false;
    for(int j=0;j<ni;++j)if(!block.poly.IsValidIndex(file.i()))co_return false;
    block.overStreet=true;
    block.ends.Reset();block.poly.Reset();
    t.blocks.Add(MoveTemp(block));continue;
   }
   bool residence=left&&home.serial==i;
   Residence selectedHome;
   if(residence){
    if(kind!=3||home.edges[0]>=block.ends[0]||home.edges[1]>=block.ends[0])co_return false;
    selectedHome=home;
    if(--left&&(!home.read(housing,buildings)||home.serial<=i))co_return false;
   }
   if(estateTile)if(const auto* estate=estateTile->Find(i)){
    if(estate->levels&&!block.reported){block.reported=estate->levels;addedLevels++;}
    if(estate->count&&residence&&!selectedHome.letters&&selectedHome.numbers){
     selectedHome.letters=estate->count;
     for(int n=0;n<estate->count;n++)selectedHome.codes[selectedHome.numbers+n]=estate->glyphs[n];
     addedNames++;
    }
   }
   if(namsanActive&&cropSite(key,i)){
    if(garage||openStreet||portalRoof||venue||hall||residence||kind!=0||np!=4||nr!=1||fitted||
       block.districtModel>=0||block.coveredAccess||FMath::Abs(h-3.2)>.021){
     UE_LOG(LogTemp,Error,TEXT("CROP_SOURCE_CHANGED id=%d height=%.3f kind=%d"),i,h,kind);co_return false;
    }
    for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))co_return false;
    if(!cropHouses(b,block,i))co_return false;
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(openBase){
    if(openBase->x==-3&&FMath::Abs(h-3.2)>.015)co_return false;
    // All index-based metadata, including the apartment register, was
    // consumed above. Only these particular parcel-wide solids conflict.
    if(garage||openStreet||portalRoof||venue||hall||kind!=openBase->kind||np!=openBase->n||nr!=1||
       block.districtModel>=0||block.coveredAccess||
       (block.lo-P(openBase->x0,openBase->y0)).GetAbsMax()>.035||
       (block.hi-P(openBase->x1,openBase->y1)).GetAbsMax()>.035){
     UE_LOG(LogTemp,Error,TEXT("COURT_BASE_CHANGED %d,%d/%d kind=%d np=%d"),key.X,key.Y,i,kind,np);co_return false;
    }
    for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))co_return false;
    if(verifyGrade)formerBases.Add(block);
    if(openBase->x==-7)jeungsanScreen(t,b);
    if(openBase->x==-12)oryuRailScreen(t,b);
    block.poly.Reset();block.ends.Reset();block.overStreet=true;
    t.blocks.Add(MoveTemp(block));continue;
   }
   residence=residence&&!olderHomes&&!previousFront;
   if(unbuilt&&i==palaceIndex){
    int meshSize=courts.i();P site=courts.point();double top=courts.f(),recorded=courts.f();P low=courts.point();
    if(meshSize<1||meshSize>100000||courts.b.Num()-courts.n<40*meshSize||(low-block.lo).Size()>.02||FMath::Abs(h-recorded)>.02||residence)co_return false;
    if((site-centre).Size()>80.||top<1.||top>50.)co_return false;
    block.palace=true;block.usage=4;block.top=base+top;
    auto vertex=[&](){P xy=courts.point();return pos(xy,base+courts.f());};
    for(int j=0;j<meshSize;j++){
     b.ink(courts.i());V a=vertex(),d=vertex(),e=vertex();
     b.face(Floodlit,a,d,e,e,P(0,0),P(1,1),true);
    }
    b.color=FColor::White;
    for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))co_return false;
    if(--unbuilt){palaceIndex=courts.i();if(palaceIndex<=i||palaceIndex>=buildings)co_return false;}
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(samilActive&&key==FIntPoint(2,0)&&i==50){
    if(garage||portalRoof||block.hip||block.cover||block.coveredAccess||(left&&home.serial==i)||!plazaSkin(b,block,base)){
     UE_LOG(LogTemp,Error,TEXT("DDP_TILE_FAIL %d %d %d %d %.2f"),i,kind,np,nr,h);co_return false;
    }
    for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))co_return false;
    t.blocks.Add(MoveTemp(block));continue;
   }
   block.special=specialBlock(block);
   if(block.special){
    for(int j=0;j<ni;j+=3){
     int l=file.i(),m=file.i(),r=file.i();
     if(!block.poly.IsValidIndex(l)||!block.poly.IsValidIndex(m)||!block.poly.IsValidIndex(r))co_return false;
     if(block.special==1)b.tri(RoofSkin,pos(block.poly[l],87.12),pos(block.poly[m],87.12),pos(block.poly[r],87.12));
    }
    replaced++;t.blocks.Add(MoveTemp(block));continue;
   }
   if(kind==5){
    // The source encodes gate canopies as independent shelter roofs. Their
    // modern steel support posts would block the historical gate passages.
    bool redundant=!earlierPalace&&key.Y==-1&&((key.X==-1&&((i>=2145&&i<=2148)||(i>=2159&&i<=2162)))||(key.X==0&&i==1715));
    // Replace the three DEM-height shelter slabs at their mapped
    // outlines. Their old 3.3 m plane can sit below the bridge deck.
    bool resurveyed=network.separatedDecks&&
        ((key==FIntPoint(2,0)&&i==154)||(key==FIntPoint(6,-12)&&i==38)||(key==FIntPoint(6,-13)&&i==42));
    if(const auto* currentRoof=localShelter(key,i)){
     if(!replaceShelter(b,block,*currentRoof))co_return false;
     redundant=true;
    }
    if(redundant||resurveyed){
     for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))co_return false;
     block.poly.Reset();block.ends.Reset();t.blocks.Add(MoveTemp(block));continue;
    }
    for(int j=0;j<ni;j+=3){
     int a=file.i(),k=file.i(),l=file.i();
     if(!block.poly.IsValidIndex(a)||!block.poly.IsValidIndex(k)||!block.poly.IsValidIndex(l))co_return false;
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
   const SurfaceConflict* patch=residuals?residuals->Find(i):nullptr;
   if(shells)if(auto* envelope=shells->Find(i)){
    if(patch||residence||block.cover||block.hip||plate.edge>=0||kind!=0||
       !buildRaisedShell(b,block,*envelope,file,ni)){
     UE_LOG(LogTemp,Error,TEXT("PILOT_SHELL_MISMATCH %d %d %d vertices=%d expected=%d atlas=%.2f recorded=%.2f"),
       key.X,key.Y,i,np,envelope->vertices,h,envelope->upper);
     co_return false;
    }
    ++spansMade;
    t.blocks.Add(MoveTemp(block));continue;
   }
   if(patch){
    if(kind||nr!=1||fitted||residence||block.hip||block.special||block.reported||block.districtModel>=0||
       block.cover||plate.edge>=0||FMath::Abs(h-3.2)>.015||np!=patch->sourceCount||
       (block.lo-patch->low).GetAbsMax()>.022||(block.hi-patch->high).GetAbsMax()>.022){
     UE_LOG(LogTemp,Error,TEXT("PILOT_CONFLICT_SOURCE %d %d %d kind=%d h=%.2f n=%d/%d flags=%d%d%d%d plate=%d"),
      key.X,key.Y,i,kind,h,np,patch->sourceCount,int(fitted),block.reported,block.cover,int(block.hip),plate.edge);
     co_return false;
    }
    for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))co_return false;
    block.poly=patch->poly;block.ends=patch->ends;
    if(!block.poly.Num()){t.blocks.Add(MoveTemp(block));continue;}
    block.lo=block.hi=block.poly[0];
    for(P p:block.poly){
     block.lo.X=FMath::Min(block.lo.X,p.X);block.lo.Y=FMath::Min(block.lo.Y,p.Y);
     block.hi.X=FMath::Max(block.hi.X,p.X);block.hi.Y=FMath::Max(block.hi.Y,p.Y);
    }
    centre=(block.lo+block.hi)*.5;
    base=terrain(centre);block.datum=base;block.top=base+h;
    np=block.poly.Num();ni=patch->roof.Num();
   }
   const bool cube=namsanActive&&!priorWater&&key==FIntPoint(9,-7)&&i==13;
   if(cube){
    if(patch||residence||block.hip||block.cover||block.districtModel>=0||recess||college(block)||
       !cubeFront(b,block,np,nr))co_return false;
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
   const bool civic=block.districtModel>=0&&!beforePlaces&&!earlierRoofs;
   if(cube){block.plantFitted=true;}
   else if(civic){
    if((fitted&&mount.tier==4)||block.hip)co_return false;
   }else if(block.place==SeoulPlaces::Church){
    block.plantFitted=true;
    sanctuary(b,block);
   }else if(college(block)){
    block.plantFitted=true;
    hallRoof(b,block);
   }else if(block.hip){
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
   const auto* restored=outlineFor(key,i);
   if(restored){
    if(patch||!restoreOutline(block,*restored,plate))co_return false;
    for(int j=0;j<ni;j++){int previous=file.i();if(previous<0||previous>=np)co_return false;}
    np=restored->nv;ni=restored->ni;
   }
   if(civic&&!publicRoof(b,block,key,i)){
    UE_LOG(LogTemp,Error,TEXT("CIVIC_ROOF_MISMATCH %d_%d %d n=%d model=%d"),key.X,key.Y,i,block.poly.Num(),block.districtModel);
    co_return false;
   }
   auto roofIndex=[&](int at){return restored?restored->roof[at]:patch?patch->roof[at]:file.i();};
   for(int j=0;j<ni;j+=3){
    int l=roofIndex(j),m=roofIndex(j+1),r=roofIndex(j+2);
    if(l<0||m<0||r<0||l>=np||m>=np||r>=np)co_return false;
    if(const auto* observation=layer.skin.Find(i))if(observation->roof)roofColor=observation->roof;
    if(civic)roofColor=civicPalette[block.districtModel];else if(block.districtModel==0)roofColor=0x416456;
    if(block.hip||cube||college(block)||block.place==SeoulPlaces::Church)continue;
    if(block.cover==6&&!layer.skin.Contains(i)&&!mount.paint)roofColor=0x738387;
    if(cap==RoofSkin)b.ink(roofColor);
    b.tri(cap,pos(block.poly[l],block.top),pos(block.poly[m],block.top),pos(block.poly[r],block.top));
   }
   b.color=FColor::White;
   if(cube){t.blocks.Add(MoveTemp(block));continue;}
   for(const auto& shopSite:coffeeSites)if(shopSite.tx==key.X&&shopSite.ty==key.Y&&shopSite.building==i){block.coffee=&shopSite;break;}
   double bestFront=1.e8;
   int begin=0;
   for(int end:block.ends){
    double area=0.;for(int j=begin,k=end-1;j<end;k=j++)area+=cross(block.poly[k],block.poly[j]);
    for(int j=begin,k=end-1;j<end;k=j++){
     P a=block.poly[k],d=block.poly[j];if((area<0)==(begin==0||patch!=nullptr||restored!=nullptr))Swap(a,d);
     double len=(d-a).Size();if(len<.035)continue;
     if(namsanActive&&key==FIntPoint(3,-10)&&i>=867&&i<=969)
      marketAwning(b,block,i,a,d);
     double az=terrain(a)-.6,dz=terrain(d)-.6;
     if(onRailPad){
      // Stop the wall at the rail slab. Where the same foundation
      // continues onto the bank, close the short drop to local ground.
      int pieces=FMath::Max(1,FMath::CeilToInt(len/.86));
      for(int hIndex=0;hIndex<pieces;hIndex++){
       P leftPad=a+(d-a)*(double(hIndex)/pieces);
       P rightPad=a+(d-a)*(double(hIndex+1)/pieces);
       P mid=(leftPad+rightPad)*.5;
       auto rail=layerAt(mid,base-5.4,1.26,1.5);
       double deck=rail.road&&rail.road->covered()?rail.level+.137+rail.road->headroom()+.608:-1.e6;
       double lowA=FMath::Min(base-.02,FMath::Max(deck,terrain(leftPad)-.24));
       double lowB=FMath::Min(base-.02,FMath::Max(deck,terrain(rightPad)-.24));
       b.face(Cement,pos(leftPad,lowA),pos(rightPad,lowB),pos(rightPad,base),pos(leftPad,base));
      }
      az=dz=base;
     }
     double split=FMath::Min(base+3.65,block.top);
     int style=(year&&year<185)?(design%5):design;
     bool shop=kind==1||kind==2;
     auto wall=[&](int mat,double bottomA,double bottomB,double top,P uv,P uv2){
      if(top>FMath::Min(bottomA,bottomB))b.face(mat,pos(a,bottomA),pos(d,bottomB),pos(d,top),pos(a,top),uv,uv2);};
     P u=(d-a)/len;
     if(!begin&&j==plate.edge&&!block.coffee){
      plate.along=u;
      if(len<3.64 || FMath::Abs(cross(plate.place-a,u))>.015)co_return false;
      if(recess){
       plate.place=recess->transform(plate.place);
       plate.along=recess->vector(plate.along).GetSafeNormal();
      }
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
      if((u|block.coffee->axis())<.999||FMath::Abs(cross(block.coffee->origin()-a,u))>.01)co_return false;
      coffeeShell(b,block,a,d,az,dz);continue;
     }
     if(block.coveredAccess&&accessWall(b,block,a,d,az,dz))continue;
     if(block.place==SeoulPlaces::Church)continue;
     if(block.place!=SeoulPlaces::Generic&&!begin){placeWall(b,block,a,d,az,dz);continue;}
     if(!previousFront&&kind!=4&&len>=1.3){
      if(!begin&&block.painted(j)){
       selectedHome.address(b,a,d,base,block.top,FMath::Min(az,dz)-.07);
       if(h>21&&len<=21.4)continue;
      }
      if(!onRailPad&&!block.coveredAccess&&!block.underGarage){
       double prevLow=az;
       seatWall(a,d,az,dz);
       if(verifyGrade&&prevLow-az>.8)UE_LOG(LogTemp,Display,TEXT("DEPTH_AT %d %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
         key.X,key.Y,i,block.usage,prevLow-az,a.X,a.Y,d.X,d.Y,block.datum,block.top);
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
   if(recess){
    // The roof triangles, plant and walls have already passed through
    // Builder. Move the matching collision shape once, retaining indices.
    block.lo=P(1.e8,1.e8);block.hi=-block.lo;
    for(auto& p:block.poly){
     p=recess->transform(p);
     block.lo.X=FMath::Min(block.lo.X,p.X);block.lo.Y=FMath::Min(block.lo.Y,p.Y);
     block.hi.X=FMath::Max(block.hi.X,p.X);block.hi.Y=FMath::Max(block.hi.Y,p.Y);
    }
   }
   t.blocks.Add(MoveTemp(block));
  }
  if(shells&&spansMade!=shells->Num())co_return false;
  if(!parcels.done())co_return false;
  if(checking&&(addedNames||addedLevels))UE_LOG(LogTemp,Display,TEXT("ESTATE_DATA %d %d names %d levels %d"),key.X,key.Y,addedNames,addedLevels);
  if(checking)UE_LOG(LogTemp,Display,TEXT("LEDGER_TILE %d %d records %d hips %d plates %d"),key.X,key.Y,t.registrations,t.sloping,t.plates.Num());
  if(unbuilt||courts.n!=courts.b.Num())co_return false;
  if(pads||roofBytes.n!=roofBytes.b.Num())co_return false;
  if(left||housing.n!=housing.b.Num())co_return false;
  int roads=file.i();if(roads<0||roads>20000)co_return false;
  FieldSheet sheet;if(!sheetFor(key,roads,sheet))co_return false;
  Bytes roadDesign;
  if(!corrected(roadDesign,FString::Printf(TEXT("Boulevard/%d_%d.bin"),key.X,key.Y))||roadDesign.i()!=0x424c5631||roadDesign.i()!=roads)co_return false;
  for(int i=0;i<roads;i++){
   if((i%12)==0&&sliceExpired())co_await std::suspend_always{};
   int firstRoad=b.parts[Boulevard].ProcVertexBuffer.Num();
   PaintPlan design;if(!design.read(roadDesign)||!reserveCrossingPaint(key,i,design,t))co_return false;
   double width=file.f();int flags=file.i(),lanes=file.i(),nodes=file.i();
   if(nodes<2||nodes>100000||width<.1||width>50)co_return false;
   bool foot=flags&1,deck=flags&2,major=flags&4,oneway=flags&8;
   const SeoulSeats::Approach* deckPin=nullptr;
   if(!foot&&seatPins())for(const auto& r:SeoulSeats::approaches)
    if(r.road==i&&key==FIntPoint(r.x,r.y)){deckPin=&r;break;}
   const bool slenderEntry=deckPin&&key==FIntPoint(-4,4);
   const bool bonghwa=deckPin&&key==FIntPoint(8,-4)&&i==301;
   // The legacy importer modeled an untagged slip road as 0.7 of one lane.
   // The supplemental graph uses a complete lane where both ends were verified.
   if(const auto* indices=modelRamps.Find(key);indices&&indices->Contains(i)){
    if(!oneway||foot||deck||lanes!=1||FMath::Abs(width-2.24)>.008){
     UE_LOG(LogTemp,Error,TEXT("PILOT_RAMP_MISMATCH %d %d %d"),key.X,key.Y,i);
     co_return false;
    }
    width=3.2;
   }
   const auto* joinedRamp=network.rampAt(key.X,key.Y,i);
   if(joinedRamp){
    if(flags!=joinedRamp->flags||nodes!=joinedRamp->points||!oneway||foot||deck||
       lanes!=1||FMath::Abs(width-2.24)>.008)co_return false;
    lanes=joinedRamp->lanes;width=3.2*lanes;
   }
   if(plazaSideRoad(key,i)){
    if(!oneway||foot||deck||lanes<1||lanes>2)co_return false;
    width=3.2;lanes=1;
   }
   bool lanePaintOneWay=oneway;
   if(!reserveRegisteredPaint(key,i,design))co_return false;
   if(const auto* ring=ringPaint(key,i)){
    // The driver already forbids reverse edges on these circulating lanes.
    // Change the shader's centre divider only. Leave lane surfaces untouched.
    if(foot||deck||oneway||FMath::Abs(design.total-ring->length)>.08){
     UE_LOG(LogTemp,Error,TEXT("RING_PAINT_MISMATCH %d %d %d"),key.X,key.Y,i);co_return false;
    }
    lanePaintOneWay=true;
   }
   const auto* dashRows=dashStart(key,i);
   if(dashRows&&(foot||deck||oneway||lanes!=2||FMath::Abs(dashRows->total-design.total)>.08)){
    UE_LOG(LogTemp,Error,TEXT("DIVIDER_DATA_FAIL %d %d %d"),key.X,key.Y,i);co_return false;
   }
   // The Hannam inventory and both directed links have two lanes.
   const bool insideScreen=samilActive&&key==FIntPoint(12,-5)&&(i==72||i==74||i==75);
   if(insideScreen&&(!oneway||deck||foot||nodes!=2||lanes!=(i==75?1:3)||FMath::Abs(width-3.2*lanes)>.02))co_return false;
   const bool campus=samilActive&&key==FIntPoint(-5,-2)&&i==150;
   if(campus&&(foot||deck||nodes!=30||oneway||FMath::Abs(width-3.84)>.01))co_return false;
   const bool hannam=samilActive&&key==FIntPoint(2,3)&&(i==3||i==20||i==192||i==193);
   if(hannam){
    if(!oneway||foot||deck!=(i==3||i==20)||lanes!=(i==20||(i==192&&!priorSurvey)?2:3)){
     UE_LOG(LogTemp,Error,TEXT("HANNAM_TILE_FAIL %d %d %d"),i,flags,lanes);co_return false;
    }
    width=6.4;lanes=2;design.limit=50;
   }
   const auto* access=accessSurface(key,i);
   if(access){
    if(flags!=access->flags||lanes!=access->prior||FMath::Abs(width-access->orig)>.013||
       FMath::Abs(design.total-access->total)>.131||design.limit!=access->before||deck||foot||dashRows){
     UE_LOG(LogTemp,Error,TEXT("ACCESS_MISMATCH road=%d tile=%d_%d flags=%d lanes=%d width=%.3f limit=%d"),i,key.X,key.Y,flags,lanes,width,design.limit);co_return false;
    }
    width=access->width;lanes=access->lanes;design.limit=access->limit;
   }
   const auto* slip=namsanActive?SeoulSlips::surface(key.X,key.Y,i):nullptr;
   if(slip){
    if(flags!=8||lanes!=slip->prior||nodes!=slip->points||FMath::Abs(width-slip->original)>.012||
       FMath::Abs(design.total-slip->distance)>.09||design.limit!=slip->was||access||joinedRamp||dashRows){
     UE_LOG(LogTemp,Error,TEXT("SLIP_SHAPE_FAIL key=%d_%d road=%d flags=%d lanes=%d w=%.3f length=%.3f limit=%d"),key.X,key.Y,i,flags,lanes,width,design.total,design.limit);co_return false;
    }
    width=slip->width;lanes=slip->lanes;design.limit=slip->limit;
   }
   const bool singleFile=alleyActive&&!access&&!slip&&SeoulAlleys::candidate(flags,lanes,width)&&
    SeoulAlleys::surface(key.X,key.Y,i);
   if(singleFile)lanes=1;
   const double baseRoadWidth=width;
   const int baseRoadLanes=lanes;
   int trailColor=layer.paths.FindRef(i);
   // Join the two surveyed carriageways at one median. Extra approach lanes
   // widen away from the through lanes at the ITS link transitions.
   bool onSquare=!priorSurvey&&((key==FIntPoint(0,-1)&&(i==309||i==342||i==464||i==485))||(key==FIntPoint(0,0)&&(i==195||i==221)));
   bool southboundSquare=onSquare&&(key.Y<0?(i==309||i==464):i==195);
   bool junction=onSquare&&key.Y<0&&(i==464||i==485);
   if(onSquare&&(!major||!oneway||deck||lanes!=(southboundSquare?3:4)+int(junction)))co_return false;
   auto approach=[&](double y){return onSquare&&!junction?3.2*FMath::SmoothStep(24.95,52.81,-y):0.;};
   auto median=[&](double y){
    return y<0.?13.58+.0272*y:13.58+.0268*y;
   };
   P a=file.point();double ya=file.f();double distance=0;P previousNormal(0,0);
   const bool inMarket=namsanActive&&key==FIntPoint(3,-10);
   const bool stalls=inMarket&&i==40;
   const bool alley=inMarket&&i==74;
   const bool sideAlley=inMarket&&i==76;
   const auto* salesPath=stalls?SeoulMarket::road:alley?SeoulMarket::fork:nullptr;
   if(salesPath){
    if(flags||lanes!=2||FMath::Abs(width-5.76)>.012||nodes!=(stalls?9:5)||
       (a-planar(salesPath[0].original)).Size()>.018)co_return false;
   }
   if(sideAlley){
    if(flags||nodes!=5||(a-planar(SeoulMarket::fork[3].original)).Size()>.018)co_return false;
    a=planar(SeoulMarket::fork[3].fit);
   }
   const auto* yardWalk=namsanActive&&key==FIntPoint(-12,8)?courtyardPath(i):nullptr;
   if(yardWalk){
    if(!foot||deck||nodes!=yardWalk->oldCount||FMath::Abs(width-2.24)>.015)co_return false;
    for(int j=0;j<nodes;++j){
     P source=j?file.point():a;
     if(j)file.f();
     if((source-P(yardWalk->old[j].x,yardWalk->old[j].y)).Size()>.016)co_return false;
    }
    a=P(yardWalk->line[0].x,yardWalk->line[0].y);
    nodes=yardWalk->newCount;
   }
   const auto* interchange=(samilActive&&deck&&!foot)?SeoulDeckJoin::find(key.X,key.Y,i):nullptr;
   if(namsanActive&&key==FIntPoint(-9,3)&&deck&&!foot)interchange=mokdongEdge(i);
   if(interchange&&(interchange->flags!=flags||interchange->n!=nodes||FMath::Abs(width-interchange->width)>.012||
      (P(interchange->ax,interchange->ay)-a).GetAbsMax()>.012)){
    UE_LOG(LogTemp,Error,TEXT("RAMP_DECK_MISMATCH %d %d %d"),key.X,key.Y,i);co_return false;
   }
   if(joinedRamp&&(xy(a)-joinedRamp->begin).length()>.024)co_return false;
   const auto* crossing=network.separatedDecks?SeoulCrests::lookup(key.X,key.Y,i):nullptr;
   if(crossing&&(flags!=crossing->flags||nodes!=crossing->n||FMath::Abs(width-crossing->width)>.012||
      (a-P(crossing->ax,crossing->ay)).GetAbsMax()>.025||levels.strips.size()<=size_t(crossing->strip)||
      levels.strips[crossing->strip].way!=crossing->way))co_return false;
   const auto originalLimit=design.limit;
   const auto* zone=priorityStreet(key,i);
   if(zone&&(deck||foot||flags!=zone->flags||FMath::Abs(zone->total-design.total)>.13||
       FMath::Abs(zone->width-width)>.012||originalLimit!=zone->prior)){
    UE_LOG(LogTemp,Error,TEXT("PRIORITY_TILE_FAIL key=%d_%d road=%d id=%d f=%d w=%.3f len=%.3f was=%d"),key.X,key.Y,i,zone->id,flags,width,design.total,design.limit);
    co_return false;
   }
   for(int j=1;j<nodes;j++){
    width=baseRoadWidth;lanes=baseRoadLanes;design.limit=originalLimit;
    if(!originalRoutes&&!priorSurvey&&!network.bindSection(key.X,key.Y,i,j,oneway,width,lanes)){
     UE_LOG(LogTemp,Error,TEXT("PILOT_SECTION_MISMATCH %d %d %d %d"),key.X,key.Y,i,j);
     co_return false;
    }
    if(namsanActive&&key==FIntPoint(0,8)&&i==161&&j<=3){
     if(nodes!=20||flags!=14||lanes!=3||FMath::Abs(width-9.6)>.01)co_return false;
     width=6.4;lanes=2;
    }
    P end=yardWalk?P(yardWalk->line[j].x,yardWalk->line[j].y):file.point();
    double yb=yardWalk?0.:file.f();P delta=end-a;
    // The red treatment ends at the yellow crossing below the school.
    const bool schoolRed=namsanActive&&key==FIntPoint(-3,1)&&lanes==4&&
     FMath::Abs(width-13.8)<.02&&
     ((a-P(-2194.09,1732.52)).Size()<.03||(a-P(-2167.64,1715.84)).Size()<.03||
      (a-P(-2207.81,1748.28)).Size()<.03||(a-P(-2121.06,1689.79)).Size()<.03);
    const bool jeonnong=namsanActive&&key==FIntPoint(7,-1)&&i==128;
    if(jeonnong){
     if(flags||lanes!=4||nodes!=3||FMath::Abs(width-12.8)>.01||
        (!((j==1?end:a)-P(7646.81,-461.87)).IsNearlyZero(.02)))co_return false;
     lanes=2;width=6.4;
    }
    const bool pickup=namsanActive&&key==FIntPoint(11,6)&&i==178;
    if(pickup&&(nodes!=2||lanes!=3||flags!=8||(a-P(11122.81,6874.81)).Size()>.025||
       (end-P(11088.92,6889.03)).Size()>.025))co_return false;
    const auto jong=namsanActive?SeoulLocalRoads::road(key.X,key.Y,i,nodes):0;
    if(jong&&!(i==544&&j==1)){
     if(flags!=12||lanes!=2||FMath::Abs(width-6.4)>.012)co_return false;
     lanes=SeoulLocalRoads::countLanes(jong,(a.X+end.X)*.5);width=SeoulLocalRoads::span(lanes);
    }
    if(access){
     if((j==1&&(a-P(access->x,access->y)).Size()>.022)||
        (j==nodes-1&&(end-P(access->ex,access->ey)).Size()>.022)||
        FMath::Abs(width-access->width)>.012||lanes!=access->lanes)co_return false;
    }
    if(slip&&((j==1&&(a-P(slip->x,slip->y)).Size()>.016)||
       (j==nodes-1&&(end-P(slip->endX,slip->endY)).Size()>.016)||
       FMath::Abs(width-slip->width)>.01||lanes!=slip->lanes)){
     UE_LOG(LogTemp,Error,TEXT("SLIP_SPAN_FAIL key=%d_%d road=%d leg=%d"),key.X,key.Y,i,j);co_return false;
    }
    if(inMarket&&(i==77||i==78)){
     // Both stubs in the legacy street layer lead through solid homes.
     // Keep records in sequence but do not draw asphalt through shops.
     if(flags||nodes!=(i==77?5:2)||lanes!=2||FMath::Abs(width-5.76)>.012)co_return false;
     if(j==1&&(a-planar(SeoulMarket::road[i==77?7:5].original)).Size()>.018)co_return false;
     if(j==nodes-1&&(end-(i==77?P(3396.33,-9025.45):P(3364.58,-9055.01))).Size()>.018)co_return false;
     distance+=delta.Size();a=end;ya=yb;continue;
    }
    if(salesPath){
     if((end-planar(salesPath[j].original)).Size()>.018)co_return false;
     end=planar(salesPath[j].fit);
     delta=end-a;
     width=stalls?(j==8?5.76:SeoulMarket::paved):SeoulMarket::sideWidth(j);
     lanes=1;
    }
    const int gyoBranch=gyoActive?SeoulGyo::branch(key.X,key.Y,i,j):-1;
    if(gyoBranch>=0){
     const auto& ga=SeoulGyo::entry[gyoBranch];
     const auto& gb=SeoulGyo::entry[gyoBranch+1];
     if((a-P(ga.x,ga.y)).Size()>.018||(end-P(gb.x,gb.y)).Size()>.018||
        flags!=(gyoBranch<5?8:10)||lanes!=(gyoBranch<5?2:1)||FMath::Abs(width-(gyoBranch<5?6.4:2.24))>.015){
      UE_LOG(LogTemp,Error,TEXT("GYO_ENTRY_MISMATCH s=%d width=%.3f flags=%d"),gyoBranch,width,flags);
      co_return false;
     }
     width=3.2;lanes=1;design.limit=30;
    }
    const bool viaToegye=slip&&slip->way==783692390ULL;
    const int rampPoint=viaToegye?(key.X?4:0)+j:0;
    if(viaToegye){
     // Check each source point before following the remeasured lane.
     // The two tile sections share the same corrected boundary point.
     if(rampPoint<1||rampPoint>=int(UE_ARRAY_COUNT(SeoulSlips::entry)))co_return false;
     const auto& start=SeoulSlips::entry[rampPoint-1];
     const auto& next=SeoulSlips::entry[rampPoint];
     if((end-P(next.x,next.y)).Size()>.022)co_return false;
     a=P(start.ex,start.ey);
     end=P(next.ex,next.ey);
     delta=end-a;
    }
    const auto* olympic=namsanActive?SeoulOlympic::approach(key.X,key.Y,i,j):nullptr;
    if(olympic){
     if(flags!=12||lanes!=2||FMath::Abs(width-6.4)>.02||slip||access||joinedRamp||dashRows||
        (a-P(olympic->ax,olympic->ay)).Size()>.014||(end-P(olympic->bx,olympic->by)).Size()>.014){
      UE_LOG(LogTemp,Error,TEXT("OLYMPIC_MISMATCH %d %d"),i,j);co_return false;
     }
     width=3.2*olympic->count;lanes=olympic->count;
    }
    const bool upSopa=namsanActive&&key==FIntPoint(0,1)&&i==173;
    const int approachArm=namsanActive&&key==FIntPoint(-3,6)&&(i==16||i==32||i==33)?i:0;
    const bool hillLane=namsanActive&&key==FIntPoint(0,4)&&i==5&&j>=4&&j<=14;
    if(hillLane){
     const auto& hs=SeoulNamsan::street[j-4];
     const auto& he=SeoulNamsan::street[j-3];
     if(flags!=8||nodes!=19||lanes!=3||FMath::Abs(width-9.6)>.02||
        (a-P(hs.x,hs.y)).Size()>.02||(end-P(he.x,he.y)).Size()>.02)co_return false;
     width=3.84;lanes=1;design.limit=30;
    }
    if(interchange&&(!SeoulDeckJoin::elevatedPoint(*interchange,j,end.X,end.Y,yb)||FMath::Abs(width-interchange->width)>.012)){
     UE_LOG(LogTemp,Error,TEXT("RAMP_GRADE_MISMATCH %d %d %d %d"),key.X,key.Y,i,j);co_return false;
    }
    if(joinedRamp&&j==nodes-1&&(xy(end)-joinedRamp->end).length()>.024)co_return false;
    if(crossing&&j==nodes-1&&(end-P(crossing->bx,crossing->by)).GetAbsMax()>.025)co_return false;
    const auto* pocket=network.turnPocket(key.X,key.Y,i,j);
    if(pocket){
     auto& link=network.links[pocket->approach];
     P p0=pt(network.nodes[link.a].p),p1=pt(network.nodes[link.b].p);
     if(pocket->orientation<0)Swap(p0,p1);
     if(oneway!=(pocket->reverse<0)||foot||deck||lanes!=(pocket->measured()?pocket->nominalLanes:2)||FMath::Abs(width-2.*pocket->half())>.01||
        (p0-a).Size()>.015||(p1-end).Size()>.015)co_return false;
    }
    double length=delta.Size();
    if(changes)if(auto* range=changes->replaced(i,j)){
     if((j==range->first&&(a-planar(range->a)).Size()>.08)||(j==range->last&&(end-planar(range->b)).Size()>.08)){
      UE_LOG(LogTemp,Error,TEXT("ROAD_REPLACEMENT_MISMATCH %d %d %d %d"),key.X,key.Y,i,j);
      co_return false;
     }
     // Street trees are filtered before connectionMeshes builds the graded
     // surface. Retain each open-cut footprint for that pass without adding
     // a phantom drivable surface or excluding trees above the buried tubes.
     if(((sinwolActive&&SeoulSinwol::approach(range->way))||
         (seoripulActive&&SeoulSeoripul::part(range->way))||
         (namsanActive&&SeoulNamsan::part(range->way)))&&length>.08)
      t.entryFootprints.Add({a,end,.5*width,0.,0.,false,false,oneway,lanes,design.limit});
     distance+=length;a=end;ya=yb;previousNormal=P(0,0);continue;
    }
    if(namsanActive&&key==FIntPoint(0,4))if(int branch=SeoulRoads::ItaewonSplit::surface(i,j)){
     if(foot||deck||!oneway||FMath::Abs(width-6.4)>.02||lanes!=2||
        (i==16&&(xy(a)-SeoulRoads::ItaewonSplit::spine[0]).length()>.02)||
        (i==126&&j==nodes-1&&(xy(end)-SeoulRoads::ItaewonSplit::spine[0]).length()>.02)){
      UE_LOG(LogTemp,Error,TEXT("ITAEWON_MISMATCH mesh=%d leg=%d lanes=%d width=%.2f"),i,j,lanes,width);co_return false;
     }
     itaewonStreet(t,b,a,end,branch,design.limit,i,j);
     distance+=length;a=end;ya=yb;previousNormal=P(0,0);continue;
    }
    if(seoripulActive&&key==FIntPoint(1,9)&&i==135&&(j==1||j==nodes-1)){
     const int forkSide=j==1?1:-1;
     if(foot||deck||!oneway||nodes!=21||lanes!=(singleFile?1:2)||
        (xy(j==1?a:end)-SeoulRoads::SeochoSplit::fork).length()>.018||
        (xy(j==1?end:a)-SeoulRoads::SeochoSplit::join(forkSide)).length()>.018)co_return false;
     seoriStreet(t,b,forkSide,design.limit);
     distance+=length;a=end;ya=yb;previousNormal=P(0,0);continue;
    }
    bool skipWalk=false;
    if(foot&&!replaceOverpass(b,key,i,j,nodes,flags,width,a,end,skipWalk))co_return false;
    if(foot&&!skipWalk&&namsanActive&&!priorWater)if(const auto* span=waterMatch(key,i)){
     if(!waterPiece(b,t,*span,j,nodes,flags,width,a,end,distance)){
      UE_LOG(LogTemp,Error,TEXT("WATER_PATH_MISMATCH key=%d_%d road=%d j=%d width=%.2f flags=%d"),key.X,key.Y,i,j,width,flags);
      co_return false;
     }
     skipWalk=true;
    }
    if(skipWalk){distance+=length;a=end;ya=yb;previousNormal=P(0,0);continue;}
    if(samilActive&&key==FIntPoint(1,1)&&i==39){
     if(!foot||deck||nodes!=2||(a-samilWalkA()).Size()>.12||(end-samilWalkB()).Size()>.12)co_return false;
     distance+=length;a=end;ya=yb;continue;
    }
    if(fittedSegment(key,i,j)){distance+=length;a=end;ya=yb;continue;}
    if(length>.08){
     P dir=delta/length,side(-dir.Y,dir.X);double half=.5*width;
     double rise=.094+(i%11)*.001+(major?.017:0.);
     deck=bool(flags&2);
     double ha=deck&&ya>-1000?ya:terrain(a),hb=deck&&yb>-1000?yb:terrain(end);
     if(network.deckAt(key.X,key.Y,i,j,xy(a),xy(end),ha,hb))deck=true;
     // Isu. The 1 m stream raster extends two metres beyond the
     // recorded abutment of 801469261, onto the 4.47 m joining span
     // 801469259. Carry the paved contact to its previous road joint.
     // Keep water below the same surface and the viaduct well above.
     if(namsanActive&&key==FIntPoint(0,8)&&i==123&&j==2){
      if(deck||foot||!oneway||lanes!=1||FMath::Abs(width-3.2)>.012||
         (a-P(742.35,8282.35)).Size()>.012||(end-P(742.31,8277.88)).Size()>.012)co_return false;
      deck=true;
     }
     const uint64 upper=key==FIntPoint(2,7)&&network.separatedDecks?
       SeoulRoads::Terminal::heightAt(i,j,xy(a),xy(end),ha,hb):0;
     if(upper==SeoulRoads::Terminal::Mismatch){
      UE_LOG(LogTemp,Error,TEXT("TERMINAL_MESH_MISMATCH %d %d %d/%d at %.4f %.4f to %.4f %.4f"),i,j,nodes,flags,a.X,a.Y,end.X,end.Y);
      co_return false;
     }
     if(upper)deck=true;
     const bool abutment=namsanActive&&!foot&&!deck&&!onSquare&&!pocket&&!olympic&&!stalls&&
      spanGround.surface(xy(a),xy(end),ha,hb);
     // A raised zebra is registered to its own roadway. Never trim a
     // stripe on an unrelated street underneath or on the opposite deck.
     const auto* onApproach=deck&&deckPin&&
        (a+delta*project(P(deckPin->cx,deckPin->cy),a,delta)-P(deckPin->cx,deckPin->cy)).Size()<13.?deckPin:nullptr;
     const bool aisle=upper&&upper!=715692653ULL;
     const int gapIndex=useOpenings&&namsanActive&&deck&&!foot?SeoulOpenings::find(key.X,key.Y,i,j):-1;
     if(!SeoulOpenings::fits(gapIndex,length,a.X,a.Y,end.X,end.Y)){
      UE_LOG(LogTemp,Error,TEXT("DECK_CUT_MISMATCH %d %d road=%d span=%d"),key.X,key.Y,i,j);
      co_return false;
     }
     const auto* inset=originalRoutes||oldPaint?nullptr:streetSection(key,i,j);
     if(inset&&(deck||foot||pocket||onSquare||crossing||FMath::Abs(width-inset->width)>.012||
        (a-P(inset->ax,inset->ay)).Size()>.02||(end-P(inset->bx,inset->by)).Size()>.02)){
      UE_LOG(LogTemp,Error,TEXT("STREET_FIT_MISMATCH %d %d %d/%d"),key.X,key.Y,i,j);co_return false;
     }
     auto squareX=[&](P q,double lateral){
      double fitted=median(q.Y)+(southboundSquare?-lateral:lateral);
      // Tie back into the unchanged junctions instead of cutting across their end caps.
      double mix=FMath::SmoothStep(155.,258.,q.Y);
      return FMath::Lerp(fitted,q.X+(southboundSquare?-1.:1.)*(lateral-half),mix);
     };
     if(campus&&j<=3){
      // The municipal polygon flares onto the crossing at Gajwa-ro.
      t.roads.Add({a,end,j==1?7.58:j==2?4.95:3.47,ha,hb,deck,false,false,2,design.limit});
     }else if(onSquare){
      // Road queries use the same longitudinal samples as the mesh.
      int slices=FMath::Max(1,FMath::CeilToInt(length/5.));
      auto centre=[&](P q){return P(squareX(q,half+.5*approach(q.Y)),q.Y);};
      for(int sl=0;sl<slices;sl++){
       double f0=double(sl)/slices,f1=double(sl+1)/slices;
       P v0=a+delta*f0,v1=a+delta*f1;
       double taper=approach((v0.Y+v1.Y)*.5);
       t.roads.Add({centre(v0),centre(v1),half+taper*.5,FMath::Lerp(ha,hb,f0),FMath::Lerp(ha,hb,f1),deck,foot,oneway,lanes+int(taper>2.9),design.limit});
      }
     }else if(pocket){
      // Surface queries (including kerb/sidewalk suppression) follow the
      // asymmetric mesh instead of widening the opposing lane symmetrically.
      int divisions=FMath::CeilToInt(length/1.5);
      for(int t0=0;t0<divisions;t0++){
       const double f0=double(t0)/divisions,f1=double(t0+1)/divisions;
       auto centre=[&](double f0_){
        const auto x=length*f0_;
        return a+delta*f0_+side*(.5*(pocket->across(x,-half)+pocket->across(x,half)));
       };
       const double x=length*(f0+f1)*.5;
       const double radius=.5*(pocket->across(x,half)-pocket->across(x,-half));
       t.roads.Add({centre(f0),centre(f1),radius,FMath::Lerp(ha,hb,f0),FMath::Lerp(ha,hb,f1),
                    false,false,oneway,pocket->threeLanes(x)?3:pocket->measured()?lanes:(radius>3.94?3:2),design.limit});
      }
     }else if(olympic){
      if(foot||deck||inset)co_return false;
      const double lo=network.centreShift(olympic->id,0.),hi=network.centreShift(olympic->id,1.);
      t.roads.Add({a+side*lo,end+side*hi,half,ha,hb,false,false,true,lanes,design.limit});
     }else if(stalls){
      if(deck||inset||foot||oneway)co_return false;
      t.roads.Add({end,a,half,hb,ha,false,false,true,1,design.limit});
      if(j==1)marketSign(t,b,a,dir);
     }else if(!inset){
      if(abutment)t.landingRoads.Add(t.roads.Num(),i);
      t.roads.Add({a,end,half,ha,hb,deck||abutment,foot,oneway,lanes,design.limit});
     }
     if(gyoBranch>=0){
      if(!deck)co_return false;
      gyoEntrySlab(b,key,i,j,gyoBranch,distance,design);
      distance+=length;a=end;ya=yb;previousNormal=P(0,0);continue;
     }
     if(verifyGrade&&slip&&slip->width<slip->original){
      if(foot||deck||pocket||inset||FMath::Abs(half-.5*slip->width)>.007)co_return false;
      formerEdges.Add({a,delta,.5*slip->original,half,slip->way});
     }
     if(verifyGrade&&access&&access->width<access->orig){
      if(foot||deck||pocket||inset||FMath::Abs(half-.5*access->width)>.007)co_return false;
      formerEdges.Add({a,delta,.5*access->orig,half,access->way});
     }
     const int fan=(deck&&namsanActive&&key==FIntPoint(-9,3)&&
        ((i==22&&j<=3)||i==205||(i==124&&j>=7)))?i:0;
     if(fan){
      if(!forkGeometry(i,j,flags,width,nodes,a,end))co_return false;
      if(i!=124)t.forkArms.Add(t.roads.Num()-1,fan);
     }
     const bool priorityPart=zone&&distance+length>zone->lo&&distance<zone->hi;
     if(priorityPart){
      if(deck||campus||foot||inset||pocket||onSquare||crossing||dashRows||FMath::Abs(width-zone->width)>.012){
       UE_LOG(LogTemp,Error,TEXT("PRIORITY_SEGMENT_FAIL id=%d road=%d seg=%d width=%.3f deck=%d fit=%d pocket=%d dash=%d"),zone->id,i,j,width,int(deck),int(inset!=nullptr),int(pocket!=nullptr),int(dashRows!=nullptr));
       co_return false;
      }
      t.priority.Add(t.roads.Num()-1,Tile::Priority{zone,distance});
     }
     auto joint=[side](P v){
      if(v.IsNearlyZero()||(v|side)<.21)return side;
      return (v+side)/(1.+(v|side));
     };
     P startAxis=joint(previousNormal),endAxis=side;
     if(viaToegye){
      if(rampPoint+1<int(UE_ARRAY_COUNT(SeoulSlips::entry))){
       const auto& v=SeoulSlips::entry[rampPoint+1];
       P fwd=(P(v.ex,v.ey)-end).GetSafeNormal();
       endAxis=joint(P(-fwd.Y,fwd.X));
      }
      if(j==1&&rampPoint>1){
       const auto& prev=SeoulSlips::entry[rampPoint-2];
       P in=(a-P(prev.ex,prev.ey)).GetSafeNormal();
       startAxis=joint(P(-in.Y,in.X));
      }
     }else if(salesPath&&j+1<nodes){
      const P fwd=(planar(salesPath[j+1].fit)-end).GetSafeNormal();
      endAxis=joint(P(-fwd.Y,fwd.X));
     }else if(yardWalk&&j+1<nodes){
      const auto& at=yardWalk->line[j+1];P fwd=(P(at.x,at.y)-end).GetSafeNormal();
      endAxis=joint(P(-fwd.Y,fwd.X));
     }else if(j+1<nodes){int addr=file.n;P fwd=(file.point()-end).GetSafeNormal();file.n=addr;endAxis=joint(P(-fwd.Y,fwd.X));}
     // The shared end plane is also the starting plane of the ordinary
     // road that leaves the north end of the Seohaean green crossing.
     const RoadLevels::Station* capJoint=nullptr;
     if(network.separatedDecks&&key==FIntPoint(-13,9)&&i==98&&j==1){
      if(levels.strips.size()<=62||levels.strips[62].way!=554727794ULL||deck||foot||
         FMath::Abs(20.2-width)>.015)co_return false;
      capJoint=&levels.strips[62].samples.back();
      if((a-planar(capJoint->p)).Size()>.05)co_return false;
      startAxis=planar(capJoint->n);
      if((startAxis|side)<.9)co_return false;
     }
     auto fittedAxis=[&](double f){return length<half*.53?side:FMath::Lerp(startAxis,endAxis,f);};
     if(inset){
      ++t.fittedSections;
      const int parts=inset->count-1;
      auto prior=fitSpan(*inset,0.,half);
      P p0=a+fittedAxis(0.)*prior.shift;
      double z0=terrain(p0);
      for(int n=1;n<=parts;n++){
       const double f=double(n)/parts;
       const auto nextSpan=fitSpan(*inset,f,half);
       const P p1=a+delta*f+fittedAxis(f)*nextSpan.shift;
       const double z1=terrain(p1),w=prior.radius+nextSpan.radius;
       t.roads.Add({p0,p1,.5*w,z0,z1,false,false,oneway,fittedLaneCount(lanes,w),design.limit});
       p0=p1;z0=z1;prior=nextSpan;
      }
     }
     int crest=0;
     if(crossing){
      if(deck||pocket||onSquare)co_return false;
      const auto& vault=levels.strips[crossing->strip];
      for(auto& sample:vault.samples)
       if((planar(sample.p)-(a+end)*.5).Size()<.5*length+vault.edge+32.){crest=crossing->strip;break;}
      t.roads.Last().crest=crest;
     }
     previousNormal=side;
     bool woodPath=foot&&!deck&&width<=5.8&&t.type(a+delta*.5)==1;
     // Keep the surveyed path at grade wherever a generated deck or
     // its side rail would occupy the carriageway. The regular floor
     // material sits below the asphalt in the shared portion.
     if(woodPath&&!priorSurvey&&length>=13.&&half>=.78&&half<=1.625){
      P middle=a+delta*.5;
      double bank=(terrain(middle+side)-terrain(middle-side))*.5;
      if(SeoulTrail::use(length,half*2.,bank)&&
         SeoulTrail::overlapsSurface(network,{a.X,a.Y},{end.X,end.Y},half,
          [&](SeoulRoads::XY v){return terrain(P(v.x,v.y));}))woodPath=false;
     }
     if(yardWalk)woodPath=false;
     if(foot&&!deck){
      t.roads.Last().walkHeight=woodPath?.137:rise-(trailColor?.022:.05);
      FIntPoint lo=t.bin(P(FMath::Min(a.X,end.X)-half,FMath::Min(a.Y,end.Y)-half));
      FIntPoint hi=t.bin(P(FMath::Max(a.X,end.X)+half,FMath::Max(a.Y,end.Y)+half));
      for(int bx=lo.X;bx<=hi.X;bx++)for(int by=lo.Y;by<=hi.Y;by++)
       t.pathBins.FindOrAdd(FIntPoint(bx,by)).Add(t.roads.Num()-1);
     }
     if(woodPath&&!crest&&timberPath(t,b,a,dir,length,half,distance)){distance+=length;a=end;ya=yb;continue;}
     bool landing=!deck&&(levels.closeToLanding(xy(a))||levels.closeToLanding(xy(end)));
     // Only subdivide a narrow interval at a verified ramp mouth.
     const bool nearRamp=!oldPaint&&!joinedRamp&&!deck&&!foot&&!onSquare&&!pocket&&
      (network.nearJoin(xy(a),24.)||network.nearJoin(xy(end),24.)||network.nearJoin(xy((a+end)*.5),24.));
     const bool collegeThroat=samilActive&&key==FIntPoint(-5,-2)&&i==0&&(j==4||j==5);
     int cuts=FMath::Max(1,FMath::CeilToInt(length/(collegeThroat?.68:nearRamp?1.12:crest?.76:capJoint?1.05:pocket&&pocket->split?1.:landing?1.15:woodPath?1.58:deck?2.25:5.)));
     if(gyoActive&&!deck&&(SeoulGyo::region(a.X,a.Y,8.)||SeoulGyo::region(end.X,end.Y,8.)))
      cuts=FMath::Max(cuts,FMath::CeilToInt(length/.88));
     if(namsanActive&&!inset&&!deck&&spanGround.intersects(xy(a),xy(end)))
      cuts=FMath::Max(cuts,FMath::CeilToInt(length/1.25));
     if(hillLane||(namsanActive&&key==FIntPoint(0,4)&&i==61))cuts=FMath::Max(cuts,FMath::CeilToInt(length/.91));
     if(namsanActive&&key==FIntPoint(-9,3)&&
        fan)cuts=FMath::Max(cuts,FMath::CeilToInt(length/.44));
     if(inset)cuts=inset->count-1;
     if(olympic)cuts=FMath::Max(cuts,FMath::CeilToInt(length/.98));
     if(slip)cuts=FMath::Max(cuts,FMath::CeilToInt(length/.93));
     if(upSopa||approachArm)cuts=FMath::Max(cuts,FMath::CeilToInt(length/.92));
     if(onApproach)cuts=FMath::Max(cuts,FMath::CeilToInt(length/.46));
     if(priorityPart)cuts=FMath::Max(cuts,FMath::CeilToInt(length/.77));
     DividerSlices stripPoints;
     if(dashRows&&!inset&&!deck&&!pocket&&!onSquare&&!crest&&!capJoint){
      dividerCuts(dashRows,distance,length,cuts,stripPoints);
      if(!stripPoints.IsEmpty())cuts=stripPoints.Num()-1;
     }
     for(int q=0;q<cuts;q++){
      double from=length*q/cuts,to=length*(q+1)/cuts;
      if(!stripPoints.IsEmpty()){from=stripPoints[q];to=stripPoints[q+1];}
      if(!deck&&foot&&channelGap(a+.5*(from+to)*dir))continue;
      P run=design.nearest(distance+from,distance+to);
      if(fan)run=P(0.,0.);
      if(singleFile||(access&&access->lanes==1))run=P(0.,0.);
      if(olympic)run=P(-18.,design.total+18.);
      if(slip&&slip->way==522341591ULL)run=P(10.2,design.total-7.32);
      if(slip&&slip->lanes==1)run=P(0.,0.);
      if(onApproach){
       P away=a+dir*((from+to)*.5)-P(onApproach->cx,onApproach->cy);
       double gap=FMath::Abs(away|P(-onApproach->uy,onApproach->ux));
       if(gap<3.5||bonghwa)run=P(0.,0.);
      }
      const bool shared=priorityPart&&distance+.5*(from+to)>=zone->lo&&distance+.5*(from+to)<zone->hi;
      const bool edgePaint=run.Y>run.X&&distance+from>=run.X+.21&&distance+to<=run.Y-.21;
      if(shared)run=P(0.,0.);
      auto pt=[&](double s,double offset,double bias){
       P edge=(oldPaint||(foot&&!woodPath)||deck||length<half*.53)?side:FMath::Lerp(startAxis,endAxis,FMath::Clamp(s/length,0.,1.));
       if(olympic)offset+=network.centreShift(olympic->id,s/length);
       if(pocket)offset=pocket->across(s,offset);
       if(inset)offset=fitSpan(*inset,s/length,half).across(offset,half);
       P p=a+dir*s+edge*offset;
       if(fan&&offset>0.)p+=fanShift(fan,distance+s,offset/half);
       if(onSquare){
        double y=a.Y+dir.Y*s;
        double lateral=offset+half;
        if(offset>=half-.001)lateral+=approach(y);
        p=P(squareX(a+dir*s,lateral),y);
       }
       double z=terrain(p);
       if(crest)z=levels.roofAt(crest,xy(p),z).level;
       if(capJoint)z=FMath::Lerp(capJoint->z+.137-rise,z,FMath::SmoothStep(0.,11.,s));
       if(deck||abutment)z=deckProfile(z,a,end,ha,hb,s/length,p);
       return pos(p,z+rise+bias);
      };
      auto ribbon=[&](int m,double l,double r,double dz,double extra){
       double x=from-extra,y=to+extra;
       b.face(m,pt(x,l,dz),pt(y,l,dz),pt(y,r,dz),pt(x,r,dz),P((distance+x)/4,l/4),P((distance+y)/4,r/4));};
      const bool localPiers=namsanActive&&key==FIntPoint(-9,3)&&i==22;
      if(!q&&pickup)arrivalDetail(t,b,dir,length,pt);
      if(!q&&jeonnong&&j==2)upperDetail(t,b,dir,length,pt);
      if(localPiers)parkingPiers(b,t,dir,distance,from,to,pt);
      if(fan)forkDetails(b,fan,distance,from,to,half,pt);
      if(olympic||approachArm||slip||upSopa){
       const double priorLength=viaToegye&&key.X!=0?toegyeStart():0.;
       rampDetail(t,b,approachArm,slip?slip->way:0ULL,olympic,upSopa,key,distance+priorLength,from,to,half,pt);
      }
      if(priorityPart){
       const double begin=FMath::Max(from,zone->lo-distance);
       const double finish=FMath::Min(to,zone->hi-distance);
       if(finish>begin){
        priorityBand(*zone,b,pt,distance,begin,finish,half,edgePaint);
        t.paving.FindOrAdd(i)+=finish-begin;
       }
      }
      if(access&&(access->way==910812595ULL||access->way==910812596ULL)){
       // Thin parallel yellow lines on the two lanes flanking the wall.
       for(double sign:{-1.,1.})ribbon(Gold,sign*(half-.193)-.048,sign*(half-.193)+.048,.014,.003);
      }
      if(crest){
       // The bank is built on each side of the upper way. Where it
       // crosses the vault, finish it on the slab rather than extending
       // any terrain faces through the traffic space beneath it.
       for(double sign:{-1.,1.}){
        double brim=half+(woodPath?.208:.0);
        auto fill=[&](double s,double u,bool bottom){
         V corner=pt(s,sign*(brim+u),0.);
         P plan(corner.X,corner.Y);
         auto cap=levels.roofAt(crest,xy(plan),terrain(plan));
         double height=bottom?cap.base:cap.level+(woodPath?-.058:rise-.068);
         return pos(plan,height);
        };
        V front=fill(from,0.,false),back=fill(to,0.,false);
        V low=fill(from,0.,true),high=fill(to,0.,true);
        // Avoid any extra surfaces on the unchanged part of a long path.
        if(front.Z-low.Z<.24&&back.Z-high.Z<.24)continue;
        const double spread=foot?FMath::Clamp(FMath::Max(front.Z-low.Z,back.Z-high.Z)*.54,.22,2.55):0.;
        int slot=foot?GroundField:Cement;
        auto edgeUv=[&](V v){return foot?(P(v.X,v.Y)-t.origin+P(12.,12.))/1024.:P((distance+from)*.25,0.);};
        V toeA=fill(from,spread,true),toeB=fill(to,spread,true);
        if(sign<0.){Swap(front,back);Swap(toeA,toeB);}
        b.face(slot,front,back,toeB,toeA,edgeUv(front),
               foot?edgeUv(toeB):P((distance+to)*.25,1.),false,true);
       }
      }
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
      bool flatDivider=major&&oneway&&!deck&&!foot&&footways.vehicleArea(a+dir*((from+to)*.5)-side*(half+.25)-t.origin);
      // The original trim file could not see the missing connectors.
      // Open only the edge that intersects an actual at-grade ramp. The
      // opposite sidewalk and measured stop or crossing paint stay intact.
      bool mouth[2]={false,false};
      if(collegeThroat){
       const P offset=a+dir*((from+to)*.5)+side*half-collegeOrigin();
       const P axis=collegeAxis();
       const double along=offset|axis,across=offset|P(-axis.Y,axis.X);
       if(along> -14.&&along< -10.2&&across> -7.4&&across<8.6)mouth[1]=true;
      }
      if(nearRamp){
       for(int right=0;right<2;right++){
        double off=(right?1.:-1.)*(half+.06);
        for(double along:{from,(from+to)*.5,to}){
         P p=a+dir*along+side*off;
         if(network.atJoin(xy(p),terrain(p),.30)){mouth[right]=true;break;}
        }
       }
      }
      // Draw the measured enclosure roadway once, with its supporting structure.
      if(insideScreen||(campus&&j<=3))continue;
      if(salesPath){
       // Return to the original receiving facets under the registered
       // zebra on Uicheon-ro. Preserve its full width and all 84 corners.
       if(stalls&&j==8&&to>length-10.){
        for(double l:{-half,0.}){
         const double x=from-.043,y=to+.043,r=l+half;
         applyLane(b,pt(x,l,0),pt(y,l,0),pt(y,r,0),pt(x,r,0),distance+x,distance+y,l,r,
                   P(0.,0.),design,width,1,true,false,false);
        }
       }else marketPaving(b,stalls,distance,from,to,half,pt);
       if(barrierReview)recordSlab(key,i,j,false,from,to,pt(from,-half,0.),pt(to,-half,0.),pt(to,half,0.),pt(from,half,0.));
       continue;
      }
      int bands=pocket?4:onSquare?lanes:FMath::Max(1,FMath::CeilToInt(width/4.));
      for(int band=0;band<bands;band++){
       double l=-half+width*band/bands,r=-half+width*(band+1)/bands;
       if(hillLane){
        // The narrow upper lane has yellow curb lines and no centre stripe.
        ribbon(Road,l,r,0.,.013);
        if(!(j==8&&to>length-2.)&&j!=9&&!(j==10&&from<1.21))ribbon(Gold,l+.19,l+.305,.019,.011);
        ribbon(Gold,r-.305,r-.19,.019,.011);
        continue;
       }
       if(yardWalk){
       // Bicolour paving runs beside the acoustic screen. Fitted path
       // widths and ground contacts still use the registered tile faces.
       const double wide=i==217&&j<=11?.842:.235;
       double z=trailColor?-.022:-.05;
       b.ink(0xa09c93);
       ribbon(CivicStone,l,r,z+.012,.037);
       b.ink(0xa1614d);
       ribbon(Heritage,l+.098,l+wide,z+.026,.027);
       ribbon(Concrete,l,l+.096,z+.031,.026);
       ribbon(Concrete,r-.094,r,z+.031,.026);
       b.color=FColor::White;
      }else if(foot&&trailColor&&!deck){
        b.ink(trailColor);
        // Only the atlas' masonry and hard paving codes take joints.
        // Keep asphalt, sand, earth, timber and turf continuous.
        const bool masonry=trailColor==0xb5a698||trailColor==0x958e85||trailColor==0x8c877e||
                           trailColor==0xb6b2a7||trailColor==0x999895;
        b.face(masonry?CivicStone:Heritage,pt(from-.04,l,-.022),pt(to+.04,l,-.022),pt(to+.04,r,-.022),pt(from-.04,r,-.022),P(0,0),P(1,1),false,true);
        if(trailColor==0xb5a698&&band==0&&r-l>.62){
         b.ink(0x8e8478);ribbon(Heritage,l,l+.092,-.016,.02);
         if(bands==1)ribbon(Heritage,r-.092,r,-.016,.02);
        }
        b.color=FColor::White;
       }else if(foot||oldPaint)ribbon(foot?Floor:Road,l,r,foot?-.05:0.,.11);
       else{
        // One-metre survey strips already share their internal vertices.
        // Padding every strip would overprint the registered arrows by
        // nearly ten percent. Keep a small overlap at the outer seam only.
        double x=from-.043,y=to+.043;
        if(!stripPoints.IsEmpty()){if(q>0)x=from-.005;if(q+1<cuts)y=to+.005;}
        if(landing||capJoint||crest||(pocket&&pocket->split)){x=from-(q==0?.012:0.);y=to+(q+1==cuts?.012:0.);}
        if(flare>.01){
         auto edgeAt=[&](double s,double off){
          V point=pt(s,off,0.);
          if(off>=half-.001)point.X+=(southboundSquare?1.:-1.)*approach(point.Y);
          return point;
         };
         applyLane(b,edgeAt(x,l),edgeAt(y,l),edgeAt(y,r),edgeAt(x,r),distance+x,distance+y,l-1.6,r-1.6,run,design,width+3.2,lanes+1,true,true,false);
         if(band==bands-1)applyLane(b,edgeAt(x,half),edgeAt(y,half),pt(y,half,0.),pt(x,half,0.),distance+x,distance+y,half-1.6,half-1.6+flare,run,design,width+3.2,lanes+1,true,true,false);
        }else{
         auto& vertices=b.parts[Boulevard].ProcVertexBuffer;int firstBandVertex=vertices.Num();
         if(pocket&&(!pocket->measured()||pocket->threeLanes((x+y)*.5))){
          // The road material places a yellow divider after the first
          // lane of a 1+2 section. Register its texture boundaries to the
          // surveyed centre line and the incoming white separator.
          double w=pocket->high-pocket->low;
          if(pocket->split){
           double mid=(x+y)*.5;
           w=pocket->across(mid,half)-pocket->across(mid,-half);
          }
          double orientation=double(pocket->orientation);
          auto coord=[&](double f){
           f=orientation*f/half;
           return w*(f<0.?f-0.5:2.*f-0.5)/3.;
          };
          P extent=orientation>0.?run:P(-run.Y,-run.X);
          applyLane(b,pt(x,l,0),pt(y,l,0),pt(y,r,0),pt(x,r,0),
                    orientation*(distance+x),orientation*(distance+y),
                    coord(l),coord(r),extent,design,w,3,false,major,false);
         }else{
          P stripeRun=((mouth[0]&&band==0)||(mouth[1]&&band==bands-1))?P(0,0):run;
          const double w=inset?2.*fitSpan(*inset,(x+y)*.5/length,half).radius:width;
          const double scale=w/width;
          applyLane(b,pt(x,l,0),pt(y,l,0),pt(y,r,0),pt(x,r,0),distance+x,distance+y,l*scale,r*scale,stripeRun,design,w,inset?fittedLaneCount(lanes,w):lanes,lanePaintOneWay,major,deck);
         }
         // The parking strips of a single-file alley are not painted
         // white travel lanes. Keep the wear and the concrete drain.
         if(singleFile)for(int v=firstBandVertex;v<vertices.Num();v++)vertices[v].Color.G|=96;
         // A verified continuous painted surface has no artificial inner curb,
         // or drain. Use the material’s no-drain variant on the innermost band.
         // The mask bit removes the whole stencil, not half of a
         // directional arrow at the first corner of a crossing.
         if((onApproach&&(a+dir*((from+to)*.5)-P(onApproach->cx,onApproach->cy)).Size()<10.5)||
            (upSopa&&distance+from<35.)||viaToegye||schoolRed)
          for(int v=firstBandVertex;v<vertices.Num();v++)vertices[v].Color.B|=128;
         if(pickup||jeonnong||schoolRed)for(int v=firstBandVertex;v<vertices.Num();v++)
          vertices[v].Color.R=pickup?224:schoolRed?193:192;
         if(flatDivider&&band==0)for(int v=firstBandVertex;v<vertices.Num();v++)vertices[v].Color.G=255;
        }
       }
      }
      if(jong&&!pocket&&!oldPaint){
       // The platform-side stripe and cycle track follow the road
       // tangent. Leave gaps at side streets and registered zebras.
       const double midX=a.X+dir.X*((from+to)*.5);
       const bool eastbound=jong==220027347||jong==1533106754;
       FColor priorInk=b.color;
       auto marking=[&](double l,double r,int tone,double height){
        b.ink(tone);
        b.face(Heritage,pt(from,l,height),pt(to,l,height),pt(to,r,height),pt(from,r,height),
               P((distance+from)*.25,l*.25),P((distance+to)*.25,r*.25),false,true);
       };
       if(edgePaint){
        const double divider=-half+width/lanes;
        marking(divider-.084,divider+.084,0x2366bf,.023);
        if(eastbound&&midX>1126.&&midX<1512.){
         marking(half+.245,half+1.66,0xa54942,.042);
         marking(half+.268,half+.332,0xefe6d6,.046);
         marking(half+1.573,half+1.635,0xefe6d6,.046);
        }
       }
       b.color=priorInk;
      }
      if(barrierReview&&!foot)recordSlab(key,i,j,deck,from,to,pt(from,-half,0.),pt(to,-half,0.),pt(to,half,0.),pt(from,half,0.));
      if(abutment){
       // Continue the slab to its landing, without moving the street
       // underneath or closing cross streets with a generic guardrail.
       const double depth=.68;
       for(double sideSign:{-1.,1.}){
        const double h=half*sideSign;
        b.face(Concrete,pt(from,h,0.),pt(to,h,0.),pt(to,h,-depth),pt(from,h,-depth),
               P((distance+from)*.25,0.),P((distance+to)*.25,1.),false,true);
       }
       b.face(Slate,pt(from,half,-depth),pt(to,half,-depth),pt(to,-half,-depth),pt(from,-half,-depth));
      }
      if(deck&&!aisle&&!foot&&(width>=3.39||interchange||slenderEntry)){
       b.face(Slate,pt(from,half,-1.25),pt(to,half,-1.25),pt(to,-half,-1.25),pt(from,-half,-1.25));
       if(major&&int((distance+to)/41.)>int((distance+from)/41.)){
        double along=41.*int((distance+to)/41.)-distance;
        P anchor=a+dir*along;
        t.joints.Add({anchor,dir,half,pt(along,0.,.015).Z});
        FColor previousColor=b.color;
        for(int band=-1;band<=1;band++){
         double k=along+.071*band;
         b.ink(band?0x9d9a91:0x242831);
         b.face(band?MetalTint:Rubber,pt(k-.035,-half,.016),pt(k+.035,-half,.016),pt(k+.035,half,.016),pt(k-.035,half,.016),P(0,0),P(1,1),false,true);
        }
        b.color=previousColor;
        double floorZ=terrain(anchor)-1.,capZ=FMath::Lerp(ha,hb,along/length)+rise-1.16;
        const bool wetPier=t.type(anchor)==2||channelGap(anchor)||channelGap(anchor+dir*14.)||channelGap(anchor-dir*14.);
        if(localPiers&&distance+along<42.){
         // The generic centre post would occupy the left-turn lane.
         // Use both reviewed piers around it, retaining the expansion joint.
        }else if(capZ-floorZ>3.&&!wetPier){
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
      if(!foot&&(width>=(deck?3.39:5.5)||interchange||slenderEntry)){
       for(double sign:{-1.,1.}){
        double e=sign*(half-.24);
        if(oldPaint)ribbon(Paint,e-.057,e+.057,.023,.015);
        if(deck&&!aisle){
         double l=sign*half;
         auto fascia=[&](int mat,double offset,double low,double high){
          double s0=sign>0?to:from,s1=sign>0?from:to;
          b.face(mat,pt(s0,offset,low),pt(s1,offset,low),pt(s1,offset,high),pt(s0,offset,high));
         };
         // At the nose of the Bonghwasan split both inner sides are
         // continuation of the other lane. Preserve the two outside walls.
         if(bonghwa&&sign<0.)continue;
         if(slenderEntry&&!oldPaint&&run.Y>run.X)ribbon(Paint,e-.053,e+.053,.024,.006);
         const bool refuge=onApproach&&edgeOfCrossing(*onApproach,a+dir*(.5*(from+to))+side*l);
         if(refuge)crossingRefuge(t,b,*onApproach,dir,from,to,sign,half,pt);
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
         if(refuge)continue;
         SeoulDeckJoin::solid(interchange,sign,distance,from,to,[&](double partA,double partB){
          SeoulOpenings::remain(gapIndex,sign,partA,partB,[&](double u,double v){
          if(gyoActive&&sign>0.&&!gyoOuterRail(key,i,j,u,v))return;
          if(barrierReview)recordRail(key,i,j,false,sign,u,v,pt(u,l,0.),pt(v,l,0.));
          b.face(Concrete,pt(v,l,-.05),pt(u,l,-.05),pt(u,l,.55),pt(v,l,.55));
          b.face(Concrete,pt(u,l,-.05),pt(v,l,-.05),pt(v,l,.55),pt(u,l,.55));
          if(!interchange&&gapIndex<0&&v==partB){ribbon(Metal,l-.14,l+.14,.55,.015);return;}
          b.face(Metal,pt(u,l-.14,.55),pt(v,l-.14,.55),pt(v,l+.14,.55),pt(u,l+.14,.55));
          // Keep a narrow edge line and an outside parapet on the
          // formerly unsupported one-lane slab. Never paint the join shut.
          if(!major&&width<3.39){
           const double line=sign*(half-.24);
           b.face(Paint,pt(u,line-.056,.024),pt(v,line-.056,.024),pt(v,line+.056,.024),pt(u,line+.056,.024));
          }
         });
         });
        }
       }
       if(!deck&&major&&(oldPaint?(length>17&&from>4.&&to<length-4.):(run.Y>run.X&&distance+from>run.X+.3&&distance+to<run.Y-.3))){
        for(double sign:{-1.,1.}){
         if((flatDivider&&sign<0.)||mouth[sign>0.?1:0])continue;
         if(upSopa&&sign<0.&&distance+to<28.25)continue;
         // A taper or merge may never close off the adjoining lane.
         if(olympic&&sign>0.&&(i==166||j==7||j==8))continue;
         if(namsanActive&&key==FIntPoint(-3,6)&&i==71&&j==12&&sign<0.)continue;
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
     if((major||interchange||slenderEntry)&&!foot&&(length>22||deck||(width>=8.&&int((distance+length)/29.)>int(distance/29.)))){
      int poles=FMath::Max(1,int(length/31.));
      for(int j2=0;j2<poles;j2++){
       if(major){
       double k=(j2+.5)/poles;
       double sign=oneway?1:((j2+j+i)%2?-1:1);
       P post=a+delta*k+side*(deck?half:half+.37)*sign;
       if((jong==220027347||jong==1533106754)&&post.X>1124.&&post.X<1514.)
        post=a+delta*k+side*(half+2.07);
       if(olympic)post=a+delta*k+fittedAxis(k)*(network.centreShift(olympic->id,k)+sign*(half+.37));
       if(pocket)post=a+delta*k+side*pocket->across(k*length,sign*(half+.37));
       if(inset)post=a+delta*k+fittedAxis(k)*fitSpan(*inset,k,half).across(sign*(half+.37),half);
       if(onSquare)post.X=squareX(a+delta*k,width+approach(post.Y)+.54);
       if(gyoActive&&!deck&&key.X==-6&&(key.Y==5||key.Y==6)){
        const P relative=underGyo(post);
        if(relative.X>-19.&&relative.X<39.&&FMath::Abs(relative.Y)<10.9)continue;
       }
       double z=terrain(post);
       if(deck||abutment)z=deckProfile(z,a,end,ha,hb,k,post);
       // The ramp in Yeouido has a shared deck at this split. A
       // procedural lamp on its painted gore was in the through lane.
       bool surveyedLamp=namsanActive&&deck&&
        (post-P(-4119.05,4899.44)).Size()<1.17;
       if(nativeSites&&!deck)if(auto* fixed=lampSites.Find(key))for(P site:*fixed)
        if((post-site).SizeSquared()<81.){surveyedLamp=true;break;}
       // A light estimated from one curb must not stand in a second road
       // at a fork, especially when the two sides use different map tiles.
       if(!surveyedLamp&&!deck)network.around({post.X,post.Y},16.,[&](int id){
        if(surveyedLamp)return;
        const auto& other=network.links[id];
        if(other.flags&(2|SeoulRoads::Network::coveredFlag))return;
        auto startPoint=network.nodes[other.a].p;
        auto heading=network.dir(id);
        auto deltaPoint=SeoulRoads::XY{post.X,post.Y}-startPoint;
        double offset=std::clamp(deltaPoint.dot(heading),0.,other.len);
        if((deltaPoint-heading*offset).length()<other.width*.5+.20&&
           FMath::Abs(network.zAt(id,offset)-z)<2.1)surveyedLamp=true;
       });
       if(namsanActive&&!surveyedLamp&&beneathRail(post))surveyedLamp=true;
       if(samilActive&&!surveyedLamp&&(!deck||j%4==0)){
        int overlap=intrusionAt(post,z);
        if(verifyGrade){
         testedLamp++;
         if(overlap==1)omittedSideLamp++;
         if(overlap==2)omittedLowerLamp++;
        }
        surveyedLamp=overlap!=0||sinnaeEnclosed(post);
       }
       if(!surveyedLamp&&(!deck||j%4==0)&&!(fan&&i==205)){
       if(gyoActive&&deck&&key==FIntPoint(-6,5)&&(i==68||i==70))
        gyoLamp(b,post,dir,-side*sign,z);
       else{
       b.box(Metal,post,z,.146,.146,8.25);
       b.box(Slate,post,z,.28,.28,.81);
       b.box(Concrete,post,z+.66,.295,.295,.102);
       b.beam(Metal,post-side*sign*1.2,side,z+8.09,2.65,.13,.18);
       b.beam(Slate,post-side*sign*2.36,side,z+7.94,1.16,.43,.2);
       b.beam(Light,post-side*sign*2.36,side,z+7.885,1.04,.39,.072);
       }
       if(samilActive&&deck&&z-terrain(post)>2.35){
        FIntPoint low=t.bin(post-P(2.,2.)),high=t.bin(post+P(2.,2.));
        for(int x=low.X;x<=high.X;x++)for(int y=low.Y;y<=high.Y;y++)
         t.elevatedPosts.FindOrAdd(FIntPoint(x,y)).Add(pos(post,z));
       }else t.posts.Add(post);
       t.bulbs.Add(pos(post-side*sign*2.36,z+7.88));
       }
       }
       if(deck&&j2==0){
        for(double rail:{-1.,1.}){
         P at=a+side*half*rail;
         // The upper rail follows the tapered outer edge, like the wall below.
         if(fan&&fan!=124&&rail>0.)continue;
         if(bonghwa&&rail<0.)continue;
         if(hannam&&rail<0.){
          // Alternating warning panels on the inner parapet. Keep them
          // behind the lane line on the existing edge of the deck.
          P inward=side*.011;
          const int pieces=FMath::Max(1,FMath::RoundToInt(length/.41));
          for(int r=0;r<pieces;r++){
           auto panel=[&](int k,double h){
            const double u=(k+.48*h)/pieces;
            return pos(at+delta*u+inward,FMath::Lerp(ha,hb,u)+.13+.4*h);
           };
           int mat=(r&1)?Gold:Rubber;
           V p0=panel(r,0.),p1=panel(r+1,0.),q1=panel(r+1,1.),q0=panel(r,1.);
           b.face(mat,p0,p1,q1,q0);b.face(mat,q0,q1,p1,p0);
          }
         }
         auto drawRail=[&](double partA,double partB){
          SeoulOpenings::remain(gapIndex,rail,partA,partB,[&](double u,double v){
          if(gyoActive&&rail>0.&&!gyoOuterRail(key,i,j,u,v))return;
          if(v-u<.008)return;
          if(barrierReview)recordRail(key,i,j,true,rail,u,v,pos(at+dir*u,FMath::Lerp(ha,hb,u/length)),
                                                        pos(at+dir*v,FMath::Lerp(ha,hb,v/length)));
          for(double h:{.65,.98,1.18}){
           V A=pos(at+dir*u,FMath::Lerp(ha,hb,u/length)+h),B=pos(at+dir*v,FMath::Lerp(ha,hb,v/length)+h),dz(0,0,.075);
           b.face(Metal,A,B,B+dz,A+dz);b.face(Metal,B,A,A+dz,B+dz);
          }
          for(double step2=u;step2<v;step2+=3.)b.box(Metal,at+dir*step2,FMath::Lerp(ha,hb,step2/length)+.51,.105,.105,.75);
         });
         };
         if(onApproach){
          // Sample the identical cut planes as the lower parapet.
          double u=0.;
          for(int q=0;q<cuts;++q){
           if(!edgeOfCrossing(*onApproach,at+dir*(length*(q+.5)/cuts)))continue;
           drawRail(u,length*q/cuts);
           u=length*(q+1)/cuts;
          }
          drawRail(u,length);
         }else SeoulDeckJoin::solid(interchange,rail,distance,0.,length,drawRail);
        }
       }
      }
     }
     distance+=length;
    }
    a=end;ya=yb;
   }
   // Field paint binds to the rendered faces of the original inventoried
   // road, including a ramp where only some mesh spans changed height.
   if(deckPin)b.upperPaint.Add({i,firstRoad,b.parts[Boulevard].ProcVertexBuffer.Num()});
   if(!(flags&2)&&!foot)paintHump(b,t,key,i,firstRoad);
   if(const auto* pairRow=pairStart(key,i)){
    if(foot||deck||oneway||dashRows||!addCentrePaint(key,i,lanes,design.total,t,b,sheet,pairRow)){
     UE_LOG(LogTemp,Error,TEXT("PAIR_MESH_FAIL %d %d %d"),key.X,key.Y,i);co_return false;
    }
   }
   if(!(flags&2)&&!foot)if(auto* inventory=sheet.pieces.Find(i))measuredPaint(t,b,*inventory,firstRoad);
   if(dashRows)showDashes(dashRows,b,t,firstRoad);
  }
  if(sliceExpired())co_await std::suspend_always{};
  if(roadDesign.n!=roadDesign.b.Num())co_return false;
  if(samilActive&&key==FIntPoint(1,1)&&!samilUnderpass(t,b))co_return false;
  fittedStreet(t,b,key);dividerPaint(b,footways);
  if(samilActive&&key==FIntPoint(0,0))markJongno(t,b);
  for(int index=0;index<t.roads.Num();index++){
   const auto& seg=t.roads[index];if(seg.foot||seg.bridge)continue;
   double margin=seg.w+.5;
   FIntPoint lo=t.bin(P(FMath::Min(seg.a.X,seg.b.X)-margin,FMath::Min(seg.a.Y,seg.b.Y)-margin));
   FIntPoint hi=t.bin(P(FMath::Max(seg.a.X,seg.b.X)+margin,FMath::Max(seg.a.Y,seg.b.Y)+margin));
   for(int bx=lo.X;bx<=hi.X;bx++)for(int by=lo.Y;by<=hi.Y;by++)
    t.vehicleBins.FindOrAdd(FIntPoint(bx,by)).Add(index);
  }
  if(!footways.cover.IsEmpty()){
   t.noWaiting.SetNumZeroed(131072);
   for(int k=0;k<footways.cover.Num();k++)if(footways.cover[k].B||footways.cover[k].A)t.noWaiting[k/8]|=1u<<(k%8);
  }
  if(sliceExpired())co_await std::suspend_always{};
  t.spatial();
  // Park tree positions are inferred. The street survey below has priority.
  TArray<FTransform> batches[11],avenue[33];auto& tr=batches[0];
  for(int y=5;y<995;y+=16)for(int x=5;x<995;x+=16){
   uint32 seed=(uint32(x+key.X*1000)*713u+uint32(y+key.Y*1000)*521u+uint32(x*y)*173u)%997;
   if(seed%5==0)continue;
   int sx=x+seed%10,sy=y+(seed/13)%10;
   const uint8* mask=grid.b.GetData()+4*((sy+12)*1024+sx+12);
   if(!mask[2]||mask[3]<84||mask[0]<76)continue;
   P p=t.origin+P(sx,sy);
   if((p-P(-13,68)).GetAbsMax()<285||courtClearing(p)||districtClear(p))continue;
   if(samilActive&&insidePaving(t,p,.47))continue;
   double size=.71+.056*(seed%11);
   if(levels.clipsBore({p.X,p.Y},terrain(p)-.22,2.65*size,11.*size))continue;
   if(siteObstacle(p,.67))continue;
   if(const auto* ids=t.boundsIndex.Find(t.bin(p))){
    bool blocked=false;
    for(int n:*ids)if(t.blocks[n].hit(p,.68)){blocked=true;break;}
    if(blocked)continue;
   }
   if(const auto* ids=t.pathBins.Find(t.bin(p))){
    bool blocked=false;
    for(int n:*ids){
     const auto& q=t.roads[n];P axis=q.b-q.a;
     if((p-q.a-axis*project(p,q.a,axis)).Size()<q.w+.33){blocked=true;break;}
    }
    if(blocked)continue;
   }
   if(verifyGrade)++gradeStats.green;
   const double soil=publicLevel(p)-.133;V localSize(size);
   if(!roomForTree(p,soil,3.58*size,12.55*size,localSize))continue;
   tr.Emplace(FRotator(0,(seed*113)%360,0),pos(p,soil)*100,localSize);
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
   if(samilActive&&insidePaving(t,at,.49))continue;
   double scale=.49+.007*((mix>>7)%128);
   if(levels.clipsBore({at.X,at.Y},terrain(at)+.015,1.3*scale,1.3*scale))continue;
   double tiltX=terrain(at+P(.5,0))-terrain(at-P(.5,0));
   double tiltY=terrain(at+P(0,.5))-terrain(at-P(0,.5));
   auto axis=V(-tiltX,-tiltY,1.).GetSafeNormal();
   auto turn=FQuat::FindBetweenNormals(V::UpVector,axis)*FQuat(V::UpVector,(mix%360)*PI/180.);
   herbs.Emplace(turn,pos(at,publicLevel(at)+.011)*100.,V(scale,scale,scale*.86));
   t.greenCells.Add(uint32(sy*1000+sx));
  }
  if(gyoActive&&key==FIntPoint(-6,5))gyoStructure(b,herbs);
  if(namsanActive&&key==FIntPoint(-3,6))olympicPlanting(herbs);
  if(samilActive&&key==FIntPoint(1,1))greenOverpass(herbs);
  if(sliceExpired())co_await std::suspend_always{};
  double tickTime=responseReview?FPlatformTime::Seconds():0.;
  auto reportLoad=[&](const TCHAR* phase){
   if(!responseReview)return;
   const double now=FPlatformTime::Seconds();
   UE_LOG(LogTemp,Display,TEXT("TILE %.2f %s %d,%d"),1000.*(now-tickTime),phase,key.X,key.Y);
   tickTime=now;
  };
  int nt=file.i();if(nt<0||nt>50000)co_return false;
  const bool forest=nt>0||tr.Num();
  if(forest){

   const auto* treeRules=treeCuts.Find(key);
   for(int j=0;j<nt;j++){
    P p=file.point();int species=int(file.f());if(species<0||species>10)co_return false;
    if(siteObstacle(p,.165))continue;
    double size=.68+.07*(j%5);if(species==7)size=.43;else if(species==3)size*=1.07;else if(species==1)size*=.91;
    if(levels.clipsBore({p.X,p.Y},terrain(p),3.*size,13.*size)){++treesUnsafe;continue;}
    // Surveyed medians can fall inside a continuous generated carriageway.
    P offset=p-t.origin;
    int tx=FMath::FloorToInt(offset.X)+12,ty=FMath::FloorToInt(offset.Y)+12;
    double treeMargin=-1.;
    if(tx>=1&&ty>=1&&tx<1023&&ty<1023){
     auto* road=grid.b.GetData()+4*(ty*1024+tx)+3;
     bool hidden=!(road[0]|road[-4]|road[4]|road[-4096]|road[4096]);
     if(!nativeSites&&hidden)continue;
     if(nativeSites){
      bool borderPoint=offset.X<18||offset.X>982||offset.Y<18||offset.Y>982;
      if(hidden&&(borderPoint||t.type(p)==2||!pulseClear(t,p,.74)))continue;
      if(!hidden&&!pulseClear(t,p,.09)){++treesUnsafe;continue;}
      if(hidden)++treesReturned;
      treeMargin=hidden?.74:.09;
     }
    }
    double soil=publicLevel(p);
    if(verifyGrade&&FMath::Abs(soil-terrain(p))>.02)++gradeStats.corrected;
    auto scaleTree=pulseSize(p,species,size,false);
    double headingTree=(j*113)%360;
    // A source pin at the Itaewon split falls outside the two correct
    // branches but inside the original straight chord. The source stays
    // at its original coordinate. Only the clearance decision changed.
    if(verifyGrade&&namsanActive&&key==FIntPoint(0,4)&&j==1){
     if(species!=0||(p-P(857.60,4234.10)).GetAbsMax()>.012)co_return false;
     ++gradeStats.recovered;
    }
    // Mirror the old building clearance test. Count a recovered tree
    // only when its original position was actually inside that obstacle.
    if(verifyGrade&&treeMargin>0.)for(const auto& site:formerBases)if(site.hit(p,.38)){
     ++gradeStats.recovered;
     UE_LOG(LogTemp,Display,TEXT("AVENUE_REFIT tile=%d,%d pin=%d species=%d xy=%.3f,%.3f"),key.X,key.Y,j,species,p.X,p.Y);
     break;
    }
    if(verifyGrade&&treeMargin>0.)for(const auto& former:formerEdges){
     const double away=(p-former.a-former.delta*project(p,former.a,former.delta)).Size();
     if(away>=former.oldHalf+treeMargin)continue;
     if(away<former.newHalf+treeMargin-.001)co_return false;
     UE_LOG(LogTemp,Display,TEXT("AVENUE_RECOVER tile=%d,%d pin=%d way=%llu species=%d xy=%.3f,%.3f clear=%.3f old=%.3f"),
      key.X,key.Y,j,(unsigned long long)former.way,species,p.X,p.Y,away-former.newHalf,away-former.oldHalf);
     ++gradeStats.recovered;
     break;
    }
    if(verifyGrade&&namsanActive&&!elevatedSource(key,j,p,species,soil))co_return false;
    if(verifyGrade)sampledTrunks.Append({float(p.X),float(p.Y),float(soil),float(headingTree),float(scaleTree.X),
     float(scaleTree.Z),float(species),float(j),float(key.X),float(key.Y)});
    int cut=0;
    if(treeRules)if(const auto* trim=treeRules->Find(j)){
     if(!applyAvenue(*trim,key,j,species,p,scaleTree,cut,headingTree))co_return false;
     if(scaleTree.X==0.)continue;
    }
    if(namsanActive){
     const V bounds=owner->CrownMeshes[species+2]->GetBounds().BoxExtent*.01;
     const double r=FMath::Sqrt(bounds.X*bounds.X+bounds.Y*bounds.Y)*scaleTree.X;
     const V unpruned=scaleTree;
     if(!roomForTree(p,soil,r,2.08*bounds.Z*scaleTree.Z,scaleTree)){
      if(verifyGrade)++gradeStats.obstructed;
      continue;
     }
     if(verifyGrade&&(unpruned-scaleTree).SizeSquared()>1.e-10)++gradeStats.pruned;
    }
    t.boughs.Add(Tile::Bough{p,species,size,scaleTree.X});t.posts.Add(p);
    auto& batch=cut?avenue[(cut-1)*11+species]:batches[species];
    auto& placed=batch.Emplace_GetRef(FRotator(0,headingTree,0),pos(p,soil)*100,scaleTree);
    if(verifyGrade){
     auto pose=placed.GetTranslation()*.01,sz=placed.GetScale3D();
     sampledPlacement.Append({float(pose.X),float(pose.Y),float(pose.Z),float(headingTree),float(sz.X),
      float(sz.Z),float(species),float(j),float(key.X),float(key.Y),float(cut)});
    }
   }
   t.streetTrees=t.boughs.Num();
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
  }
  reportLoad(TEXT("trees"));
  TArray<ZebraGroup> crossingGroups;
  TUniquePtr<Builder> decals;
  if(namsanActive)decals=MakeUnique<Builder>(b.base);
  Builder& crossingPaint=decals?*decals:b;
  auto deposit=[&](int pin,P anchor,int material,bool snapped,auto&& render){
   const int begin=crossingPaint.parts[material].ProcVertexBuffer.Num();
   render();
   const int count=crossingPaint.parts[material].ProcVertexBuffer.Num()-begin;
   if(decals&&count>0)crossingGroups.Add({pin,material,begin,count,anchor,snapped,key,-1});
  };
  int features=file.i();if(features<0||features>20000||footways.highestPin>=features){t.clear();co_return false;}
  if(!applyCrossingMarks(key,layer,features)){t.clear();co_return false;}
  const auto* registeredPins=groundMarks.Find(key);
  if(seatPins()){
   for(const auto& row:SeoulSeats::surveys)if(key==FIntPoint(row.x,row.y)){
    if(row.pin>=features||layer.marks.Contains(row.pin)){t.clear();co_return false;}
    layer.marks.Add(row.pin,DistrictTile::Mark{P(row.x1,row.y1),P(row.ux,row.uy),row.length,row.width});
   }
   for(const auto& row:SeoulSeats::approaches)if(key==FIntPoint(row.x,row.y)){
    auto* foundMark=layer.marks.Find(row.pin);
    if(!foundMark||row.pin>=features||(foundMark->p-P(row.east,row.south)).Size()>.013||
       FMath::Abs(foundMark->length-row.span)>.025){t.clear();co_return false;}
    foundMark->p=P(row.cx,row.cy);foundMark->u=P(row.ux,row.uy);foundMark->length=row.length;
   }
   // Keep the source tile and pin for all pedestrian logic. Only the
   // renderer moves the paint pass to the tile carrying the asphalt.
   for(const auto& row:SeoulSeats::boundaries)if(key==FIntPoint(row.toX,row.toY)){
    DistrictTile::Mark transferred{P(row.east,row.south),P(row.ux,row.uy),row.length,row.width};
    deposit(row.pin,transferred.p,Paint,false,[&]{districtPaint(crossingPaint,transferred,Paint);});
    crossingGroups.Last().source=FIntPoint(row.x,row.y);
   }
  }
  for(int j=0;j<features;j++){
   P p=file.point();int type=int(file.f());
   if(!currentPin(registeredPins,j,p,type)){t.clear();co_return false;}
   if(namsanActive&&type<=2){
    if(seatPins())for(const auto& r:SeoulSeats::surveys)if(j==r.pin&&key==FIntPoint(r.x,r.y)){
     if(type!=r.signal+1||(p-P(r.rawX,r.rawY)).Size()>.004){t.clear();co_return false;}
    }
    if(key==FIntPoint(-9,7)&&j==45&&(type!=1||(p-P(-8974.61,7501.01)).Size()>.015))co_return false;
    if(key==FIntPoint(-4,-1)&&j==52&&(type!=1||(p-P(-3534.87,-948.08)).Size()>.015))co_return false;
   }
   double z=terrain(p);
   if(type<=2)if(const auto* mark=layer.marks.Find(j)){
    // A zero-length entry explicitly withholds the nearest-lane guess.
    if(mark->length>0.){
     const auto* elevated=seatPins()?upperMark(key,j):nullptr;
     const bool school=yellowCrossing(registeredPins,j)||(elevated&&elevated->yellow)||
      (seatPins()&&yellowBuk(mark->p,j,key));
     if(seatPins())if(const auto* other=otherAsphalt(key,j)){
      if(school||(mark->p-P(other->east,other->south)).Size()>.013||
         (mark->u-P(other->ux,other->uy)).Size()>.003||
         FMath::Abs(mark->length-other->length)>.017||FMath::Abs(mark->width-other->width)>.017){
       UE_LOG(LogTemp,Error,TEXT("PAINT_BORDER_MISMATCH %d,%d slot=%d"),key.X,key.Y,j);
       t.clear();co_return false;
      }
      t.cityMarks.Add(Tile::SeenMark{j,mark->p,mark->u,mark->length,mark->width,false});
      continue;
     }
     if(samilActive&&key==FIntPoint(-5,-2)&&j==18){
      if(school||FMath::Abs(mark->length-3.90049)>.018||FMath::Abs(mark->width-4.41825)>.02)co_return false;
      deposit(j,mark->p,Paint,false,[&]{campusMark(crossingPaint);});
      const P cross=campusCrossing(.5,1.)-campusCrossing(.5,0.);
      t.cityMarks.Add(Tile::SeenMark{j,campusCrossing(.5,.5),cross.GetSafeNormal(),cross.Size(),mark->width,false});
      continue;
     }
     if(namsanActive&&key==FIntPoint(-12,0)&&j==2){
      if(type!=2||school)co_return false;
      deposit(j,mark->p,Paint,false,[&]{gayangZebra(crossingPaint,*mark);});
     }else deposit(j,mark->p,school?Gold:Paint,false,[&]{
      districtPaint(crossingPaint,*mark,school?Gold:Paint);
     });
     if(elevated)crossingGroups.Last().road=elevated->road;
     t.cityMarks.Add(Tile::SeenMark{j,mark->p,mark->u,mark->length,mark->width,school});
    }
    continue;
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
    deposit(j,mid,Paint,true,[&]{
     for(double x=-w+.45;x<w-.5;x+=.87){
     auto q=[&](double a,double c){P pt=mid+v*c+u*a;return pos(pt,terrain(pt)+.19);};
      crossingPaint.face(Paint,q(-1.56,x),q(1.56,x),q(1.56,x+.43),q(-1.56,x+.43));
     }
    });
   }
   // Controlled approaches are rendered by signals() with live phase state.
  }
  if(network.separatedDecks)overheadShelters(b,t,key);
  installPlates(t,b,sheet);
  if(file.n!=file.b.Num()||!kerbTile(t,key,b)||!readAlleys(t,key)||!readShops(t,key)||!roadNames(t,b,key)||!boards(b,key)){t.clear();co_return false;}
  reportLoad(TEXT("fixture"));
  if(sliceExpired()){co_await std::suspend_always{};tickTime=responseReview?FPlatformTime::Seconds():0.;}
  measuredFurniture(t,key,b);placeHardware(t,b);
  districtFronts(t,layer,b);districtGround(t,layer,b);
  reportLoad(TEXT("fronts"));
  if(sliceExpired()){co_await std::suspend_always{};tickTime=responseReview?FPlatformTime::Seconds():0.;}
  makeTreeBeds(t,footways);
  placeGround(key,b);
  if(layer.data.n!=layer.data.b.Num()){t.clear();co_return false;}
  curbSites(t,b);
  if(connectionSurvey&&FParse::Param(FCommandLine::Get(),TEXT("InspectBores")))inspectBores(b,key);
  if(changes)connectionMeshes(*changes,t,b,grid);
  t.indexBridges();
  if(pilotAudit||pilotFleet){
   // Geometry and placed fixtures are identical. Release graphics on a headless survey.
   t.clear();for(auto& comp:t.planted)comp=nullptr;
   tiles.Add(key,MoveTemp(t));co_return true;
  }
  reportLoad(TEXT("structures"));
  if(sliceExpired()){co_await std::suspend_always{};tickTime=responseReview?FPlatformTime::Seconds():0.;}
  // Texture uploads and proxy registration each can wait for the render thread.
  // Keep the transient material rooted until the mesh owns it, even across GC.
  TStrongObjectPtr<UMaterialInstanceDynamic> surfaceOwner(surfaceMaterial(grid.b.GetData(),1024));
  auto* material=surfaceOwner.Get();
  if(!material)co_return false;
  reportLoad(TEXT("coverage"));
  if(sliceExpired()){co_await std::suspend_always{};tickTime=responseReview?FPlatformTime::Seconds():0.;}
  if(!footways.attach(material))co_return false;
  reportLoad(TEXT("sidewalks"));
  if(sliceExpired()){co_await std::suspend_always{};tickTime=responseReview?FPlatformTime::Seconds():0.;}
  // No more suspension points after the first component is published.
  if(herbs.Num()){
   auto* comp=NewObject<UInstancedStaticMeshComponent>(owner);
   comp->SetStaticMesh(owner->CrownMeshes[15]);comp->SetMaterialByName(TEXT("M_Annual"),sprays[2][1]);
   comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);comp->SetCanEverAffectNavigation(false);
   comp->SetCullDistances(6100,8300);comp->SetCastShadow(true);
   comp->InstancingRandomSeed=1+(key.X+24)*1257+(key.Y+24)*17+13;
   comp->AddInstances(herbs,false,false,false);comp->RegisterComponent();t.planted[11]=comp;
  }
  if(forest)streetForest(t,key,batches,avenue);
  if(decals&&(!fitSchoolPaint(key,layer,*decals,crossingGroups)||
      !finishStripes(t,b,*decals,key,crossingGroups))){t.clear();co_return false;}
  railway(b,key,true);
  reportLoad(TEXT("paint"));
  if(gyoReview)gyoPavement(b,key);
  t.mesh=b.finish(owner,true,material,true);
  reportLoad(TEXT("mesh"));
  transferLight(t,key,material);
  reportLoad(TEXT("light"));
  t.mesh->RegisterComponent();
  reportLoad(TEXT("register"));
  // A teleport can overtake a pending skyline replacement. Retire it
  // even if the outer batch for this camera cell has already settled.
  if(auto* skyline=outer.Find(key)){
   (*skyline)->ClearAllMeshSections();(*skyline)->DestroyComponent();outer.Remove(key);
  }
  tiles.Add(key,MoveTemp(t));co_return true;
 }
 // A 480 m look-ahead keeps both sides of a tile seam resident before crossing.
 bool stream(P p,bool full=false){
  FIntPoint mid=cell(p);TSet<FIntPoint> need;
  const bool spread=!full&&!checking&&!aerial&&!pilotFleet&&!pilotAudit;
  // Prefer the next cell along the actual velocity (including reverse)
  // to the diagonal tile across the junction. Never drop the current cell.
  const P prediction=p+P(cos(car.heading),sin(car.heading))*FMath::Clamp(car.speed*5.,-50.,100.);
  auto cellDistance=[&](FIntPoint k){
   const P q=prediction-P((k.X+.5)*K,(k.Y+.5)*K);
   return FMath::Square(FMath::Max(0.,FMath::Abs(q.X)-500.))+
          FMath::Square(FMath::Max(0.,FMath::Abs(q.Y)-500.));
  };
  for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
   FIntPoint k=mid+FIntPoint(i,j);
   double dx=FMath::Max(0.,FMath::Abs(p.X-(k.X+.5)*K)-500.);
   double dy=FMath::Max(0.,FMath::Abs(p.Y-(k.Y+.5)*K)-500.);
   const double reach=aerial?990.:480.;
   // Keep a small overlap for U-turns and for driving parallel to a seam.
   const double extra=!full&&!aerial&&tiles.Contains(k)?65.:0.;
   if(available.Contains(k)&&(FMath::Max(dx,dy)<reach+extra||
       (spread&&cellDistance(k)<reach*reach)))need.Add(k);
  }
  for(auto it=tiles.CreateIterator();it;++it)if(!need.Contains(it.Key())){it.Value().clear();it.RemoveCurrent();}
  if(!build(mid)){UE_LOG(LogTemp,Error,TEXT("CITY_TILE_BAD %d %d"),mid.X,mid.Y);return false;}
  if(pendingStreet.handle&&!need.Contains(pendingKey))pendingStreet.cancel();
  // Refresh only during normal driving. A teleport, audit or imminent
  // crossing must have collision data ready before any motion can use it.
  if(spread){
   FIntPoint next=pendingKey;
   double nearest=1.e20;
   for(auto k:need)if(!tiles.Contains(k)){
    double d=cellDistance(k);
    if(d<nearest){nearest=d;next=k;}
   }
   // Finish a started tile unless another edge is within three seconds
   // at top speed. Cancelling every time the steering changes starves seams.
   if(pendingStreet.handle&&(nearest>72.*72.||cellDistance(pendingKey)<86.*86.))next=pendingKey;
   if(nearest<1.e20&&!build(next,true))return false;
  }else for(auto k:need)if(!tiles.Contains(k)){
   if(!build(k,false)){UE_LOG(LogTemp,Error,TEXT("CITY_TILE_BAD %d %d"),k.X,k.Y);return false;}
  }
  auto inRange=[&](FIntPoint k,int radius){return FMath::Abs(k.X-mid.X)<=radius&&FMath::Abs(k.Y-mid.Y)<=radius;};
  for(auto it=far.CreateIterator();it;++it)if(tiles.Contains(it.Key())||!inRange(it.Key(),4)){
   it.Value()->ClearAllMeshSections();it.Value()->DestroyComponent();it.RemoveCurrent();
  }
  for(auto it=stands.CreateIterator();it;++it)if(!inRange(it.Key(),2)){it.Value().clear();it.RemoveCurrent();}
  // At a diagonal boundary up to 17 middle-distance tiles and 37
  // skyline cells can change at once. Build the nearest missing stand or
  // shell first. Retain the old skyline until its replacement is ready.
  bool missing=false;FIntPoint nearest=mid;double best=1.e20;
  for(int j=-4;j<=4;j++)for(int i=-4;i<=4;i++){
   auto k=mid+FIntPoint(i,j);
   if(!available.Contains(k))continue;
   bool treesNeeded=inRange(k,2)&&!stands.Contains(k);
   bool district=!tiles.Contains(k)&&!far.Contains(k);
   if(!treesNeeded&&!district)continue;
   if(!spread){if(!middleDistance(k,treesNeeded,district))return false;continue;}
   double d=cellDistance(k);
   if(d<best){nearest=k;best=d;missing=true;}
  }
  if(missing){
   if(!middleDistance(nearest,inRange(nearest,2)&&!stands.Contains(nearest),
        !tiles.Contains(nearest)&&!far.Contains(nearest)))return false;
   if(auto* background=outer.Find(nearest)){
    (*background)->ClearAllMeshSections();(*background)->DestroyComponent();outer.Remove(nearest);
   }
  }
  if(lastOuter!=mid)outerRing(mid,spread?3:0);
  railGeometry(p);
  if(checking&&full){
   int total=0;for(auto& entry:stands)for(auto* c:entry.Value.trees)if(c)total+=c->GetInstanceCount();
   UE_LOG(LogTemp,Display,TEXT("LANDSCAPE_READY near %d far %d stands %d crowns %d"),tiles.Num(),far.Num(),stands.Num(),total);
  }
  return true;
 }
 bool within(P p)const{
  bool in=false;
  if(const auto* row=borderRows.Find(FMath::FloorToInt(p.Y/32.)))for(int i:*row){
   P a=border[i?i-1:border.Num()-1],b=border[i];
   if((a.Y>p.Y)!=(b.Y>p.Y)&&p.X<a.X+(p.Y-a.Y)*(b.X-a.X)/(b.Y-a.Y))in=!in;
  }
  return in||boundaryRoad(p);
 }
 static bool inside(P p,const TArray<P>& polygon){
  bool in=false;for(int i=0,j=polygon.Num()-1;i<polygon.Num();j=i++){
   P a=polygon[j],b=polygon[i];if((a.Y>p.Y)!=(b.Y>p.Y)&&p.X<a.X+(p.Y-a.Y)*(b.X-a.X)/(b.Y-a.Y))in=!in;
  }return in;
 }
 #include "MetroTerrace.inl"
 // Compare nearby lane axes at a fork. Distance from the centre of a wide
 // road alone favours its exit even while the wheels are on a through lane.
 static double wheelLane(const Segment& road,P p,P heading){
  P axis=(road.b-road.a).GetSafeNormal();
  double d=cross(axis,p-road.a);
  int n=road.one?FMath::Max(1,road.count):FMath::Max(1,road.count/2);
  double width=FMath::Max(.05,road.w*(road.one?2.:1.)/n);
  double x=road.one?d+road.w:FMath::Abs(d);
  int cellIndex=FMath::Clamp(FMath::FloorToInt(x/width),0,n-1);
  double miss=FMath::Abs(x-(cellIndex+.5)*width);
  return FMath::Min(miss,2.3)*.74+11.*(1.-FMath::Abs(axis|heading));
 }
 // Bring a bridge flush with the crossfall at its surveyed plan-view
 // endpoint. A lane several metres from the centre can have a different
 // ground height. A turning driver reaches the approach past its first
 // vertex. Use the same transition for wheels, pavement and traffic.
 double deckProfile(double landZ,P a,P b,double za,double zb,double fraction,P sample)const{
  const double u=FMath::Clamp(fraction,0.,1.);
  const double length=(b-a).Size(),run=FMath::Min(23.,length*.96);
  // Long approaches to grade-separated roads in Seocho and Gangnam extend
  // hundreds of metres. Transition to the original terrain over the first
  // 115 m at the elevated end. Follow the hills beyond that landing.
  if(length>245.&&SeoulRoads::longLanding(xy(a),xy(b))){
   double aLift=FMath::Max(0.,za-terrain(a)),bLift=FMath::Max(0.,zb-terrain(b));
   return SeoulRoads::expressHeight(landZ,aLift,bLift,length*u,length);
  }
  if((network.separatedDecks&&SeoulRoads::Terminal::rampFoot(xy(a),xy(b)))||
     (gyoActive&&SeoulGyo::landing(a.X,a.Y,b.X,b.Y)))return FMath::Lerp(za,zb,u);
  const double rise=FMath::Max(0.,FMath::Lerp(za,zb,u)-landZ);
  if(rise<=0.&&!namsanActive)return landZ;
  if(run<.05)return landZ+rise;
  auto blend=[&](double distance){
   return FMath::SmoothStep(0.,run,distance);
  };
  double scale=1.;
  if(length*u<run&&FMath::Abs(za-terrain(a))<.035)scale*=blend(length*u);
  if(length*(1.-u)<run&&FMath::Abs(zb-terrain(b))<.035)scale*=blend(length*(1.-u));
  double profile=landZ+rise*scale;
  if(namsanActive)profile=FMath::Max(landZ,spanGround.join(xy(a),xy(b),za,zb,xy(sample),profile));
  return mokdongFork(sample,a,b,profile);
 }
 double surface(P p,bool& deck,bool snap=false)const{
  if(!snap&&car.walking&&seoripulActive&&nearSeori(p)){
   const auto path=seoriLayer(p,lastZ);
   if(gallery(path,0.)){
    deck=true;return path.level+.137+.21*SeoulSeoripul::approachFraction(path,{p.X,p.Y});
   }
  }
  double bridgeZ=0.;
  if(!snap&&car.walking&&seatPins()&&onRefuge(p,lastZ,bridgeZ)){deck=true;return bridgeZ;}
  if(!snap&&car.walking&&waterSupport(p,lastZ,0.,bridgeZ)){deck=true;return bridgeZ;}
  if(!snap&&car.walking&&upperWalk(p,lastZ,0.,bridgeZ)){deck=true;return bridgeZ;}
  if(!snap&&isuSupport(p,lastZ,0.,bridgeZ,true)){deck=true;return bridgeZ;}
  if(!snap)if(auto grade=layerAt(p,lastZ);grade.road){deck=true;return grade.level+.137;}
  const double landZ=terrain(p);double h=landZ;deck=false;
  double best=1.e8;
  for(auto& item:tiles){
   auto& t=item.Value;if((t.origin+P(500,500)-p).GetAbsMax()>531)continue;
   if(const auto* bridgeIds=t.bridgeBins.Find(t.bin(p)))for(int id:*bridgeIds){
    const auto& s=t.roads[id];
    P a=s.b-s.a;
    double raw=((p-s.a)|a)/FMath::Max(1.e-8,a.SizeSquared());
    double u=FMath::Clamp(raw,0.,1.);
    double endGap=FMath::Abs(raw-u)*a.Size(),dist=(s.a+u*a-p).Size();
    if(dist>s.w+.3&&(t.forkArms.IsEmpty()||!forkSupport(p,s,t.forkArms.FindRef(id))))continue;
    double height=deckProfile(landZ,s.a,s.b,s.za,s.zb,u,p);
    // Both values must use wheel height. A crossing deck cannot catch a surface
    // vehicle just because the terrain passes close underneath its footprint.
    double wheelGap=FMath::Abs(height+.137-lastZ);
    if(!snap&&wheelGap>.48)continue;
    // End caps from the previous span must yield to the next graded surface.
    // Otherwise the vehicle follows a flat cap until it falls off the bridge.
    // At a fork the ramp and the through deck can share pavement for many metres.
    // Compare heading and relative lateral position before a vehicle commits to a grade.
    double score=dist/FMath::Max(s.w,1.)+endGap*2.+(snap?0.:wheelGap*.82);
    if(!snap&&!car.walking&&(p-here()).SizeSquared()<.36)
     score=score-.76*dist/FMath::Max(s.w,1.)+wheelLane(s,p,P(cos(car.heading),sin(car.heading)));
    if(score<best){best=score;deck=true;h=height;}
   }
  }
  if(deck&&!snap&&!car.walking&&(p-here()).SizeSquared()<.36&&FMath::Abs(landZ+.137-lastZ)<.31){
   // Do not let an elevated exit pull the driver off an aligned surface street.
   P heading(cos(car.heading),sin(car.heading));
   for(const auto& item:tiles){
    const auto& t=item.Value;
    if(const auto* ids=t.vehicleBins.Find(t.bin(p)))for(int id:*ids){
     const auto& road=t.roads[id];if(road.grade||road.w<1.56)continue;
     P delta=road.b-road.a;
     double fraction=project(p,road.a,delta);
     if(fraction<=0.||fraction>=1.)continue;
     double dist=(p-road.a-delta*fraction).Size();
     if(dist>road.w-.25)continue;
     double rank=.24*dist/road.w+wheelLane(road,p,heading)+.82*FMath::Abs(landZ+.137-lastZ);
     if(rank+.04<best){deck=false;h=landZ;break;}
    }
    if(!deck)break;
   }
  }
  double level=h+.137+(deck?0.:raised(p));
  if(!deck){level=timberHeight(p,level);if(car.walking)courtFloor(p,.24,&level);}
  if(!deck&&network.separatedDecks){
   // Footways and the service lane over Dongbu use separate tile bins.
   // A car already below the roof keeps following the lower alignment.
   double floor=upperPath(p,landZ,!car.walking);
   if(floor>landZ+.001&&RoadLevels::Map::linkedUpper(lastZ,floor+.137,snap))
    level=FMath::Max(level,floor+.137);
  }
  if(car.walking&&!deck)if(const auto* spot=nearCoffee(p)){
   P q=spot->local(p);
   if(q.Y>=0.||FMath::Abs(q.X)<.95)level=coffeeLevel(*spot);
  }
  if(car.walking&&!deck&&namsanActive&&!priorWater&&Techno::contains(p,.24))level=cubeLevel(p);
  if(!deck&&FMath::Abs(level-landZ-.137)<.025)level+=humpContact(p);
  if(!car.walking)return level;
  P step63=local63(p);
  if(FMath::Abs(step63.X)<7.&&step63.Y>=44.&&step63.Y<=49.)
   level=FMath::Max(level,FMath::Lerp(base63+.01,terrain(p)+.117,(step63.Y-44.)/5.));
  return samilFootContact(p,platformFloor(p,level),snap);
 }
 bool free(P p,double r,bool onDeck=false,double contact=-1.e9)const{
  const Tile* tile=tiles.Find(cell(p));if(!tile||(!onDeck&&tile->type(p)==2))return false;
  if(samilActive&&!onDeck&&(shelterHit(p,r)||nearScreen(p,r)||seongsuRailHit(p,r)))return false;
  if((!onDeck&&(trunkHit(p,r)||timberFence(p,r)))||!courtFloor(p,r)||hitsColumn(p,r)||cornerBlocked(p,r)||(!onDeck&&(siteObstacle(p,r)||plazaBlocked(p,r))))return false;
  if(JamsilEntrance::contains(p,r)||(p-P(992.27,2525.45)).Size()<10+r)return false;
  if((p-towerXY()).SizeSquared()<90.*90.){
   P q63=local63(p);
   if((FMath::Abs(q63.X)<22.+r&&FMath::Abs(q63.Y)<30.+r)||(FMath::Abs(q63.X)<12.8+r&&q63.Y>=30.&&q63.Y<44.+r))return false;
  }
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
     if(b.tech&&car.walking&&Techno::contains(p,r))continue;
     if(b.coffee&&car.walking&&b.coffee->permits(p,r))continue;
     // A tyre on a bridge cannot hit a low flat roof below the slab.
     // Don't infer clearance over a pitched roof or roof-mounted equipment.
     if(onDeck&&contact>b.top+1.48&&!b.hip&&!b.plantFitted&&!b.shafts&&
        b.usage==0&&b.top-b.datum<3.3)continue;
     if(b.hit(p,r,onDeck))return false;
    }
  }
  return true;
 }
 #include "MetroCrossing.inl"
 #include "MetroCrosswalkFit.inl"
 #include "MetroTraffic.inl"
 #include "MetroField.inl"
 #include "MetroBus.inl"
 #include "MetroBusLife.inl"
 #include "MetroDuty.inl"
 #include "MetroNavigation.inl"
 #include "MetroShift.inl"
 #include "MetroAvatar.inl"
 #include "MetroRail.inl"
 #include "MetroCampusStation.inl"
 #include "MetroBusMap.inl"
 #include "MetroHangang.inl"
 #include "MetroTransitMap.inl"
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
   if(s.grade||s.foot||s.w<1.45)continue;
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
   if(s.bridge)spawnHeight=deckProfile(spawnHeight,s.a,s.b,s.za,s.zb,project(goal,s.a,d),goal);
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
  parked=goal;parkYaw=angle;personal.motion={};seatRide={};blinker={};tracking=0;
  locate();reset=selected>=0?selected:current>=0?current:12;
  bool deck=false;lastZ=spawnHeight+.137;lastZ=surface(goal,deck);stream(goal,true);readLimit();
  if(auto* pc=Cast<APlayerController>(owner->GetController()))if(pc->PlayerCameraManager)pc->PlayerCameraManager->SetGameCameraCutThisFrame();
  return true;
 }
 SeoulDynamics::ViewMotion seatRide;
 SeoulDynamics::Contact pavement(bool sheltered)const{
  SeoulDynamics::Contact tyre;
  if(dateIndex<0||archive.IsEmpty())return tyre;
  const auto& sample=archive[dateIndex];
  tyre.wet=damp();
  // A covered roadway is sheltered from fresh precipitation. Its
  // approaches can still carry a little tracked-in moisture.
  const bool covered=sheltered;
  if(covered)tyre.wet*=.18;
  if(!covered&&sample.flurries())tyre.snow=.32+.68*sample.strength();
  return tyre;
 }
 const TCHAR* lastDriveBlock=TEXT("none");
 P lastSeamDiagnostic=P(1.e7,1.e7);
 void seamDiagnostic(P p,double h,bool deck){
  if(!measureCosts||summaryOnly||(p-lastSeamDiagnostic).Size()<1.2)return;
  lastSeamDiagnostic=p;
  UE_LOG(LogTemp,Display,TEXT("PILOT_SEAM %.4f %.4f z=%.4f prior=%.4f deck=%d grade=%.4f clear=%d inside=%d"),
   p.X,p.Y,h,lastZ,int(deck),terrain(p),int(roadClear(p,.92,h,deck)),int(within(p)));
  for(const auto& item:tiles){
   const auto& t=item.Value;
   if(const auto* seamParts=t.bridgeBins.Find(t.bin(p)))for(int index:*seamParts){
    const auto& span=t.roads[index];
    P axis=span.b-span.a;
    double f=project(p,span.a,axis);
    double d=(p-span.a-axis*f).Size();
    if(d>span.w+4.)continue;
    double pose=deckProfile(terrain(p),span.a,span.b,span.za,span.zb,f,p)+.137;
    UE_LOG(LogTemp,Display,TEXT("PILOT_RIBBON %.2f %.2f %.2f to %.2f %.2f %.2f half=%.3f d=%.3f f=%.4f contact=%.4f"),
     span.a.X,span.a.Y,span.za,span.b.X,span.b.Y,span.zb,span.w,d,f,pose);
   }
  }
 }
 void drive(double dt,Hongdae::Input keys){
  lastDriveBlock=TEXT("none");
  CityFleet::tune(bayIndex>=0?0:personal.model,car,keys);
  const double startLevel=lastZ;
  const double previousGrade=car.contact.grade;
  car.contact=car.walking||bayIndex>=0?SeoulDynamics::Contact{}:pavement(passage.slot>=0);
  if(!car.walking&&bayIndex<0)car.contact.grade=previousGrade;
  if(!car.walking){
   if((here()-limitSample).SizeSquared()>1.44||FMath::Abs(car.heading-limitAngle)>.19)readLimit();
   keys.drive=SeoulBoulevard::throttle(dt,car.speed,keys.drive,roadLimit,assistLimit,keys.brake);
  }
  if(!car.walking&&car.speed>=0.&&keys.drive>=0.){
   double gap=stopBeforeStripes(here(),P(cos(car.heading),sin(car.heading)),lastZ,car.speed);
   if(gap<car.speed*car.speed/(2.*FMath::Min(9.,car.contact.braking()*.88))+car.speed*FMath::Min(dt,.15)+.38){keys.brake=true;keys.drive=0.;}
  }
  if(keys.brake!=driverBrake){
   driverBrake=keys.brake;
   auto* body=owner->CarBody.Get();
   int slot=body->GetMaterialIndex(FName(TEXT("M_Diode")));
   if(slot>=0)body->SetMaterial(slot,owner->Palette[driverBrake?BrakeLamp:RearDiode].Get());
   if(checking&&!pilotAudit&&driverBrake&&slot>=0)UE_LOG(LogTemp,Display,TEXT("PLAYER_BRAKING illuminated"));
  }
  tripPedal=keys.drive;
  P lastPoint=here();double oldHeading=car.heading,priorSpeed=car.speed;
  auto stopDrive=[&](const TCHAR* why){lastDriveBlock=why;return false;};
  car.Step(dt,keys,[&](double x,double y){
   P p(x,y);bool deck=false;double h=surface(p,deck);
   if(!deck&&car.walking&&approachBlocked(p,.24))return stopDrive(TEXT("kerb"));
   if(!deck&&hitsDock(p,car.walking?.24:.89))return stopDrive(TEXT("dock"));
   if((FMath::Abs(h-busZ)<2.7&&(car.walking?busBlock(p,.25):busCarContact(p,P(cos(car.heading),sin(car.heading)))))||FMath::Abs(h-lastZ)>.85||(!within(p)&&!(car.walking&&deck&&onBoundaryWalk(p,h)))||!roadClear(p,car.walking?.24:.92,h,deck)){
    seamDiagnostic(p,h,deck);
    return stopDrive(TEXT("surface"));
   }
   if(!car.walking&&hitsPerson(p,here(),P(cos(car.heading),sin(car.heading)),h))return stopDrive(TEXT("walker"));
   for(auto& m:traffic)if(m.live&&SeoulFlow::sameSurface(h-.137,m.z)){
    P delta=p-m.point;P f=m.direction();
    if(!car.walking&&delta.SizeSquared()<36.){
     auto u=P(cos(car.heading),sin(car.heading));
     auto body=footprint(m);
     double g=personalSpace(p,u).gap(body);
     if(g<.03&&g<personalSpace(here(),u).gap(body)-1.e-6){
      if(measureCosts&&!FCString::Strcmp(lastDriveBlock,TEXT("none"))){
       UE_LOG(LogTemp,Display,TEXT("PILOT_CLOSE g=%.3f previous=%.3f frame=%.3f speed=%.2f heading=%.3f otherSpeed=%.2f along=%.2f side=%.2f otherU=%.2f,%.2f pedal=%.2f brake=%d otherBrake=%d edge=%d s=%.2f"),
              g,personalSpace(here(),u).gap(body),personalSpace(lastPoint,P(cos(oldHeading),sin(oldHeading))).gap(body),priorSpeed,oldHeading,
              m.speed,(m.point-lastPoint)|u,cross(u,m.point-lastPoint),f.X,f.Y,keys.drive,int(keys.brake),int(m.braking),m.path.at(m.along).id,m.along);
      }
      return stopDrive(TEXT("motor"));
     }
    }
    if(car.walking&&FMath::Abs(delta|f)<2.5&&FMath::Abs(cross(delta,f))<1.22&&(p-m.point).SizeSquared()<(here()-m.point).SizeSquared())return stopDrive(TEXT("motor"));
   }
   auto bounds=CityFleet::chassis[personal.model];
   if(!car.walking){
    P f(cos(car.heading),sin(car.heading));
    double nose=personal.model==2?1.17:1.49;
    if(!deck&&islandOverlap(p,bounds.length,f)&&!islandOverlap(here(),bounds.length,f))return stopDrive(TEXT("island"));
    if(!roadClear(p+f*nose,.85,h,deck)||!roadClear(p-f*nose,.85,h,deck)){
     if(measureCosts&&checks.bumpers<2)for(double d:{-nose,nose}){
      P testP=p+f*d;
      auto stripHit=layerAt(testP,h,1.12,.86);
      UE_LOG(LogTemp,Display,TEXT("PILOT_PROBE d=%.2f p=%.4f,%.4f,%.4f yaw=%.5f deck=%d clear=%d edge=%d rail=%d bridge=%d fork=%d cut=%d strip=%d way=%lld level=%.3f half=%.3f lateral=%.3f why=%s"),
       d,testP.X,testP.Y,h,car.heading,int(deck),int(roadClear(testP,.85,h,deck)),int(edgeHit(testP,.85,h)),int(railwayHit(testP,.85,h)),int(bridgeSolid(testP,.85,h)),int(forkCushion(testP,.85,h)),
       int(levels.aboveCut(xy(testP),h-.137,.85)),stripHit.strip,stripHit.road?(long long)stripHit.road->way:-1LL,stripHit.level,stripHit.half,stripHit.lateral,pilotObstacle(testP,.85,deck,h));
     }
     return stopDrive(TEXT("bumper"));
    }
   }else if(!withBus&&!job.live()&&!Hongdae::VehicleVolume{parked.X,parked.Y,0.,parkYaw,bounds.length,bounds.width,bounds.height}.outside(p.X,p.Y,.245))return stopDrive(TEXT("parked"));
   lastZ=h;return true;
  });
  if(!car.walking){
   double distance=(here()-lastPoint)|P(cos(oldHeading),sin(oldHeading));
   if(grants[driverSlot].by>=0)grants[driverSlot].consume(distance);
   double curve=FMath::Abs(distance)>.0001?std::remainder(car.heading-oldHeading,2.*PI)/distance:tan(car.steer*.52)/car.wheelbase;
   blinker.update(dt,car.steer);
   personal.roll(distance,curve,dt,car.speed,priorSpeed);
   const double rise=lastZ-startLevel;
   if(bayIndex<0)car.contact.observe(distance,rise);
   if(dt>1.e-5&&!pilotFleet){
    const double rate=std::remainder(car.heading-oldHeading,2.*PI)/dt;
    seatRide.advance(dt,car.speed,(car.speed-priorSpeed)/dt,rate,car.contact.grade,
                     rise-car.contact.grade*distance);
   }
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
  lightStreet();lightPassages();coffeeUpdate(dt);lightFoyer(here());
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
  auto& viewGrade=owner->Eye->PostProcessSettings;
  viewGrade.AutoExposureBias=roadEV+woodlandEV;
  // Keep the white point on the sky and the sunlit paving. Only the
  // deepest shadows need adaptation when passing under mapped crowns.
  double shelter=FMath::Clamp(woodlandEV/1.11,0.,1.);
  viewGrade.bOverride_ColorGammaShadows=shelter>.001;
  viewGrade.bOverride_ColorCorrectionShadowsMax=shelter>.001;
  viewGrade.ColorCorrectionShadowsMax=.17f;
  viewGrade.ColorGammaShadows=FVector4(1.,1.,1.,1.+.24*shelter);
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
   P flat(dir.X,dir.Y);
   auto layer=layerAt(p,lastZ);
   double roof=6.;
   for(double s=1.7;s<=arm+.44;s+=.45){
    P check=p-flat*FMath::Min(arm,s);
    auto road=layerAt(check,lastZ,.8,1.4);
    if(!originalRoutes&&SeoulRoads::Venezia::inside({check.X,check.Y},0.))
     roof=FMath::Min(roof,SeoulRoads::Venezia::Ceiling-.51);
    if(road.road){
     if(!road.inside(.16)&&confined(road)){arm=s-.4;break;}
     if(road.road->covered())roof=FMath::Min(roof,road.road->headroom()-.62);
    }else if(!free(check,.18,true)||(lastZ<terrain(p)+3.&&trunkHit(check,.26))||
             (layer.road&&FMath::Abs(terrain(check)+.137-lastZ)>1.47)){arm=s-.4;break;}
   }
   auto rear=layerAt(p-flat*arm,lastZ,.8,1.4);
   auto look=layerAt(p+flat*7.,lastZ,.6,1.4);
   double base=rear.road?rear.level+.137:lastZ;
   if(layer.road&&layer.road->kind==RoadLevels::Underpass)roof=FMath::Min(roof,2.68);
   eye=pos(p,base+FMath::Min(roof,1.1+arm*.28+(personal.model==3?1.:0.)))-dir*arm;
   if(!rear.road)eye.Z=FMath::Max(eye.Z,terrain(P(eye.X,eye.Y))+1.15);
   target=pos(p,(look.road?look.level+.137:lastZ)+.5+tilt*12.+(personal.model==3?.6:0.))+dir*7.;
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
 #include "MetroAcousticReview.inl"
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
 #include "MetroSeoulBridge.inl"
 #include "MetroPortraits.inl"
 #include "MetroGyoStructure.inl"
 #include "MetroCurbLandings.inl"
 #include "MetroCrops.inl"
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
 #include "MetroSkyVisit.inl"
 #include "MetroSkyRiver.inl"
 #include "MetroSkyStudy.inl"
 #include "MetroSkyFilm.inl"
 #include "MetroScooter.inl"
 #include "MetroCurbRide.inl"
 #include "MetroCurbProbe.inl"
 #include "MetroBasement.inl"
 #include "MetroCurbLife.inl"
 #include "MetroCurbReview.inl"
 #include "MetroCommuteReview.inl"
 #include "MetroFieldReview.inl"
 #include "MetroPavementReview.inl"
 #include "MetroConnectionReview.inl"
 #include "MetroPilot.inl"
 #include "MetroPilotLive.inl"
 #include "MetroVisitor.inl"
 #include "MetroPilotSpace.inl"
 #include "MetroBendReview.inl"
 #include "MetroSpanReview.inl"
 #include "MetroLandingReview.inl"
 #include "MetroStreetScan.inl"
 #include "MetroRailAudit.inl"
 #include "MetroJointReview.inl"
 #include "MetroResponse.inl"
 #include "MetroHall.inl"
 #include "MetroHallReview.inl"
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
 TransportBase=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Seoul/TransportBase.TransportBase"));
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
 s.beforePlaces=FParse::Param(FCommandLine::Get(),TEXT("BeforePlaces"));
 s.alleyTour=FParse::Param(FCommandLine::Get(),TEXT("AlleyTour"));
 s.placeTour=FParse::Param(FCommandLine::Get(),TEXT("PlaceTour"));
 s.plainAlleys=FParse::Param(FCommandLine::Get(),TEXT("EarlierAlleys"));
 s.originalPoles=FParse::Param(FCommandLine::Get(),TEXT("OriginalUtilityPoles"));
 s.earlierStreetPaint=FParse::Param(FCommandLine::Get(),TEXT("PriorRoadPaint"));
 s.priorSeatPins=FParse::Param(FCommandLine::Get(),TEXT("PriorSurfacePins"));
 s.utilityFrame=FParse::Value(FCommandLine::Get(),TEXT("JunctionFrame="),s.junctionFrame);
 if(!s.utilityFrame&&FParse::Param(FCommandLine::Get(),TEXT("UtilityFrame"))){s.utilityFrame=true;s.junctionFrame=1;}
 s.previousFront=FParse::Param(FCommandLine::Get(),TEXT("EarlierFronts"));
 s.useOpenings=!FParse::Param(FCommandLine::Get(),TEXT("PriorDeckOpenings"));
 s.oldPaint=s.blvdReview&&FParse::Param(FCommandLine::Get(),TEXT("EarlierPaint"));
 s.photoFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("FrontFilm"));
 s.civicTour=!s.photoFilm&&FParse::Param(FCommandLine::Get(),TEXT("CivicTour"));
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
 s.hallAll=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HallAll"));
 s.hallPhotos=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HallPhotos"));
 s.hallKeyboard=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HallInput"));
 s.hallSurvey=s.hallKeyboard||s.hallAll||s.hallPhotos||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HallReview")));
 if(s.hallSurvey)FParse::Value(FCommandLine::Get(),TEXT("HallDistrict="),s.hallProbe);
 s.checking|=s.hallSurvey;
 s.parkFilm=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ParkFilm"));
 s.parkSurvey=IsRunningGame()&&!s.parkFilm&&FParse::Param(FCommandLine::Get(),TEXT("ParkSurvey"));
 s.gyoReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("GyoReview"));
 s.previousGyo=s.gyoReview&&FParse::Param(FCommandLine::Get(),TEXT("BaseBridge"));
 s.checking|=s.gyoReview;
 s.portraitSurvey=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("StreetPortraits"));
 s.checking|=s.portraitSurvey;
 s.parkReview=s.parkFilm||s.parkSurvey||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ParkReview")));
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
 s.viewReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ApproachReview"));
 s.soundSurvey=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SoundSurvey"));
 s.studyLight=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("LightStudy"));
 s.skyTest=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SkyStudy"));
 s.captureSky=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SkyFilm"));
 s.curbTest=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CurbProbe"));
 s.rideTest=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("RiderReview"));
 s.checkingStops=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("CommuteReview"));
 s.districtTourReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("DistrictTourReview"));
 s.fieldReview=s.districtTourReview||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("FieldReview")));
 s.siteReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SiteReview"));
 s.callReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BusAccessReview"));
 s.travelReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("TravelReview"));
 s.medianReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("MedianReview"));
 s.pavementReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PavementReview"));
 s.pilotCommute=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PilotTraffic"));
 if(s.pilotCommute){
  s.measureCosts=FParse::Param(FCommandLine::Get(),TEXT("PilotCosts"));
  s.summaryOnly=FParse::Param(FCommandLine::Get(),TEXT("PilotSummary"));
  s.pilotFleet=FParse::Param(FCommandLine::Get(),TEXT("PilotFleet"))&&
    (FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")));
  FParse::Value(FCommandLine::Get(),TEXT("PilotOrigin="),s.demoStart);
  FParse::Value(FCommandLine::Get(),TEXT("PilotGoal="),s.demoGoal);
 }
 s.pilotSpace=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PilotSpace"));
 s.bendReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("BendReview"));
 s.spanReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("SpanReview"));
 s.landingReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("LandingReview"));
 s.laneSpace=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("LaneSpace"));
 s.alleyWidths=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("AlleyWidths"));
 s.streetScan=s.laneSpace||s.alleyWidths||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("StreetScan")));
 s.jointReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("JointReview"));
 s.railAudit=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("RailAudit"));
 s.pilotAudit=s.railAudit||s.jointReview||s.streetScan||s.landingReview||s.spanReview||s.bendReview||s.pilotSpace||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("PilotAudit")));
 s.checking|=s.pilotAudit;
 s.connectionReview=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ConnectionReview"));
 s.connectionViews=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ConnectionViews"));
 s.connectionSurvey=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("ConnectionSurvey"));
 s.checking|=s.connectionSurvey||s.connectionViews||s.connectionReview||s.medianReview||s.pavementReview||s.siteReview||s.callReview||s.travelReview||s.fieldReview||s.checkingStops||s.rideTest||s.curbTest||s.captureSky||s.skyTest||s.soundSurvey||s.viewReview||s.studyLight||s.surveyReview||s.pulseReview;
 s.checking|=FParse::Param(FCommandLine::Get(),TEXT("SinwolReview"))||FParse::Param(FCommandLine::Get(),TEXT("SeoriReview"))||FParse::Param(FCommandLine::Get(),TEXT("NamsanReview"));
 s.checking|=FParse::Param(FCommandLine::Get(),TEXT("ShelterReview"))||FParse::Param(FCommandLine::Get(),TEXT("SamilReview"))||FParse::Param(FCommandLine::Get(),TEXT("JongnoReview"));
 s.oldFeet=FParse::Param(FCommandLine::Get(),TEXT("OriginalShoes"));
 s.baselineStripes=FParse::Param(FCommandLine::Get(),TEXT("BaselineCrossings"));
 s.checking|=FParse::Value(FCommandLine::Get(),TEXT("HumpFrame="),s.humpFrame);
 s.checking|=FParse::Param(FCommandLine::Get(),TEXT("HumpReview"));
 s.checking|=FParse::Value(FCommandLine::Get(),TEXT("CrossingFrame="),s.crossingFrame);
 s.checking|=FParse::Param(FCommandLine::Get(),TEXT("CrossingFitReview"))||s.utilityFrame;
 // Stop at the first failed prerequisite and name it in packaged logs.
 auto cityData=[&]()->const TCHAR*{
  if(!s.readClearing())return TEXT("readClearing");
  if(!s.readEstateSurvey())return TEXT("readEstateSurvey");
  if(!s.readLocalWalks())return TEXT("readLocalWalks");
  if(!s.readDistrictVisits())return TEXT("readDistrictVisits");
  if(!s.pulseInput())return TEXT("pulseInput");
  if(!s.readSurvey())return TEXT("readSurvey");
  if(!s.index())return TEXT("index");
  if(!s.readAddresses())return TEXT("readAddresses");
  if(!s.loadFleet())return TEXT("loadFleet");
  if(!s.kerbData())return TEXT("kerbData");
  if(!s.loadRoads())return TEXT("loadRoads");
  if(!s.readSections())return TEXT("readSections");
  if(!s.loadLevels())return TEXT("loadLevels");
  if((!s.originalRoutes&&!s.pilotLoadRules()))return TEXT("pilotLoadRules");
  if(!s.loadMunicipal())return TEXT("loadMunicipal");
  if(!s.fieldData())return TEXT("fieldData");
  if(!s.loadFieldIndex())return TEXT("loadFieldIndex");
  if(CrownMeshes.Contains(nullptr))return TEXT("CrownMeshes");
  if(!Atlas)return TEXT("Atlas");
  if(!TransportBase)return TEXT("TransportBase");
  if(Palette.Contains(nullptr))return TEXT("Palette");
  if(!CarBody->GetStaticMesh())return TEXT("CarBody->GetStaticMesh");
  if(!s.lighting())return TEXT("lighting");
  if(!s.heritage())return TEXT("heritage");
  if(!s.readCorner())return TEXT("readCorner");
  if(!s.readWalks())return TEXT("readWalks");
  if(!s.wardrobe())return TEXT("wardrobe");
  if(!s.weatherData())return TEXT("weatherData");
  if(!s.seasonsData())return TEXT("seasonsData");
  if(!s.loadZebras())return TEXT("loadZebras");
  if(!s.setupBuses())return TEXT("setupBuses");
  if(!s.readBusMap())return TEXT("readBusMap");
  if(!s.loadHero())return TEXT("loadHero");
  if(!s.loadCycles())return TEXT("loadCycles");
  if(!s.loadShift())return TEXT("loadShift");
  if(!s.readRail())return TEXT("readRail");
  if(!s.readMetro())return TEXT("readMetro");
  if(s.namsanActive&&!s.connectCampus())return TEXT("rail extension");
  if(!s.readHan())return TEXT("readHan");
  if(!s.readHangang())return TEXT("readHangang");
  return nullptr;
 };
 if(const TCHAR* missing=cityData()){
  UE_LOG(LogTemp,Error,TEXT("CITY_DATA_ERROR stage=%s atlas=%d materials=%d"),missing,int(Atlas!=nullptr),Palette.Num());
  FString failedSession;
  if(s.checking||s.pilotCommute||FParse::Value(FCommandLine::Get(),TEXT("PilotSession="),failedSession))FPlatformMisc::RequestExit(false);
  return;
 }
 // Both manual and assisted traffic use the same bridge footprint.
 s.bridgeEnds.build(s.network);
 // Prepare the shared reverse tree once, before accepting player input.
 if(!s.originalRoutes&&!s.checking&&!s.pilotLoad()){
  UE_LOG(LogTemp,Error,TEXT("PILOT_ROUTES_UNAVAILABLE"));
  if(s.pilotCommute){FPlatformMisc::RequestExit(false);return;}
 }
 s.landmarks();s.fleet();if(s.nativeSites)s.squarePaths();
 if(FParse::Param(FCommandLine::Get(),TEXT("PlaceReview"))){
  if(!s.placeTest()){UE_LOG(LogTemp,Error,TEXT("PLACE_REVIEW_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("ShelterReview"))){
  if(s.shelterReview()){UE_LOG(LogTemp,Display,TEXT("SHELTER_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("SHELTER_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("JongnoReview"))){
  if(s.reviewJongno()){UE_LOG(LogTemp,Display,TEXT("JONGNO_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("JONGNO_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("NamsanReview"))){
  if(s.thirdReview()){UE_LOG(LogTemp,Display,TEXT("NAMSAN_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("NAMSAN_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("SeoriReview"))){
  if(s.seoriReview()){UE_LOG(LogTemp,Display,TEXT("SEORI_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("SEORI_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("SinwolReview"))){
  if(s.sinwolReview()){UE_LOG(LogTemp,Display,TEXT("SINWOL_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("SINWOL_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("SamilReview"))){
  if(s.samilReview()){UE_LOG(LogTemp,Display,TEXT("SAMIL_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("SAMIL_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("DividerReview"))){
  if(s.checkDashes()&&s.verifyCentrePairs()){UE_LOG(LogTemp,Display,TEXT("DIVIDER_REVIEW_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("DIVIDER_REVIEW_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("HumpReview"))){
  if(s.inspectHumps()){UE_LOG(LogTemp,Display,TEXT("HUMP_REVIEW_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("HUMP_REVIEW_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("DongReview"))){
  if(s.areaCheck()){UE_LOG(LogTemp,Display,TEXT("DONG_LABELS_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("DONG_LABELS_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("PaintAudit"))){
  if(s.inspectRoadPaint()){UE_LOG(LogTemp,Display,TEXT("PAINT_CHECK_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("PAINT_CHECK_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("UtilityReview"))){
  if(s.verifyUtility()){UE_LOG(LogTemp,Display,TEXT("UTILITY_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("UTILITY_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 s.priorWater=FParse::Param(FCommandLine::Get(),TEXT("BeforeWater"));
 if(FParse::Param(FCommandLine::Get(),TEXT("WaterWalkReview"))){
  if(!s.reviewWater()){UE_LOG(LogTemp,Error,TEXT("WATER_WALK_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("StreetLevelReview"))){
  s.barrierReview=FParse::Param(FCommandLine::Get(),TEXT("BridgeRailInventory"));
  if(!s.auditStreetLevel()||!s.saveRailInventory()){UE_LOG(LogTemp,Error,TEXT("PUBLIC_FIT_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("BusMarkReview"))){
  if(!s.inspectBusWords()){UE_LOG(LogTemp,Error,TEXT("BUS_MARK_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("CrossingFitReview"))){
  if(!s.crossingFitReview()){UE_LOG(LogTemp,Error,TEXT("CROSSING_GROUND_FAIL"));}
  else{UE_LOG(LogTemp,Display,TEXT("CROSSING_GROUND_OK"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("StreetFitReview"))){
  if(!s.streetFitTest()){UE_LOG(LogTemp,Error,TEXT("STREET_FIT_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("GroundingReview"))){
  if(s.groundingTest()){UE_LOG(LogTemp,Display,TEXT("GROUNDING_OK outlines=29 buildings=25 passages=4"));}
  else{UE_LOG(LogTemp,Error,TEXT("GROUNDING_FAIL"));}
  FPlatformMisc::RequestExit(false);return;
 }
 s.ready=s.pilotAudit||s.jump(s.stops[12].point,12);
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
  if(!s.checking){
   int32 rushTown=0;
   if(FParse::Value(FCommandLine::Get(),TEXT("Commute="),rushTown)){
    if(!specified)s.pulseHour(3056);
    if(!s.commute(rushTown-1))s.flash(TEXT("Choose a district"));
   }
   if(FParse::Param(FCommandLine::Get(),TEXT("RedRoad")))s.redWalk();
   if(FParse::Param(FCommandLine::Get(),TEXT("Wonhyo")))s.startBridge();
   if(FParse::Param(FCommandLine::Get(),TEXT("SkyTower")))s.startLobby();
   int32 show=0;
   if(FParse::Value(FCommandLine::Get(),TEXT("RiverLights="),show)&&(show==1||show==2))s.showVisit(show);
  }
  int32 riderIndex=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("Rider="),riderIndex)&&riderIndex>=1&&riderIndex<=26){
   if(!s.startRide(riderIndex-1))s.flash(TEXT("Rider route unavailable"));
  }
  int32 visitSite=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("Crossing="),visitSite)){
   int preferred=-1;int64 roadCode=0;
   if(FParse::Value(FCommandLine::Get(),TEXT("SeoulLink="),roadCode)){
    const auto* site=s.bySite.Find(visitSite);
    const auto* link=s.linkProfiles.Find(roadCode);
    if(site&&link&&s.monitored[*site].speedLinks.Contains(*link))preferred=*link;
    UE_LOG(LogTemp,Display,TEXT("ROUTES_ROAD %d profile %d hour %d"),visitSite,preferred,s.moment);
   }
   if(!s.fieldStart(visitSite,preferred))s.flash(TEXT("Junction unavailable"));
  }
  if(!s.checking){
   bool back=FParse::Param(FCommandLine::Get(),TEXT("ToGwanghwamun"));
   bool sajik=FParse::Param(FCommandLine::Get(),TEXT("Sajik"));
   if(back||FParse::Param(FCommandLine::Get(),TEXT("Yonsei"))){
    if(!s.westStart(back,sajik))s.flash(TEXT("Could not set this route"));
   }else if(sajik)s.sajikStart();
  }
  int walkArea=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("WalkDistrict="),walkArea))s.previousConflict(walkArea-1);
  if(s.runPhase==FMetroScene::RunPhase::Free)s.camera(0);
  int32 viewNumber=1;
  if(!s.checking&&(FParse::Value(FCommandLine::Get(),TEXT("Civic="),viewNumber)||s.civicTour)){
   s.civicTour=true;s.placeTour=s.alleyTour=false;s.civicHigh=FParse::Param(FCommandLine::Get(),TEXT("FromAbove"));s.illuminate(0);
   if(!s.visit(FMath::Clamp(viewNumber-1,0,24))){s.civicTour=false;s.flash(TEXT("View unavailable"));}
  }else if(!s.checking&&(FParse::Value(FCommandLine::Get(),TEXT("Place="),viewNumber)||s.placeTour)){
   s.placeTour=true;s.illuminate(0);
   if(!s.visit(FMath::Clamp(viewNumber-1,0,s.placeCount-1))){s.placeTour=false;s.flash(TEXT("View unavailable"));}
  }
  if(!s.checking&&(FParse::Param(FCommandLine::Get(),TEXT("MetroMap"))||FParse::Param(FCommandLine::Get(),TEXT("Areas"))||FParse::Param(FCommandLine::Get(),TEXT("BusMap"))||FParse::Param(FCommandLine::Get(),TEXT("RiverBus"))||FParse::Param(FCommandLine::Get(),TEXT("JunctionMap")))){
   s.openCity(FParse::Param(FCommandLine::Get(),TEXT("Areas")));
   if(FParse::Param(FCommandLine::Get(),TEXT("JunctionMap"))){
    s.openSignals(visitSite?visitSite:151);
    if(FParse::Param(FCommandLine::Get(),TEXT("DistrictTour")))s.tourPick(s.monitored[s.chosenSite].district);
   }
   else if(FParse::Param(FCommandLine::Get(),TEXT("RiverBus")))s.openFerry();
   else if(FParse::Param(FCommandLine::Get(),TEXT("BusMap"))){
    int32 number=273,code=14015;
    FParse::Value(FCommandLine::Get(),TEXT("BusLine="),number);FParse::Value(FCommandLine::Get(),TEXT("BusStop="),code);
    int32 routeId=-1,sequence=-1;
    s.selectCoach();
    if(FParse::Value(FCommandLine::Get(),TEXT("BoardRoute="),routeId)){
     FParse::Value(FCommandLine::Get(),TEXT("BoardSequence="),sequence);
     if(!s.coachBySequence(routeId,sequence))s.flash(TEXT("Stop unavailable"));
    }else s.coachJumpTo(number,code);
    s.mapFactor=5.6;
   }else if(s.areaMap){
    int32 zone=-1;
    if(FParse::Value(FCommandLine::Get(),TEXT("PlaceCode="),zone)){
     for(int i=0;i<s.fieldAreas.Num();i++)if(s.fieldAreas[i].code==zone){
      s.zoneChoice=i;s.metroCentre=s.fieldAreas[i].centre;s.mapFactor=3.;
      UE_LOG(LogTemp,Display,TEXT("ROUTES_AREA %d points %d"),zone,s.fieldAreas[i].access.Num());
      break;
     }
    }
   }else{
    int32 from=-1,to=-1,minute=0;
    const TCHAR* options=FCommandLine::Get();
    if(FParse::Value(options,TEXT("TransitOrigin="),from)&&FParse::Value(options,TEXT("TransitExit="),to)){
     FParse::Value(options,TEXT("TransitMinute="),minute);
     if(s.platforms.IsValidIndex(from)&&s.platforms.IsValidIndex(to)&&from!=to&&
        s.platforms[from].town>=0&&s.platforms[to].town>=0&&minute>=0&&minute<60&&s.cityExit(false,from)){
      s.openCity(false,to);
      s.originStation=from;s.replayMinute+=minute;s.planCity();
      UE_LOG(LogTemp,Display,TEXT("ROUTES_RAIL %d to %d minute %d steps %d"),s.originStation,s.arriveStation,s.replayMinute,s.cityPlan.Num());
     }else s.flash(TEXT("Choose two playable platforms"));
    }
   }
   if(auto* control=Cast<APlayerController>(GetController())){control->bShowMouseCursor=true;control->SetInputMode(FInputModeGameAndUI());}
  }
  s.startAudio();
  if(!s.checking&&s.riverShow()&&FParse::Value(FCommandLine::Get(),TEXT("RiverLights="),requestedTime)){
   s.enterLens();s.eventLens(s.riverShow());s.seeControls=false;
  }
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
  if(s.utilityFrame&&!s.startUtilityView(s.junctionFrame,true)){
   UE_LOG(LogTemp,Error,TEXT("UTILITY_VIEW_FAIL"));
   FPlatformMisc::RequestExit(false);return;
  }
  int32 locationNumber=0;
  if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("StreetVisit="),locationNumber)&&!s.startUtilityView(locationNumber,false))s.flash(TEXT("Location unavailable"));
  int32 humpStop=-1;
  if(s.humpFrame>=0||(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("HumpSite="),humpStop))){
   if(!s.startHump(s.humpFrame>=0?s.humpFrame:humpStop,s.humpFrame>=0)){
    if(s.checking){UE_LOG(LogTemp,Error,TEXT("HUMP_VIEW_FAIL"));FPlatformMisc::RequestExit(false);return;}
    s.flash(TEXT("Hump unavailable"));
   }
  }
  int32 surveyStop=-1;
  if(s.crossingFrame>=0||(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("CrosswalkSite="),surveyStop))){
   if(!s.startCrossingView(s.crossingFrame>=0?s.crossingFrame:surveyStop,s.crossingFrame>=0)){
    UE_LOG(LogTemp,Warning,TEXT("CROSSING_SITE_UNAVAILABLE"));
    if(s.checking){FPlatformMisc::RequestExit(false);return;}
    s.flash(TEXT("Crosswalk unavailable"));
   }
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
 if(!s.checking&&FParse::Param(FCommandLine::Get(),TEXT("VisitorReview"))){
  if(s.ready&&s.visitorReview()){UE_LOG(LogTemp,Display,TEXT("VISITOR_ROUTES_OK"));}
  else{UE_LOG(LogTemp,Error,TEXT("VISITOR_ROUTES_FAIL index=%d"),s.visitorPick);}
  FPlatformMisc::RequestExit(false);return;
 }
 int32 visitorDrive=0;
 if(!s.checking&&FParse::Value(FCommandLine::Get(),TEXT("VisitorFrame="),s.visitorFrame)){
  s.previewDriving=FParse::Param(FCommandLine::Get(),TEXT("BehindWheel"));
  if(!s.ready||!s.visitorStart(s.visitorFrame,!s.previewDriving)){
   UE_LOG(LogTemp,Error,TEXT("VISITOR_CAPTURE_FAIL"));FPlatformMisc::RequestExit(false);return;
  }
 }else if(!s.checking&&s.ready&&FParse::Value(FCommandLine::Get(),TEXT("VisitorDrive="),visitorDrive)){
  if(!s.visitorStart(visitorDrive,false))s.flash(TEXT("Visitor route unavailable"));
  else{
   double startAt=0.;
   if(FParse::Value(FCommandLine::Get(),TEXT("VisitorDistance="),startAt)){
    if(s.locateDrive(startAt))s.responseReview=FParse::Param(FCommandLine::Get(),TEXT("ResponseCheck"));
    else UE_LOG(LogTemp,Warning,TEXT("VISITOR_START_UNAVAILABLE"));
   }
  }
  if(!s.responseReview&&FParse::Param(FCommandLine::Get(),TEXT("ResponseCheck"))){
   UE_LOG(LogTemp,Error,TEXT("RESPONSE_START_FAILED"));FPlatformMisc::RequestExit(false);return;
  }
 }
 if(!s.checking&&s.ready&&FParse::Param(FCommandLine::Get(),TEXT("VisitorMenu"))){
  if(!s.visitorStart(1,true))s.flash(TEXT("Visitor route unavailable"));
 }
 FString pendingAgent;
 if(!s.ready&&(s.pilotCommute||s.pilotAudit||FParse::Value(FCommandLine::Get(),TEXT("PilotSession="),pendingAgent))){
  UE_LOG(LogTemp,Error,TEXT("PILOT_START_FAILED initial placement"));
  FPlatformMisc::RequestExit(false);return;
 }
 if(s.ready&&!s.checking&&!s.pilotStart()){
  UE_LOG(LogTemp,Error,TEXT("PILOT_START_FAILED"));FPlatformMisc::RequestExit(false);return;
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
 if(s.humpFrame>=0){s.humpCapture();return;}
 if(s.utilityFrame){s.utilityCapture();return;}
 if(s.crossingFrame>=0){s.crossingCapture();return;}
 if(s.pilotCommute){s.pilotTrip();return;}
 if(s.spanReview){s.checkSpanPairs();return;}
 if(s.railAudit){s.inspectRailContinuity();return;}
 if(s.landingReview){s.checkLandings();return;}
 if(s.streetScan){s.scanStreets();return;}
 if(s.jointReview){s.checkJoints();return;}
 if(s.bendReview){s.checkBends();return;}
 if(s.pilotSpace){s.pilotClearances();return;}
 if(s.pilotAudit){s.pilotSweep();return;}
 if(s.connectionSurvey){s.connectionSweep();return;}
 if(s.connectionViews){s.connectionShots();return;}
 if(s.connectionReview){s.connectionCheck();return;}
 if(s.medianReview){s.medianCheck();return;}
 if(s.pavementReview){s.pavementsCheck();return;}
 if(s.siteReview){s.siteCheck();return;}
 if(s.callReview){s.checkBusCalls();return;}
 if(s.travelReview){s.travelCheck();return;}
 if(s.fieldReview){s.fieldCheck();return;}
 if(s.checkingStops){s.stopReview();return;}
 if(s.rideTest){s.curbReview(dt);return;}
 if(s.curbTest){s.rideProbe(dt);return;}
 if(s.captureSky){s.skySample(dt);return;}
 if(s.skyTest){s.skyStudy(dt);return;}
 if(s.viewReview){s.viewReviewTick();return;}
 if(s.soundSurvey){s.soundSurveyTick();return;}
 if(s.studyLight){s.lightStudyTick(dt);return;}
 if(s.dutyReview){s.dutyCheck(dt);return;}
 if(s.crowdReview){s.crowdTest(dt);return;}
 if(s.coffeeReview){s.coffeeTest(dt);s.lightRoom();return;}
 if(s.hallSurvey&&!s.hallKeyboard){s.hallCheck(dt);return;}
 if(s.gyoReview){s.gyoTest(dt);return;}
 if(s.portraitSurvey){s.portraitTest(dt);return;}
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
 if(s.hallKeyboard){
  if(s.keyWalk(Cast<APlayerController>(GetController())))return;
 }else if(s.checking){s.reviewTick(dt);return;}
 if(s.hallIndex>=0){if(auto* localPC=Cast<APlayerController>(GetController()))s.hallKeys(localPC,dt);return;}
 ON_SCOPE_EXIT { if(s.hallIndex>=0)return;
  if(!s.seatMode())s.hideCab();s.doorTick(dt);s.waterTick(dt);s.skyGrade(dt);
  if(!s.touring63&&!s.atVenue()){s.cycleYear();s.leafFall(dt);if(s.dateIndex>=0||s.veil->IsVisible())s.rainField(dt);}
  else s.veil->SetVisibility(false); };
 auto* pc=Cast<APlayerController>(GetController());if(!pc)return;
 auto press=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto down=[pc](FKey k){return pc->IsInputKeyDown(k);};
 if(s.visitorFrame>0){s.visitorCapture();return;}
 if(s.visitorMenu){s.visitorInput(pc);return;}
 s.pilotInbox(pc);
 if(s.runPhase!=FMetroScene::RunPhase::Free){s.riderKeys(pc,dt);return;}
 if(s.touring63){s.visitKeys(pc,dt);return;}
 auto toggle=[&](){
  s.map=!s.map;s.homeDigits.Reset();pc->bShowMouseCursor=s.map;
  if(s.map)s.selection=s.current>=0?s.current:12;
  if(s.map)pc->SetInputMode(FInputModeGameAndUI());else pc->SetInputMode(FInputModeGameOnly());
 };
 if(press(EKeys::F8)&&s.visitorAvailable()){
  s.visitorFrom=-1;s.visitorMenu=true;s.visitorPreview(s.visitorPick);return;
 }
 if(press(EKeys::F6))s.fieldInfo=!s.fieldInfo;
 if(press(EKeys::F7)&&!s.transitMap&&!s.map&&!s.almanac&&!s.photo&&!s.dispatch&&!s.schedule&&!s.railMenu&&!s.riverBoard&&
    !s.job.live()&&!s.withBus&&!s.riding&&!s.onBoat&&!s.onTrain&&!s.dutyMode&&!s.car.walking&&!s.race&&s.taxi.state==SeoulTaxi::Free){
  s.westGuide(down(EKeys::LeftShift)||down(EKeys::RightShift));return;
 }
 if(s.transitMap){
  s.fieldTick(0.);s.cityKeys(pc,dt);return;
 }
 if(!s.almanac&&!s.photo&&!s.dispatch&&!s.schedule&&!s.railMenu&&!s.riverBoard&&!s.onBoat&&!s.onTrain&&s.bayIndex<0&&s.passage.slot<0&&
   press(EKeys::M)&&(down(EKeys::LeftShift)||down(EKeys::RightShift))){
  if(s.job.live()||s.routing()||s.riding||s.withBus||s.dutyMode||s.rental>=0||s.heightSlot>=0||s.taxi.state!=SeoulTaxi::Free){s.flash(TEXT("Finish your trip first"));return;}
  s.map=false;s.openCity(false);pc->bShowMouseCursor=true;pc->SetInputMode(FInputModeGameAndUI());return;
 }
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
 if(s.photo){s.lensInput(pc,dt);if(s.riverShow())s.audio(0.,false);return;}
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
  if(s.muted)CurbVoice(nullptr);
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
  if(press(EKeys::Z)){
   if(s.withBus||s.job.live()||s.riding){s.flash(TEXT("Finish the current trip first"));return;}
   int town=down(EKeys::LeftShift)||down(EKeys::RightShift)?25:s.selection;
   if(town==25&&!down(EKeys::LeftShift)&&!down(EKeys::RightShift))town=12;
   if(town>=0&&town<26){toggle();if(!s.startRide(town))s.flash(TEXT("Opening unavailable"));}
   return;
  }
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
  if(press(EKeys::U)&&(down(EKeys::LeftShift)||down(EKeys::RightShift))){
   if(s.riding||s.job.live()||s.withBus){s.flash(TEXT("Finish your trip first"));return;}
   if(s.commute(s.selection))toggle();else s.flash(TEXT("Select a district"));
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
 if(press(EKeys::R)&&(down(EKeys::LeftShift)||down(EKeys::RightShift))&&s.routing()&&!s.race&&!s.car.walking&&!s.aerial&&!s.riding&&!s.withBus){
  if(FMath::Abs(s.car.speed)>.5)s.flash(TEXT("Stop before recovering"));
  else s.flash(s.recoverDrive()?TEXT("Back on route"):TEXT("No clear spot behind you"));
  return;
 }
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
  if(s.car.walking&&(down(EKeys::LeftShift)||down(EKeys::RightShift))&&!s.withBus&&!s.job.live()&&!s.routing()){
   const int nearHall=s.nearestHall(s.here());
   if(!s.enterHall(nearHall,(s.year25?s.moment:3056)*60))s.flash(TEXT("Walk to a metro entrance or select a station with Shift + M"));
   return;
  }
  if(s.car.walking&&s.useLift()){s.camera(0.);return;}
  if(s.car.walking&&s.nearPortal(s.here())){s.enter63();s.visitorCamera();return;}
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
    if((FMath::Abs(z-s.busZ)>=2.7||!s.busBlock(p,.32))&&s.roadClear(p,.3,z,deck)&&FMath::Abs(z-s.lastZ)<1.2){s.car.walking=true;s.tracking=0;s.blinker={};s.car.speed=0;s.car.x=p.X;s.car.y=p.Y;s.lastZ=z;break;}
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
  // A press and release can arrive between the same two rendered frames.
  auto pedal=[&](FKey k){return down(k)||press(k);};
  Hongdae::Input keys;
  keys.drive=double(pedal(EKeys::W)||pedal(EKeys::Up))-double(pedal(EKeys::S)||pedal(EKeys::Down));
  keys.turn=double(pedal(EKeys::D)||pedal(EKeys::Right))-double(pedal(EKeys::A)||pedal(EKeys::Left));
  keys.run=down(EKeys::LeftShift);keys.brake=pedal(EKeys::SpaceBar);
  if(s.responseReview)s.responseControls(keys,dt);
  if(!s.pilotDir.IsEmpty()){
   if(s.pilotWallAt<s.pilotViewUntil){s.orbit=s.pilotYaw;s.tilt=s.pilotPitch;}
   s.pilotControlTick(dt,keys);
  }
  s.guiding=s.waiting=false;
  if(!s.job.hand()){
   if(s.job.step==FMetroScene::Duty::Moving&&keys.brake)s.assistStep(dt,keys.run);
   else{
    P beforeDrive=s.here();s.drive(dt,keys);
    if(s.pilotMode==FMetroScene::PilotMode::Route){
     s.pilotControl.metres+=(s.here()-beforeDrive).Size();
     s.commitApproach();
    }
   }
  }
 }
 if(s.car.walking&&s.nearPortal(s.here())&&s.local63(s.here()).Y<44.72){s.enter63();s.visitorCamera();return;}
 s.tickOrder(dt);s.stream(s.here());
 if(s.pilotMode!=FMetroScene::PilotMode::Route)s.navigator(dt);
 s.updateIn-=dt;if(s.updateIn<=0)s.locate();s.bustle(dt);s.footfall(dt);s.camera(dt);
}
void AMetroHUD::DrawHUD(){
 Super::DrawHUD();
 auto* driver=Cast<AMetroDriver>(GetOwningPawn());if(!Canvas||!driver||!driver->City)return;
 auto& s=*driver->City;if(s.pilotAudit)return;const double w=Canvas->SizeX,h=Canvas->SizeY;
 const FLinearColor dark(.004,.011,.022,.91),mint(.24,1.,.75),white(.94,.97,1.),gray(.61,.74,.84);
 auto line=[&](FString msg,double x,double y,FLinearColor color,float scale=1.f){DrawText(msg,color,x,y,nullptr,scale);};
 if(!s.ready){line(TEXT("Seoul map unavailable. Check the Metro data folder."),32,38,white,1.2);return;}
 #include "MetroVisitorHUD.inl"
 if(s.touring63){
  if(s.hide)return;
  DrawRect(dark,30,h-113,520,83);
  line(FString::Printf(TEXT("63   /   %s     %3.0f m"),s.sign63(s.ride63?s.dest63:s.stop63),s.height63),47,h-101,mint,1.18);
  line(s.ride63?TEXT("Express lift     /     Han River"):s.atLift()?TEXT("E   Next stop      1   Observatory      2   Roof      G   Lobby"):
     TEXT("W S   Walk     A D   Turn     Mouse   Look     Esc   Exit"),47,h-69,white,1.);
  return;
 }
 if(!s.hide&&!s.map&&!s.photo&&!s.aerial&&(s.here()-s.landing63(0,44)).Size()<85.){
  DrawRect(dark,w*.5-192,h*.20,384,38);
  line(s.car.walking&&s.nearPortal(s.here())?FString(TEXT("E    Enter 63    /    2026 visitor reconstruction")):
    FString::Printf(TEXT("63   /   River entrance     %.0f m     %s"),(s.here()-s.landing63(0,44)).Size(),s.car.walking?TEXT("Walk to glass doors"):TEXT("Park and press E")),w*.5-181,h*.20+9,mint);
 }
 #include "MetroDutyHUD.inl"
 #include "MetroBikeHUD.inl"
 if(!s.hide&&!s.map&&!s.photo&&!s.aerial&&s.car.walking){
  FMetroScene::LiftTrip nearby;
  if(s.bridgeLift(s.here(),s.lastZ,nearby))
   line(nearby.down?TEXT("E    Lift to sidewalk"):TEXT("E    Lift to footbridge"),w*.5-89.,h*.78,mint,1.15);
 }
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
 #include "MetroTransitMapHUD.inl"
 #include "MetroHallHUD.inl"
 #include "MetroCurbHUD.inl"
 #include "MetroTaxiHUD.inl"
 #include "MetroTimetable.inl"
 if(s.map){
  FCityLayout l(w,h);double k=l.size/710;DrawRect(dark,0,0,w,h);
  DrawTexture(driver->Atlas,l.left,l.top,l.size,l.size,0,0,1,1);
  line(TEXT("SEOUL   /   25 DISTRICTS"),l.left+24*k,l.top+21*k,white,1.44*k);
  line(TEXT("Z   Scooter delivery     Shift+Z   Hongdae B1     Shift+U   Rush hour     D   Drive bus"),l.left+24*k,l.top+49*k,mint,k);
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
  line(TEXT("Shift+M  Metro     I  Landmark"),l.list,l.top+19*k,mint,k*.97);
  line(TEXT("Enter Car  L Walk  K Cafe  G Park  F Roof  U Bus"),l.list,l.top+42*k,gray,k*.79);
  float x=0,y=0;PlayerOwner->GetMousePosition(x,y);int hover=l.pick(P(x,y));
  int selectedSite=(hover>=0&&hover<25)?hover:s.selection;
  if(selectedSite>=0&&selectedSite<25){
   const auto& site=GeoChecks::sites[selectedSite];
   P pin=l.screen(P(site.x,site.y));
   const double labelX=FMath::Clamp(pin.X-107*k,l.left+8*k,l.left+l.size-222*k);
   DrawRect(dark,labelX,pin.Y-37*k,214*k,24*k);
   line(site.name,labelX+8*k,pin.Y-32*k,mint,.93*k);
   DrawRect(dark,pin.X-6*k,pin.Y-6*k,12*k,12*k);
   DrawRect(mint,pin.X-3*k,pin.Y-3*k,6*k,6*k);
  }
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
 if(s.pilotMode!=FMetroScene::PilotMode::Human){
  DrawRect(dark,w*.5-154*f,14*f,308*f,34*f);
  line(FString::Printf(TEXT("PILOT   /   %s     WASD to take over"),*s.pilotStatus.ToUpper()),w*.5-142*f,23*f,mint,.9*f);
 }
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
 #include "MetroFieldHUD.inl"
 if(!s.showKeys)return;
 DrawRect(dark,22*f,22*f,382*f,72*f);
 line(TEXT("SEOUL    /    AFTER DARK"),38*f,31*f,mint,1.14*f);
 FString place=s.current>=0?s.stops[s.current].name:FString(TEXT("Seoul"));
 if(s.notice>0)place=s.msg;
 if(!s.car.walking&&!s.aerial)line(TEXT("Shift+Y   Bikes     Shift+C   Car cameras     ,   Left     .   Right     /   Hazards"),410*f,44*f,white,1.04*f);
 if(!s.car.walking&&!s.aerial&&!s.riding&&!s.job.live())line(TEXT("F7  Yonsei gate      Shift+F7  Gwanghwamun      F8  Visitor drives      Shift+R  Recover on route"),410*f,70*f,mint,1.03*f);
 if(s.cabVisible)line(TEXT("Shift + V   Road view     Backspace   Wipe"),38*f,141*f,white,1.04*f);
 line(place+FString::Printf(TEXT("     %02d km/h"),FMath::RoundToInt(FMath::Abs(s.car.speed)*3.6)),38*f,58*f,white,1.15*f);
 DrawRect(dark,22*f,h-80*f,1030*f,60*f);
 if(s.aerial)line(TEXT("A D  Orbit      W S  Zoom      Up Down  Height      F  Return      Tab  Map      B  Hide"),37*f,h-73*f,white,1.03*f);
 else line(TEXT("WASD / Arrows  Move    Space  Brake    E  Car    F  Aerial    V  Cockpit    Tab  Map    H  Hongdae    R  Reset    B  Hide    N  Sound    J  Light    C  Photo"),37*f,h-73*f,white,1.03*f);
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
