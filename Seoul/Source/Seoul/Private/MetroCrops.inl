// Roadview, June 2026. Low crop houses, steel hoops and mesh on both
// sides of the approach in Yeomgok. Placement and height from the
// registered buildings. The frame pitch, coating and ridge are estimates.
static bool cropSite(FIntPoint key,int index){
 return key==FIntPoint(6,12)&&((index>=391&&index<=403)||index==406||index==415||index==416);
}
bool cropHouses(Builder& b,Block& block,int index)const{
 const auto saved=b.color;
 auto bound=[&](double x0,double y0,double x1,double y1){
  if((block.lo-P(x0,y0)).GetAbsMax()>.018||(block.hi-P(x1,y1)).GetAbsMax()>.018)return false;
  block.poly.Reset();block.ends.Reset();return true;
 };
 auto ring=[&](std::initializer_list<P> points){
  for(P point:points)block.poly.Add(point);
  block.ends.Add(block.poly.Num());
 };
 auto band=[&](double cropX0,double cropY0,double cropX1,double cropY1,double cropX2,double cropY2,double cropX3,double cropY3,double z0,double z1){
  const P a(cropX0,cropY0),c(cropX1,cropY1),d(cropX3,cropY3),e(cropX2,cropY2);
  auto point=[&](P v,double height){return pos(v,terrain(v)+height);};
  auto panel=[&](V l,V r,V q,V v,bool top){
   if((r-l).SizeSquared()>.00001)b.face(Heritage,l,r,q,v,P(0.,0.),P(1.,1.),false,top);
   else b.face(Heritage,q,v,l,r,P(0.,0.),P(1.,1.),false,top);
  };
  b.ink(index%3==0?0x768988:index%3==1?0x99a9a6:0x809699);
  V earlyLeft=point(a,z0),last=point(c,z0),at=point(e,z1),lateRight=point(d,z1);
  panel(earlyLeft,last,lateRight,at,true);
  // Both end panels reach the ground even where the road trims the
  // corners of the glasshouse. The world-space ridge stays continuous.
  b.ink(0x728482);
  panel(at,earlyLeft,point(a,-.27),point(e,-.27),false);
  panel(last,lateRight,point(d,-.27),point(c,-.27),false);
  if(FMath::Abs(z0-1.86)<.01)panel(earlyLeft,last,point(c,-.23),point(a,-.23),false);
  if(FMath::Abs(z1-1.86)<.01)panel(lateRight,at,point(e,-.23),point(d,-.23),false);
  b.ink(0xb9beb4);
  const int count=FMath::Clamp(FMath::RoundToInt((block.hi.X-block.lo.X)/3.3),3,25);
  for(int j=0;j<=count;++j){
   double x=block.lo.X+(block.hi.X-block.lo.X)*j/count;
   if(x<FMath::Max(cropX0,cropX2)||x>FMath::Min(cropX1,cropX3)||cropX1-cropX0<.001||cropX3-cropX2<.001)continue;
   V hereA=FMath::Lerp(earlyLeft,last,(x-cropX0)/(cropX1-cropX0));
   V hereB=FMath::Lerp(at,lateRight,(x-cropX2)/(cropX3-cropX2));
   railBeam(b,MetalTint,hereA,hereB,.037,.049);
  }
  for(auto line:{TPair<V,V>(earlyLeft,at),TPair<V,V>(last,lateRight)})
   railBeam(b,MetalTint,line.Key,line.Value,.063,.058);
  if(z0>=3.19)railBeam(b,MetalTint,earlyLeft,last,.061,.058);
 };
 switch(index){
  #include "MetroFarmData.inl"
  default:return false;
 }
 b.color=saved;
 return block.poly.Num()>=3&&block.ends.Num()>=1;
}
