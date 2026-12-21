// The stop classification comes from both editions of the city inventory.
// Matched local sections follow the mapped platform. The remainder use
// estimated dimensions and the curb on the same street. Furniture is modeled.
bool withinRefuge(P p,const StopMarker& site,double margin=0.)const{
 P d=p-site.centre;
 return FMath::Abs(d|site.axis)<site.along+margin&&FMath::Abs((d|site.normal)-.58)<site.across+margin;
}
double platformFloor(P p,double ground)const{
 for(const auto& site:localStops)if(site.island&&withinRefuge(p,site)){
  double h=terrain(p)+.29;
  if(FMath::Abs(h-ground)<.39)return FMath::Max(h,ground);
 }
 return ground;
}
bool islandOverlap(P p,double r,P dir)const{
 for(const auto& site:localStops)if(site.island){
  P d=p-site.centre;
  if(d.SizeSquared()>15.*15.)continue;
  if(dir.IsNearlyZero()){if(withinRefuge(p,site,r))return true;continue;}
  // The platform's two axes alone enclose extra triangles at a diagonal.
  // Include both axes of the turning vehicle as well. Keep the complete
  // platform and its furniture fixed and retain the vehicle's safety width.
  const SeoulFlow::Body platform{xy(site.centre+site.normal*.58),xy(site.axis),site.along,site.across};
  const SeoulFlow::Body body{xy(p),xy(dir.GetSafeNormal()),r,1.07};
  if(platform.gap(body)<0.)return true;
 }
 return false;
}
void buildIsland(Builder& b,P p,P u,P v,double along,double across){
 auto lateral=[&](double y){return .58+(y-.58)*across/1.53;};
 auto at=[&](double x,double y,double h){P a=p+u*(x*along/8.5)+v*lateral(y);return pos(a,terrain(a)+.29+h);};
 for(int i=0;i<34;i++){
  double x=-8.5+.5*i;
  auto strip=[&](int m,int tint,double a,double d,double h){
   b.ink(tint);
   b.face(m,at(x,a,h),at(x+.5,a,h),at(x+.5,d,h),at(x,d,h),P(0,0),P(1,1),false,true);
  };
  strip(CivicStone,0xaaa79c,-.95,2.11,0);
  strip(CivicStone,0xd9d4be,1.92,2.11,.007);
  strip(Heritage,0xe2b337,1.562,1.865,.012);
  strip(Heritage,0x7e7a72,1.548,1.559,.013);
  if(i%2==0)strip(Heritage,0xffcf51,1.91,2.07,.011);
  for(double y:{-.95,2.11}){
   b.ink(0x918f86);b.face(Heritage,at(x,y,0),at(x+.5,y,0),at(x+.5,y,-.34),at(x,y,-.34));
  }
  if(i%3==0){
   b.ink(0x59636c);
   b.beam(MetalTint,p+u*(x*along/8.5)+v*lateral(-.812),u,at(x,-.812,-.04).Z,.064,.066,1.16);
   if(i)for(double h:{.38,.71,1.06}){
    V a=at(x-1.5,-.812,h),d=at(x,-.812,h);
    b.face(MetalTint,a,d,d+V(0,0,.057),a+V(0,0,.057));
   }
  }
 }
 for(double x:{-8.5,8.5}){
  b.face(Heritage,at(x,-.95,0.),at(x,2.11,0.),at(x,2.11,-.34),at(x,-.95,-.34));
 }
 b.color=FColor::White;
}
