// Replace the shared roof, wall and collision geometry after reading all
// original index-based fixtures. Source tile IDs and stream offsets stay intact.
const GeoChecks::Repair* outlineFor(FIntPoint key,int id)const{
 for(const auto& row:GeoChecks::repairs)
  if(id==row.id&&key.X==row.x&&key.Y==row.y)return &row;
 return nullptr;
}
bool restoreOutline(Block& block,const GeoChecks::Repair& row,StreetNumber& plate){
 if(block.poly.Num()!=row.before)return false;
 for(int j=0;j<row.before;j++){
  if(block.poly[j]!=P(row.old[j].x,row.old[j].y))return false;
 }
 auto pt=[&](int j){return P(row.points[j].x,row.points[j].y);};
 auto moveEdge=[&](int id){
  if(id<0)return id;
  const int n=block.ends[0];
  const P a=block.poly[(id+n-1)%n],d=block.poly[id]-a;
  const P middle=a+d*.5;
  double best=1.e20;int matched=-1;
  for(int j=0,k=row.ends[0]-1;j<row.ends[0];k=j++){
   const P from=pt(k),delta=pt(j)-from;
   const double score=(middle-from-delta*project(middle,from,delta)).SizeSquared()
      +1.-FMath::Abs(d.GetSafeNormal()|delta.GetSafeNormal());
   if(score<best){best=score;matched=j;}
  }
  return matched;
 };
 plate.edge=moveEdge(plate.edge);
 block.addressA=moveEdge(block.addressA);
 block.addressB=moveEdge(block.addressB);
 block.ends.Reset();block.ends.Append(row.ends,row.nr);
 block.poly.Reset();block.lo=block.hi=pt(0);
 for(int j=0;j<row.nv;j++){
  P v=pt(j);block.poly.Add(v);
  block.lo.X=FMath::Min(block.lo.X,v.X);block.lo.Y=FMath::Min(block.lo.Y,v.Y);
  block.hi.X=FMath::Max(block.hi.X,v.X);block.hi.Y=FMath::Max(block.hi.Y,v.Y);
 }
 return true;
}
// Visual Kakao checks resolve layer and street continuity only. Heights are
// clearance estimates above the local DEM, not surveyed measurements.
enum class Passage {OpenStreet,Station,Arcade};
struct StreetSite {int x,y,index,n;double west,north;Passage type;};
inline static constexpr StreetSite reviewedStreetSites[]={
 {-11,9,57,4,-11089.64,9739.32,Passage::OpenStreet},
 {-7,4,677,13,-6620.73,4263.73,Passage::Station},
 {5,0,1072,17,5364.61,433.43,Passage::Arcade},
 {5,-1,2411,30,5436.55,-768.05,Passage::Arcade}
};
const StreetSite* reviewedPassage(FIntPoint key,int i)const{
 for(const auto& record:reviewedStreetSites)
  if(i==record.index&&key.X==record.x&&key.Y==record.y)return &record;
 return nullptr;
}
bool openPassage(const StreetSite& place,Block& block,Bytes& file,int ni,Builder& mesh){
 if(block.poly.Num()!=place.n||block.ends.Num()!=1||
    (block.lo-P(place.west,place.north)).GetAbsMax()>.02||block.usage!=0)return false;
 // A false solid spanning two blocks of Gaebong-ro 3-gil. Keep the index
 // occupied but emit neither its triangles nor a ground-level obstacle.
 if(place.type==Passage::OpenStreet){
  for(int j=0;j<ni;j++)if(!block.poly.IsValidIndex(file.i()))return false;
  block.poly.Reset();block.ends.Reset();block.overStreet=true;return true;
 }
 double base=block.datum;
 for(P p:block.poly)base=FMath::Max(base,terrain(p));
 if(place.type==Passage::Station){
  // Reuse the Line 2 elevated station shell with the actual game footprint.
  const double bottom=base+6.4-block.datum;
  const ElevatedShell hall{place.n,2,block.lo,block.hi,bottom,bottom+4.6};
  block.top=block.datum+hall.upper;
  return buildRaisedShell(mesh,block,hall,file,ni);
 }
 // Gyeongdong and Majang markets have continuous translucent arcade roofs.
 // Render both sides of the existing roof and its rim. There are no walls
 // across the aisles and no speculative columns in the roadway.
 const double underside=base+5.4;
 block.top=underside+.24;
 for(int j=0;j<ni;j+=3){
  int a=file.i(),b=file.i(),c=file.i();
  if(!block.poly.IsValidIndex(a)||!block.poly.IsValidIndex(b)||!block.poly.IsValidIndex(c))return false;
  P p=block.poly[a],q=block.poly[b],r=block.poly[c];
  mesh.ink(0xcbdadb);
  mesh.tri(RoofSkin,pos(p,block.top),pos(q,block.top),pos(r,block.top));
  mesh.ink(0xacbfc3);
  V l=pos(p,underside),m=pos(r,underside),n=pos(q,underside);
  mesh.face(Heritage,l,m,n,n,P(0,0),P(1,1),true);
 }
 mesh.ink(place.y==0?0x99504a:0x98a2a7);
 for(int j=0,k=place.n-1;j<place.n;k=j++){
  P a=block.poly[k],b=block.poly[j],side=b-a;
  if(side.Size()>.035)mesh.beam(Heritage,(a+b)*.5,side.GetSafeNormal(),underside-.04,side.Size()+.03,.18,.32);
 }
 mesh.color=FColor::White;block.overStreet=true;
 return true;
}
bool groundingTest(){
 // Dedicated packaged-game test. Build one tile at a time, using the normal loader.
 auto loadOne=[&](FIntPoint key){
  if(tiles.Contains(key))return true;
  for(auto& entry:tiles)entry.Value.clear();
  tiles.Empty();
  return build(key);
 };
 for(const auto& row:GeoChecks::repairs){
  FIntPoint key(row.x,row.y);
  UE_LOG(LogTemp,Display,TEXT("OUTLINE_CHECK %d %d %d"),row.x,row.y,row.id);
  if(!loadOne(key))return false;
  const auto& blocks=tiles.FindChecked(key).blocks;
  if(!blocks.IsValidIndex(row.id))return false;
  const Block& b=blocks[row.id];
  if(b.poly.Num()!=row.nv||b.ends.Num()!=row.nr)return false;
  for(int j=0;j<row.nv;j++)if(b.poly[j]!=P(row.points[j].x,row.points[j].y))return false;
  for(int j=0;j<row.ni;j+=3){
   P a=b.poly[row.roof[j]],d=b.poly[row.roof[j+1]],e=b.poly[row.roof[j+2]];
   if(FMath::Abs(cross(d-a,e-a))>1.e-6&&!b.hit((a+d+e)/3.,0.))return false;
  }
 }
 for(const auto& row:reviewedStreetSites){
  FIntPoint key(row.x,row.y);
  UE_LOG(LogTemp,Display,TEXT("PASSAGE_CHECK %d %d %d"),row.x,row.y,row.index);
  if(!loadOne(key))return false;
  const auto& tile=tiles.FindChecked(key);
  if(!tile.blocks.IsValidIndex(row.index))return false;
  const Block& b=tile.blocks[row.index];
  if(!b.overStreet||b.poly.IsEmpty()!=(row.type==Passage::OpenStreet))return false;
  for(const auto& bin:tile.boundsIndex)if(bin.Value.Contains(row.index))return false;
  if(!b.poly.IsEmpty()&&b.top-b.datum<5.5)return false;
 }
 for(int i=0;i<25;i++){
  auto& visit=tours[i];const auto& pin=GeoChecks::sites[i];
  UE_LOG(LogTemp,Display,TEXT("SITE_CHECK %d %s"),i,pin.name);
  if(!loadOne(visit.key))return false;
  const auto& blocks=tiles.FindChecked(visit.key).blocks;
  if(!blocks.IsValidIndex(visit.index)||!blocks[visit.index].hit(P(pin.x,pin.y),0.))return false;
  const auto& site=blocks[visit.index];
  if(!beforePlaces&&(!site.civicCap||site.districtModel!=i||!site.plantFitted||
     tiles.FindChecked(visit.key).featuredBlock!=visit.index))return false;
 }
 return true;
}
