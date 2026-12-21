// Barrier runs stop short of the columns. Render and collision share the
// surveyed plan. Do not extend these to the rest of Line 2 automatically.
bool seongsuRailHit(P p,double radius)const{
 if(!samilActive||FMath::Abs(p.X-6717.)>58.+radius||FMath::Abs(p.Y-3177.)>26.+radius)return false;
 for(const auto& run:SeoulSeongsu::barriers){
  for(int j=1;j<int(UE_ARRAY_COUNT(run));++j){
   const P a(run[j-1].x,run[j-1].y),delta=P(run[j].x,run[j].y)-a;
   const double t=FMath::Clamp(((p-a)|delta)/delta.SizeSquared(),0.,1.);
   if((p-a-delta*t).SizeSquared()<FMath::Square(radius+.061))return true;
  }
 }
 return false;
}
void seongsuFence(Builder& spec){
 const V vertical(0.,0.,1.);
 for(const auto& run:SeoulSeongsu::barriers){
  V prev=V::ZeroVector;
  int j=0;
  for(auto xy:run){
   const P p(xy.x,xy.y);
   V herePost=pos(p,terrain(p)+.125);
   const P u=P(run[1].x-run[0].x,run[1].y-run[0].y).GetSafeNormal();
   spec.ink(0x232829);
   spec.beam(Heritage,p,u,herePost.Z-.226,.086,.082,1.01);
   spec.beam(Heritage,p,u,herePost.Z-.04,.152,.147,.14);
   if(j%4==0){
    spec.ink(0xffbe29);spec.beam(Heritage,p,u,herePost.Z+.619,.09,.088,.082);
   }
   if(j){
    spec.ink(0x272e32);
    for(double h:{.748,.349})shelterStrut(spec,prev+vertical*h,herePost+vertical*h,.055,.065,vertical,Heritage);
    for(double k:{.26,.50,.74}){
     const V pt=FMath::Lerp(prev,herePost,k);
     spec.beam(Heritage,P(pt.X,pt.Y),u,pt.Z+.35,.033,.039,.389);
    }
   }
   prev=herePost;++j;
  }
 }
}
bool seongsuReview(){
 if(!pilotStream(P(6718.,3177.)))return false;
 int protectedCount=0,openCount=0;
 for(const auto& run:SeoulSeongsu::barriers){
  for(int i=1;i<int(UE_ARRAY_COUNT(run));++i){
   const P a(run[i-1].x,run[i-1].y),b2(run[i].x,run[i].y);
   for(double f:{0.,.5,1.}){
    const P at=FMath::Lerp(a,b2,f);
    if(!seongsuRailHit(at,.03)||free(at,.03))return false;
    ++protectedCount;
   }
  }
 }
 for(auto xy:SeoulSeongsu::innerLanes){
  const P at(xy.x,xy.y);
  if(seongsuRailHit(at,1.28)||!roadClear(at,1.,terrain(at)+.137,false)){
   UE_LOG(LogTemp,Error,TEXT("SEONGSU_CLEARANCE_FAIL %.2f %.2f"),at.X,at.Y);return false;
  }
  ++openCount;
 }
 UE_LOG(LogTemp,Display,TEXT("SEONGSU_RAIL verified_fence=%d open_lanes=%d"),protectedCount,openCount);
 return protectedCount==288&&openCount==102;
}
