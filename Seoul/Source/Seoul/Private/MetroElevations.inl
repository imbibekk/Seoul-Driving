// The reviewed heights apply to the original parcel, its oriented middle-
// distance box, and the skyline whenever a building crosses the 39 m cut.
bool elevationReview(Block& block,FIntPoint key,int index,int kind,double& metres)const{
 if(beforePlaces)return true;
 for(const auto& row:SeoulHeights::fixes){
  if(row.id!=index||row.tx!=key.X||row.ty!=key.Y)continue;
  if(row.kind!=kind||row.n!=block.poly.Num()||block.reported!=row.levels||
     (P(row.x0,row.y0)-block.lo).GetAbsMax()>.024||(P(row.x1,row.y1)-block.hi).GetAbsMax()>.024||
     FMath::Abs(metres-row.before)>.02||block.districtModel>=0){
   UE_LOG(LogTemp,Error,TEXT("ELEVATION_MISMATCH %d_%d %d height=%.2f levels=%d vertices=%d"),key.X,key.Y,index,metres,block.reported,block.poly.Num());
   return false;
  }
  metres=row.after;break;
 }
 return true;
}
bool checkedSkyline(){
 if(beforePlaces)return true;
 for(const auto& r:SeoulHeights::fixes){
  if(r.before<=39.&&r.after<=39.)continue;
  P centre((r.x0+r.x1)*.5,(r.y0+r.y1)*.5);
  double w=r.x1-r.x0,h=r.y1-r.y0;
  auto& list=towers.FindOrAdd(cell(centre));int prior=0;
  for(int k=list.Num()-1;k>=0;--k){
   const auto& tower=list[k];
   if((tower.p-centre).GetAbsMax()>.023||FMath::Abs(tower.h-r.before)>.02)continue;
   if(FMath::Abs(tower.w-w)>.025||FMath::Abs(tower.d-h)>.025)return false;
   list.RemoveAt(k);prior++;
  }
  if(prior!=int(r.before>39.)){
   UE_LOG(LogTemp,Error,TEXT("ELEVATION_FAR_MISMATCH %d_%d %d count=%d"),r.tx,r.ty,r.id,prior);return false;
  }
  if(r.after>39.)list.Add(DistantTower{centre,0.,w,h,r.after});
 }
 return true;
}
double boxRise(P p,double source)const{
 if(!beforePlaces)for(const auto& r:SeoulHeights::fixes){
  if(FMath::Abs(p.X-r.cx)<.003&&FMath::Abs(p.Y-r.cy)<.003&&FMath::Abs(source-r.before)<.005)return r.after;
 }
 return source;
}
void restoredBox(Builder& b,FIntPoint key){
 if(beforePlaces)return;
 for(const auto& r:SeoulHeights::fixes)if(r.before<3.5&&r.after>=3.5&&r.tx==key.X&&r.ty==key.Y){
  const P p((r.x0+r.x1)*.5,(r.y0+r.y1)*.5);
  b.ink(0x978e82);b.box(Heritage,p,terrain(p)-1.,(r.x1-r.x0)*.84,(r.y1-r.y0)*.84,r.after+1.);b.color=FColor::White;
 }
}

