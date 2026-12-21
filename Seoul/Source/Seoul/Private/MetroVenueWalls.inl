// The compact sports-centre footprint is distinct from the registry ring
// that encloses the park, pond and waterfall.
void leadWall(Builder& b,const Venue& r,double z,int band){
 auto pin=[&](int i){return mapPin(r.ring[i]);};
 P u=(pin(1)-pin(0)).GetSafeNormal(),v=outward(u),p=(pin(1)+pin(0))*.5;
 double cap=z+r.height;
 auto part=[&](int ink,double x,double y,double h,double width,double depth,double rise,int mat=Heritage){
  b.ink(ink);b.beam(mat,p+x*u+y*v,u,z+h,width,depth,rise);
 };
 venueBand(b,r,z-5.9,z+.19,0x8c8880);
 venuePlate(b,r,z+.19,0x8d938d);
 part(0x959994,0,4.,.173,28.8,7.75,r.height-.29);
 part(0xbcb7a1,0,6.2,r.height-.42,29.25,12.5,.41);
 const double xs[]={-14.25,-9.3,-3.,3.7,9.75,14.1};
 const double levelsM[]={0,3.7,7.1,10.96,13.46,16.12};
 auto at=[&](int i,int j){
  double depth=8.+.39*j+.37*FMath::Cos(1.85*i+2.53*j)+(j==3||j==5?1.43:.26);
  return pos(p+u*xs[i]+v*depth,z+levelsM[j]);
 };
 // Overhung faceted face and belay apron.
 part(0x465360,0,14.36,.116,28.,5.38,.17);
 for(int k=-4;k<=4;k++)part(0x708391,k*3.1,14.36,.276,3.064,5.34,.051);
 for(int i=0;i<5;i++)for(int j=0;j<5;j++){
  auto A=at(i,j),D=at(i+1,j),C=at(i+1,j+1),E=at(i,j+1);
  int tint=(i+j)%4==0?0x78acb2:(2*j+i)%5==0?0xc37b51:(j+1)%3==0?0x78878c:0xd0d1c0;
  b.ink(tint);b.face(Heritage,D,A,E,E,P(0,0),P(1,1),true);
  b.ink(tint-0x0b0807);b.face(Heritage,D,E,C,C,P(0,0),P(1,1),true);
  if(band)continue;
  for(int k=0;k<19;k++){
   double xx=.07+.86*((47*k+13*j+7*i)%29)/29.,yy=.083+.84*((23*k+19*j+9*i)%31)/31.;
   auto loc=xx+yy<1?A+(D-A)*xx+(E-A)*yy:C+(E-C)*(1.-xx)+(D-C)*(1.-yy);
   constexpr int swatches[]={0x40555b,0xce5a32,0xeff0de,0x2c7c98,0xebb347};
   double size=(k%7==0?.215:.108);
   rod3(b,loc-pos(v*.058,0.),loc+pos(v*size,size*.21),size,swatches[(i+j+k)%5],5);
  }
 }
 for(int i=0;i<6;i++)rod3(b,at(i,5),pos(p+u*xs[i]+v*7.6,cap-.26),.112,0x676762,5);
 part(0x3d575d,0,11.6,15.71,29.25,.81,1.35);
 part(0xe3e2d4,0,9.6,r.height-.24,29.6,6.6,.24);
 if(!band){
  caption(b,SeoulPlaces::Climbing,p+v*12.053,u,z+16.07,12.41,.74,0xf3f0e6);
  part(0x37545b,0,10.7,15.56,28.,.14,.085,Light);
  part(0x546a71,0,3.6,1.13,25.,7.44,2.18);
  for(int i=-5;i<=5;i++)part(0xccc8bb,i*2.5,.14,.24,.13,.39,5.12);
 }
}
static constexpr SeoulPlaces::Pin guilBases[]={
 {-9625.25,8717.67},{-9628.07,8731.30},{-9583.92,8711.70},{-9579.22,8720.04},{-9570.80,8735.25}
};
void guilHall(Builder& b,const Venue& r,double z,int band){
 // The two ends of the hall bear on the outer sides of Anyangcheon-ro.
 // Keep both carriageways, the stream bank and the bike path unobstructed.
 auto pin=[&](int i){return mapPin(r.ring[i]);};
 P axis=(pin(4)-pin(3)).GetSafeNormal();
 for(auto p:guilBases){
  P at(p.x,p.y);
  const double ground=publicLevel(at);
  b.ink(0xa4a098);b.beam(Heritage,at,axis,ground-.58,1.57,1.82,z-ground+.12);
  b.ink(0x87908f);b.beam(Heritage,at,axis,z-1.22,4.4,3.36,.74);
  b.ink(0x616869);b.beam(MetalTint,at,axis,ground-.315,1.86,2.02,.71);
 }
 for(double s:{.22,.77}){
  auto a=FMath::Lerp(pin(3),pin(9),s*.35),d=FMath::Lerp(pin(4),pin(8),s);
  b.ink(0x556777);b.beam(MetalTint,(a+d)*.5,axis,z-1.12,(d-a).Size(),.56,.76);
 }
 venueBand(b,r,z-.58,z+.36,0x8e999a);
 venueBand(b,r,z+.36,z+1.76,0xc4c8c6);
 venueBand(b,r,z+1.76,z+4.72,0x587484,MetalTint);
 venueBand(b,r,z+4.72,z+5.07,0x2f648a);
 venueBand(b,r,z+5.07,z+r.height,0xb5beb9);
 venuePlate(b,r,z+r.height,0x718d92);
 if(band)return;
 for(int i=0;i<r.outer;i++){
  P a=mapPin(r.ring[i]),d=mapPin(r.ring[(i+1)%r.outer]),u=(d-a).GetSafeNormal();
  int n=FMath::Max(2,FMath::CeilToInt((d-a).Size()/1.77));
  for(int k=0;k<n;k++){
   b.ink(0xb6c0c1);b.beam(MetalTint,FMath::Lerp(a,d,double(k)/n),u,z+1.76,.123,.2,3.);
  }
  if(i==7||i==3){
   P p=(a+d)*.5-outward(u)*.172;
   b.ink(0x2b5e87);b.beam(Heritage,p,u,z+3.76,7.21,.24,1.36);
   caption(b,SeoulPlaces::Guil,p-outward(u)*.15,-u,z+4.,3.22,.88,0xe9efeb);
  }
 }
}
