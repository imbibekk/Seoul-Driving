// Wall bases, tree grilles and entrance aprons use the triangulated public
// ground. The underlying terrain survey, roof elevations and lanes stay fixed.
struct GroundStats {
 int tiles=0,foundations=0,lowered=0,dated=0,trees=0,pits=0;
 int corrected=0,shops=0,structured=0,green=0;
 int recovered=0,obstructed=0,pruned=0;
 double maximum=0.;
} gradeStats;
bool verifyGrade=false,gradeSound=true;
TArray<float> sampledTrunks,sampledLanes;
bool saveGradeSamples(){
 auto write=[](const TArray<float>& data,const TCHAR* name){
  auto file=FPaths::ProjectSavedDir()/name;
  return FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(data.GetData()),data.Num()*sizeof(float)),*file);
 };
 return write(sampledTrunks,TEXT("TreeOrigins.bin"))&&write(sampledLanes,TEXT("TreeLanes.bin"))
  &&write(sampledPlacement,TEXT("TreePlacements.bin"));
}
int wellsDrawn=0;
void seatWall(P a,P d,double& az,double& dz){
 auto grade=[&](double x,double y){return publicLevel(P(x,y));};
 double extra=SeoulGrade::embed(a.X,a.Y,d.X,d.Y,az,dz,grade);
 az-=extra;dz-=extra;
 if(!verifyGrade)return;
 ++gradeStats.foundations;
 if(extra>1.e-6){
  ++gradeStats.lowered;gradeStats.maximum=FMath::Max(gradeStats.maximum,extra);
  // Approximate independent revisit at 50 cm intervals as a regression guard.
  int n=FMath::Max(1,FMath::CeilToInt((d-a).Size()*2.));
  for(int i=0;i<=n;i++){
   double f=double(i)/n;
   if(FMath::Lerp(az,dz,f)+.08>publicLevel(a+(d-a)*f))gradeSound=false;
  }
 }
}
void makeTreeBeds(Tile& t,const FootwayTile& footways){
 if(footways.cover.IsEmpty())return;
 auto kind=[&](P at){
  P d=at-t.origin;
  int x=FMath::FloorToInt(d.X)+12,y=FMath::FloorToInt(d.Y)+12;
  if(x<12||x>=1012||y<12||y>=1012)return 0;
  const FColor& sample=footways.cover[1024*y+x];
  if(sample.A||sample.B)return 0;
  return sample.G?2:sample.R?1:0;
 };
 for(int i=0;i<t.streetTrees;i++){
  P p=t.boughs[i].at;
  int material=kind(p);
  if(!material||t.type(p)!=0||siteObstacle(p,.93)||courtClearing(p)||districtClear(p))continue;
  double best=4.7;
  P u=P::ZeroVector;
  auto lo=t.bin(p-P(5.,5.)),hi=t.bin(p+P(5.,5.));
  for(int bx=lo.X;bx<=hi.X;bx++)for(int by=lo.Y;by<=hi.Y;by++){
   if(const auto* list=t.vehicleBins.Find(FIntPoint(bx,by)))for(int k:*list){
    const auto& r=t.roads[k];P d=r.b-r.a;
    double x=project(p,r.a,d);
    double margin=(p-r.a-d*x).Size()-r.w;
    if(margin<best){best=margin;u=d.GetSafeNormal();}
   }
  }
  if(u.IsNearlyZero()||best<.94||!pulseClear(t,p,.94))continue;
  P v(-u.Y,u.X);
  bool valid=true;
  const double z=publicLevel(p);
  for(double x:{-.61,0.,.61})for(double y:{-.61,0.,.61}){
   P q=p+u*x+v*y;
   if(!kind(q)||t.type(q)!=0||FMath::Abs(publicLevel(q)-z)>.138)valid=false;
  }
  if(!valid)continue;
  // Reject paths and crossings, including paths raised over a planting mask.
  if(const auto* ids=t.pathBins.Find(t.bin(p)))for(int k:*ids){
   const auto& r=t.roads[k];P d=r.b-r.a;
   if((p-r.a-d*project(p,r.a,d)).Size()<r.w+.94){valid=false;break;}
  }
  for(const auto& mark:t.cityMarks){
   P d=p-mark.p;
   if(FMath::Abs(d|mark.u)<mark.length*.5+1.&&FMath::Abs(cross(d,mark.u))<mark.width*.5+1.){valid=false;break;}
  }
  if(!valid)continue;
  if(const auto* ids=t.boundsIndex.Find(t.bin(p)))for(int k:*ids)if(t.blocks[k].hit(p,.94)){valid=false;break;}
  for(const auto& bed:t.beds)if((bed.p-p).SizeSquared()<3.24){valid=false;break;}
  if(!valid)continue;
  const auto& tree=t.boughs[i];
  double radius=.571*tree.span;
  if(tree.species!=5&&radius>.532)continue;
  t.beds.Add({p,u,material==2,tree.species==5,radius});
 }
}
void treeGrilles(Builder& b,const Tile& t,P eye){
 for(const auto& bed:t.beds){
  P p=bed.p,u=bed.u,v(-u.Y,u.X);
  double distance=(p-eye).SizeSquared();
  if(distance>102.*102.)continue;
  ++wellsDrawn;
  auto plate=[&](uint32 colour,double x,double y,double width,double length,double lift){
   auto at=[&](double a,double d){
    P q=p+u*(x+width*a)+v*(y+length*d);return pos(q,publicLevel(q)+lift);
   };
   b.ink(colour);
   b.face(Heritage,at(-.5,-.5),at(.5,-.5),at(.5,.5),at(-.5,.5),P(0,0),P(1,1),false,true);
  };
  // Inset in the surveyed walk area only. The metalwork is an interpretation.
  if(bed.pine)plate(0x3f342b,0,0,1.15,1.15,.018);
  for(int sign:{-1,1}){
   double s=sign;
   plate(bed.stone?0xaaa8a0:0x827164,0,.569*s,1.205,.083,.033);
   plate(bed.stone?0xaaa8a0:0x827164,.569*s,0,.083,1.049,.033);
   if(!bed.pine)continue;
   plate(0x343838,0,.504*s,1.064,.048,.041);
   plate(0x343838,.504*s,0,.048,.968,.041);
  }
  if(!bed.pine){
   // These mesh families already include their own circular cast-iron grates.
   // Cut the surrounding stone in four quarters, leaving the metal visible.
   for(int k=0;k<32;k++){
    auto corner=[&](int j,bool inner){
     double a=2.*UE_DOUBLE_PI*j/32.;P axis=u*FMath::Cos(a)+v*FMath::Sin(a);
     double len=inner?bed.radius+.003:.53/FMath::Max(FMath::Abs(FMath::Cos(a)),FMath::Abs(FMath::Sin(a)));
     auto q=p+axis*len;return pos(q,publicLevel(q)+.021);
    };
    b.ink((bed.stone?0x948f85:0x796458)-(k/8%2)*0x050404);
    b.face(Heritage,corner(k,true),corner(k,false),corner(k+1,false),corner(k+1,true),P(0,0),P(1,1),false,true);
   }
   continue;
  }
  if(distance>74.*74.)continue;
  for(int i=-6;i<=6;i++){
   double x=.0775*i,slot=FMath::Sqrt(FMath::Max(0.,.0576-x*x));
   double span=.502-slot;
   for(int sign:{-1,1})plate(0x505653,x,(slot+span*.5)*sign,.033,span,.036);
  }
  for(double side:{-.34,.34})plate(0x444948,0,side,.96,.031,.044);
 }
 b.color=FColor::White;
}
bool auditStreetLevel(){
 testedLamp=omittedSideLamp=omittedLowerLamp=0;
 verifyGrade=true;int towns=0,entrySeen=0,catalogue=0,above=0,unplaced=0,surveyFloors=0,venues=0;
 for(FIntPoint key:available){
  for(auto& pair:tiles)pair.Value.clear();
  tiles.Empty();
  if(!build(key)){
   UE_LOG(LogTemp,Error,TEXT("PUBLIC_FIT_TILE_BAD %d %d"),key.X,key.Y);return false;
  }
  ++gradeStats.tiles;
  const auto& t=tiles.FindChecked(key);
  for(const auto& r:t.roads)if(!r.foot){
   sampledLanes.Append({float(r.a.X),float(r.a.Y),float(r.b.X),float(r.b.Y),float(r.w),
    float(r.za),float(r.zb),float(r.bridge),float(r.grade),float(r.count)});
  }
  if(namsanActive&&key.Y==9&&(key.X==-6||key.X==-7)){
   for(int id:{1595,1596,1618,2216,76}){
    if((id==2216||id==76)!=(key.X==-7))continue;
    if(!t.blocks.IsValidIndex(id)||t.blocks[id].poly.Num()||!t.blocks[id].overStreet)return false;
    UE_LOG(LogTemp,Display,TEXT("CHANNEL_OPEN tile=%d_%d record=%d"),key.X,key.Y,id);
   }
  }
  gradeStats.pits+=t.beds.Num();gradeStats.trees+=t.streetTrees;
  int known=0,retail=0;
  for(const auto& x:t.blocks){
   if(x.special==4)++venues;
   if(x.districtModel>=0)++towns;
   if(x.yearStamp)++known;
   if(x.structure!=3)++gradeStats.structured;
   if(x.districtModel>=0&&x.civicCap)++entrySeen;
  }
  for(const auto& sign:t.signs)if(sign.level>0&&!sign.coffee){
   ++catalogue;
   if(!sign.fit.fits()){++unplaced;continue;}
   if(sign.fit.ceiling>sign.top-.09||sign.fit.sill<publicLevel(sign.p+P(sign.axis.Y,-sign.axis.X)*.164)-.01)return false;
   if(sign.fit.measured)++surveyFloors;
   if(sign.level==1)++retail;else ++above;
  }
  gradeStats.dated+=known;gradeStats.shops+=retail;
  if(t.beds.Num()>t.streetTrees||t.streetTrees>t.boughs.Num()||!gradeSound)return false;
  UE_LOG(LogTemp,Display,TEXT("PUBLIC_FIT_TILE %d %d %d %d %d %d %d"),key.X,key.Y,t.blocks.Num(),known,retail,t.streetTrees,t.beds.Num());
 }
 if(venues!=UE_ARRAY_COUNT(SeoulVenues::sites)||gradeStats.shops+above+unplaced!=catalogue||!surveyFloors){
  UE_LOG(LogTemp,Error,TEXT("SHOP_FIT_BAD sites=%d lower=%d upper=%d rejected=%d total=%d floors=%d"),venues,gradeStats.shops,above,unplaced,catalogue,surveyFloors);
  return false;
 }
 UE_LOG(LogTemp,Display,TEXT("SHOP_FIT_OK venues=%d street=%d upper=%d held=%d reported=%d input=%d"),venues,gradeStats.shops,above,unplaced,surveyFloors,catalogue);
 if(namsanActive){
  UE_LOG(LogTemp,Display,TEXT("PAINT_SEATING marks=%d snapped=%d vertices=%d projected=%d partial=%d outside=%d standoff_cm=%.3f,%.3f"),
   paintStats.marks,paintStats.snapped,paintStats.corners,paintStats.projected,paintStats.onOutside,paintStats.uncovered,
   paintStats.low,paintStats.high);
  if(!paintStats.projected||paintStats.low<1.23||paintStats.high>1.25||paintStats.projected>paintStats.corners)return false;
 }
 if(treeChecks){
  UE_LOG(LogTemp,Display,TEXT("AVENUE_SURVEY source=%d read=%d recovered=%d obstructed=%d pruned=%d"),
   treeOrigins,sampledTrunks.Num()/10,gradeStats.recovered,gradeStats.obstructed,gradeStats.pruned);
  const int inputs=treeOrigins+gradeStats.recovered;
  if(treeApplied!=treeChecks||sampledTrunks.Num()!=10*inputs||inputs-treeHeld-gradeStats.obstructed!=gradeStats.trees||
     sampledPlacement.Num()!=11*gradeStats.trees){
   UE_LOG(LogTemp,Error,TEXT("AVENUE_MISMATCH rules=%d/%d sources=%d/%d held=%d visible=%d placed=%d"),treeApplied,treeChecks,sampledTrunks.Num()/10,inputs,treeHeld,gradeStats.trees,sampledPlacement.Num()/11);
   saveGradeSamples();return false;
  }
  UE_LOG(LogTemp,Display,TEXT("AVENUE_OK rules=%d omitted=%d visible=%d"),treeApplied,treeHeld,gradeStats.trees);
 }
 if(!saveGradeSamples()||towns!=25||entrySeen!=25||!gradeStats.pits||!gradeStats.lowered||!gradeStats.dated||!gradeStats.trees)return false;
 UE_LOG(LogTemp,Display,TEXT("DECK_LIGHTS checked=%d at_lane=%d below=%d"),testedLamp,omittedSideLamp,omittedLowerLamp);
 UE_LOG(LogTemp,Display,TEXT("PUBLIC_FIT_OK tiles=%d walls=%d supported=%d max=%.3f dated=%d material=%d retail=%d trees=%d seated=%d wells=%d green=%d"),
  gradeStats.tiles,gradeStats.foundations,gradeStats.lowered,gradeStats.maximum,gradeStats.dated,gradeStats.structured,
  gradeStats.shops,gradeStats.trees,gradeStats.corrected,gradeStats.pits,gradeStats.green);
 return true;
}
