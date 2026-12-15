// Rotated stone platforms, gate passages and rank markers in local metres.
struct CourtBase{int tx,ty,slot,levels;double x,y,ux,uy,a,b,cx,cy;};
static constexpr CourtBase courtsAt[]={
#include "MetroPalaceGround.inl"
};
bool courtFloor(P point,double radius,double* floorOut=nullptr)const{
 if(earlierPalace||point.GetAbsMax()>1700.)return true;
 for(auto& q:courtsAt){
  P delta=point-P(q.x,q.y);
  if(delta.GetAbsMax()>99.)continue;
  double across=FMath::Abs(delta.X*q.ux+delta.Y*q.uy),along=delta.Y*q.ux-delta.X*q.uy;
  double d=FMath::Abs(along)-q.b;
  bool portal=q.levels==0,high=q.levels==2,principal=q.slot==1335;
  double side=high?4.05:0.;
  if(high&&FMath::Abs(across-6.35)<.42+radius&&along>0){
   double j=FMath::RoundToDouble((d-8.)/4.12);
   if(j>=0&&j<12&&q.b+8.+4.12*j<(principal?78.:63.)&&FMath::Abs(d-8.-4.12*j)<.36+radius)return false;
  }
  if(across>q.a+side+.32+radius||d>side+2.24+radius){
   if(principal&&floorOut&&along<83.5&&along>20.5&&across<4.68)*floorOut=across<1.56?.236:.188;
   continue;
  }
  double baseZ=terrain(P(q.cx,q.cy));
  if(portal){
   if(floorOut&&across<q.a&&d<=0)*floorOut=baseZ+.42;
   continue;
  }
  if(across<3.82-radius){
   double top=high?3.1:1.48;
   if(high&&d>1.625)top=d<3.865?1.53+1.57*FMath::CeilToDouble((3.865-d)/.32)/7.:1.53;
   if(d>side)top=(high?-.02:-.12)+(high?1.55:1.6)*FMath::CeilToDouble((side+2.24-d)/.32)/7.;
   if(d<=side+2.24){
    if(radius>.52)return false;
    if(floorOut)*floorOut=baseZ+top;
   }
  }else if((d<side+.2+radius&&across<q.a+side+.2+radius)||(d<side+2.24+radius&&across<3.85+radius))return false;
 }
 return true;
}
bool gatePass(FIntPoint key,int slot,P point,double radius)const{
 if(radius>.5)return false;
 for(auto& q:courtsAt)if(q.levels==0&&q.slot==slot&&key==FIntPoint(q.tx,q.ty)){
  P d=point-P(q.x,q.y);
  return FMath::Abs(d.X*q.ux+d.Y*q.uy)<q.a*.205-radius;
 }
 return false;
}
// Inferred park trees must not grow through a courtyard or onto a temple landing.
// Mapped street trees retain the positions selected by the street survey.
bool courtClearing(P p)const{
 if(earlierPalace)return false;
 for(auto& q:courtsAt){
  P d=p-P(q.x,q.y);
  if(d.GetAbsMax()>95.)continue;
  double across=FMath::Abs(d.X*q.ux+d.Y*q.uy),along=d.Y*q.ux-d.X*q.uy;
  if(across<q.a+6.&&along> -q.b-4.&&along<(q.levels==0?16.:q.levels==2?76.:41.))return true;
 }
 return (p-P(5871.,-1725.)).GetAbsMax()<17.;
}
void courtVisitors(Tile& t){
 P o(-.84345,-505.89994),u(.999201,.039958),v(-u.Y,u.X);
 auto attach=[&](double x,double y,double a,double b0){t.pavements.Add({o+u*x+v*y,o+u*a+v*b0});};
 for(double side:{-1.,1.}){
  attach(10.*side,25.,10.5*side,78.);
  attach(19.*side,68.,14.*side,29.);
  attach(24.*side,33.,38.*side,57.);
  attach(11.*side,23.,37.*side,23.);
 }
}
