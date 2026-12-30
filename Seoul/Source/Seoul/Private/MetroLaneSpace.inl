// Supplement StreetScan's fitted driving line with the nominal centres of
// *all* represented lanes, from the median to the kerb. These samples can
// include a stop pocket, bus lane or a documented merge. Never make a turn
// legal or erase a structure on the strength of this screen alone.
bool laneSpace=false,alleyWidths=false;
// Optional cross section record. Little endian int link, int row count,
// double length in metres, then 79 one-byte clearance values per row.
// Intervals use their midpoints. Column 39 is the longitudinal centre line.
TArray<uint8> alleySamples;
bool measureAlley(int id,int region){
 const auto& e=network.links[id];
 const int steps=FMath::Max(1,FMath::CeilToInt(e.len/.32));
 int header[]={id,steps};
 alleySamples.Append(reinterpret_cast<const uint8*>(header),sizeof(header));
 alleySamples.Append(reinterpret_cast<const uint8*>(&e.len),sizeof(e.len));
 ++laneSpaceTrips;++laneSpaceDistricts[region];laneSpaceMetres+=e.len;
 const auto n=network.dir(id).right();
 for(int j=0;j<steps;++j){
  const double s=(j+.5)*e.len/steps;
  const auto base=network.laneAt(id,s);
  if(!available.Contains(cell(pt(base)))||!pilotStream(pt(base)))return false;
  for(int k=-39;k<=39;k++){
   const P p=pt(base+n*(k*.05));
   const double z=motorHeight(p,id,network.zAt(id,s))+.137;
   const bool upper=spanGround.approach(id)&&z>terrain(p)+.61;
   uint8 score=0;
   for(double radius:{.92,1.,1.16,1.35}){
    if(FMath::Abs(k)*.05+radius>.5*e.width||!roadClear(p,radius,z,upper))break;
    ++score;
   }
   alleySamples.Add(score);++bendPoses;
  }
 }
 return true;
}
int laneSpaceRuns=0,laneSpaceTrips=0,laneSpaceTight=0;
int laneSpaceDistricts[25]={};
double laneSpaceMetres=0.,laneSpaceTightM=0.;
void scanLaneSpace(int id,int region){
 const auto& e=network.links[id];
 const bool one=(e.flags&8)!=0;
 const int count=one?FMath::Min(e.lanes,int(e.width/2.77)):
                     FMath::Min(e.lanes/2,int(e.width/5.75));
 if(count<2)return;
 const int intervals=FMath::Max(1,FMath::CeilToInt(e.len/.235));
 const double spacingM=e.len/intervals;
 const auto u=network.dir(id),n=u.right();
 constexpr double radius=.92;
 for(int lane=0;lane<count;lane++){
  ++laneSpaceTrips;++laneSpaceDistricts[region];laneSpaceMetres+=e.len;
  const double desired=one?e.width*((lane+.5)/count-.5):e.width*(lane+.5)/(2*count);
  const double shift=desired-network.lateral(id);
  int runStart=-1,block=-1;
  FIntPoint tile(0,0);
  P spot(0.,0.);
  double contact=0.;
  const TCHAR* lastReason=TEXT("");
  const auto closeRun=[&](int j){
   if(runStart<0)return;
   ++laneSpaceRuns;laneSpaceTightM+=spacingM*(j-runStart);
   bendRows+=FString::Printf(TEXT("%d,%llu,%d,%d,%d,%d,%.2f,%.3f,%.3f,%.3f,%s,%d,%d,%d,%.3f,%.3f,%.3f,%s\n"),
      id,uint64(e.way),region,int(e.flags),lane+1,count,e.width,runStart*spacingM,j*spacingM,(j-runStart)*spacingM,lastReason,
      tile.X,tile.Y,block,spot.X,spot.Y,contact,*stops[region].name);
   runStart=-1;
  };
  for(int j=0;j<intervals;++j){
   const double s=spacingM*(j+.5);
   const auto at=network.laneAt(id,s)+n*shift;
   const P p=pt(at);
   ++bendPoses;
   if(!available.Contains(cell(p))||!pilotStream(p)){++bendFailures;closeRun(j);return;}
   const double z=motorHeight(p,id,network.zAt(id,s))+.137;
   const bool upper=(e.flags&2)||(spanGround.approach(id)&&z>terrain(p)+.61);
   if(roadClear(p,radius,z,upper)){closeRun(j);continue;}
   ++laneSpaceTight;
   if(runStart>=0)continue;
   runStart=j;contact=z;spot=p;tile=cell(p);block=-1;
   lastReason=TEXT("fixture");
   if(edgeHit(p,radius,z))lastReason=TEXT("barrier");
   else if(bridgeSolid(p,radius,z)||hitsColumn(p,radius))lastReason=TEXT("column");
   else if(railwayHit(p,radius,z))lastReason=TEXT("rail");
   else if(!upper&&trunkHit(p,radius))lastReason=TEXT("tree");
   else if(!upper&&tiles.Contains(tile)&&tiles.FindChecked(tile).type(p)==2)lastReason=TEXT("water");
   else if(free(p,radius,upper,z))lastReason=TEXT("level");
   else for(const auto& item:tiles){
    if(!upper&&blockedByCar(item.Value,p,radius))lastReason=TEXT("parked");
    if(const auto* list=item.Value.boundsIndex.Find(item.Value.bin(p)))for(int b:*list){
     const auto& site=item.Value.blocks[b];
     if(site.special==2||!site.hit(p,radius,upper))continue;
     block=b;tile=item.Key;lastReason=TEXT("frontage");break;
    }
    if(block>=0)break;
   }
  }
  closeRun(intervals);
 }
}
bool reportLaneSpace(){
 if(!FFileHelper::SaveStringToFile(bendRows,*(review/TEXT("LaneSpace.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))return false;
 int regionsSeen=0;
 for(int count:laneSpaceDistricts)regionsSeen+=int(count!=0);
 UE_LOG(LogTemp,Display,TEXT("LANE_SPACE_RESULT districts=%d lanes=%d samples=%d m=%.3f hits=%d occupied=%.3f spans=%d missing=%d"),
  regionsSeen,laneSpaceTrips,bendPoses,laneSpaceMetres,laneSpaceTight,laneSpaceTightM,laneSpaceRuns,bendFailures);
 return regionsSeen==25&&bendFailures==0;
}
