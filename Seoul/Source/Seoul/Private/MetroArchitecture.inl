#include "MetroBalconies.inl"
#include "MetroMasonry.inl"
// Street-scale fittings. Coordinates in metres, +v points out of the wall.
 void fittings(Builder& b,const Block& block,P eye){
  if(block.tech||block.place!=SeoulPlaces::Generic||block.overStreet||block.underGarage||block.onRailDeck||block.districtModel>=0||block.special||!block.ends.Num()||block.usage==4||block.usage==5)return;
  int n=block.ends[0],seed=block.variant;
  double signedArea=0;
  for(int i=0,j=n-1;i<n;j=i++)signedArea+=cross(block.poly[j],block.poly[i]);
  bool shop=block.usage==1||block.usage==2||block.retail;
  for(int i=0,j=n-1;i<n;j=i++){
   P a=block.poly[j],d=block.poly[i];if(signedArea<0)Swap(a,d);
   double w=(d-a).Size();if(w<1.6)continue;
   P u=(d-a)/w,v(u.Y,-u.X),mid=(a+d)*.5;
   double dist=(mid-eye).SizeSquared();
   if(dist>151.*151.)continue;
   if(block.coffee&&block.coffee->edge==i)continue;
   if(block.painted(i)&&block.top-block.datum>21&&w<=21.4)continue;
   if(block.coveredAccess&&SeoulRoads::Venezia::frontage({mid.X,mid.Y},{u.X,u.Y},w,block.parkingPodium))continue;
   gallery(b,block,a,d,eye);mouldings(b,block,a,d,eye);b.color=FColor::White;
   double z=publicLevel(mid),h=block.top-z;
   if(h<2.65)continue;
   auto part=[&](uint32 c,double x,double y,double bottom,double width,double depth,double tall,int mat=Heritage){
    b.ink(c);b.beam(mat,mid+u*x+v*y,u,z+bottom,width,depth,tall);
   };
   uint32 trim=seed%3==0?0x48474a:seed%3==1?0x656664:0xb5afa2;
   if(block.cover)registeredEaves(b,block,a,d,eye);
   else part(trim,0,0,h-.14,w+.09,.31,.37);
   if(w>5.8&&h>4.3){
    double off=.5*w-.25;
    part(trim,off,.072,-.3,.101,.138,h+.33,MetalTint);
    for(double q=1.4;q<FMath::Min(13.,h-.5);q+=3.2)part(0x484b4d,off,.074,q,.152,.18,.061,MetalTint);
    if(!shop&&h<24&&block.skin.family>=2&&!block.painted(i)&&dist<88.*88.){
     const bool fine=dist<62.*62.&&intakes<32;
     if(dist<56.*56.)wallMeter(b,block,mid,u,v,w,z,h,i);
     // Compressor case on a steel bracket, intake and slats.
     double dx=off-.74,high=FMath::Min(3.02,h-1.07);
     part(0x474b51,dx,.24,high-.1,1.04,.54,.093,MetalTint);
     part(0xd3d3c6,dx,.226,high,.92,.412,.62);
     part(0x474f50,dx-.086,.439,high+.059,.61,.022,.49);
     if(fine)condenser(b,mid,u,v,dx,z+high);
     for(int k=0;k<8;k++)part(0x9ca4a2,dx-.086,fine?.488:.46,high+.078+k*.061,.62,.03,fine?.014:.022,MetalTint);
     part(0x325b8c,dx+.314,.443,high+.44,.16,.03,.079);
    }
   }
   if(!block.mappedDoor&&!shop&&i==block.front&&w>3.35&&dist<115.*115.){
    // Projecting vestibule, recessed glazing, threshold, intercom and canopy.
    uint32 doorFrame=seed%2?0x282e34:0x644d3a;
    part(0x282c2f,0,.06,-.13,2.19,.17,2.87);
    part(0x8f8a81,0,.34,-.28,2.44,.72,.46);
    part(0x3a3a3b,0,.407,.18,1.62,.42,.026);
    part(0x273c46,0,.149,.205,1.72,.056,2.3,MetalTint);
    for(double side:{-1.,1.}){
     part(trim,side*1.02,.23,.17,.24,.48,2.48);
     part(doorFrame,side*.824,.21,.19,.087,.13,2.32,MetalTint);
     part(0xb9baba,side*.125,.27,.92,.036,.067,.6,MetalTint);
     for(double y:{.93,1.49})part(0xb0b0ac,side*.125,.22,y,.043,.13,.03,MetalTint);
    }
    part(doorFrame,0,.19,.19,.057,.09,2.33);
    for(double height:{.25,2.24,2.52})part(doorFrame,0,.19,height,1.78,.12,.077);
    part(0xc5b89e,.99,.481,1.26,.137,.044,.23,MetalTint);
    part(0x2e3338,.99,.508,1.31,.094,.022,.086);
    part(0x183f68,-1.30,.057,1.77,.34,.135,.246);
    part(0xe8e8da,-1.30,.135,1.94,.27,.041,.017);
    part(0x34373a,0,.52,2.59,2.62,1.12,.108,MetalTint);
    part(trim,0,.54,2.69,2.68,1.15,.075);
    part(0xf4e3c2,0,.62,2.57,1.27,.072,.046,Acrylic);
   }
   b.color=FColor::White;
  }
  // Roof plant follows one exterior edge. Reject units too close to the roof perimeter.
  P centre=(block.lo+block.hi)*.5;
  if(!block.plantFitted&&(centre-eye).SizeSquared()<148.*148.&&(block.hi-block.lo).GetMin()>11){
   P u=(block.poly[1]-block.poly[0]).GetSafeNormal(),v(u.Y,-u.X);
   if(u.IsNearlyZero())return;
   for(int l=0;l<1+seed%3;l++){
    P t=centre+v*4.4+u*(2.*l-1.);
    if(!block.hit(t,0)||!block.hit(t+u+v,0)||!block.hit(t-u-v,0)||!block.hit(t-u+v,0)||!block.hit(t+u-v,0))continue;
    b.ink(0xbabbb6);b.beam(Heritage,t,u,block.top,1.58,1.72,1.3);
    b.ink(0x545e67);b.beam(MetalTint,t,u,block.top+1.3,1.24,1.27,.068);
    b.ink(0xa4a5a4);for(int j=0;j<7;j++)b.beam(MetalTint,t+v*(j*.17-.51),u,block.top+1.37,1.24,.035,.025);
    b.color=FColor::White;
   }
  }
 }
 void grates(Builder& b,const Segment& road,P p){
  if(road.bridge||road.foot||road.w<2.76)return;
  P delta=road.b-road.a;
  double length=delta.Size();if(length<14)return;
  P u=delta/length,v(u.Y,-u.X);
  for(double x=8.;x<length-5.;x+=21.){
   P centre=road.a+u*x;
   if((centre-p).SizeSquared()>78.*78.)continue;
   auto plate=[&](P at,double w,double d,double h,uint32 color){
    auto vertex=[&](double dx,double dy){P q=at+u*dx+v*dy;return pos(q,terrain(q)+h);};
    b.ink(color);b.face(Heritage,vertex(-w,-d),vertex(w,-d),vertex(w,d),vertex(-w,d),P(0,0),P(1,1),false,true);
   };
   for(double side:{-1.,1.}){
    P t=centre+v*side*(road.w-.54);
    plate(t,.34,.172,.152,0x45484a);
    plate(t,.302,.139,.155,0x1b1c1f);
    for(int j=-4;j<=4;j++)plate(t+u*(j*.064),.012,.142,.16,0x575955);
   }
   b.color=FColor::White;
  }
 }
