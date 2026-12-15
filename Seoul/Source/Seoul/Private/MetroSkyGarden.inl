// Walkable observation decks. Geometry in metres, centreline on local X.
void garden(const Block& site,TArray<V>& lights){
 lip(site,.57);
 block(0x585958,0,0,0.,21.6,14.55,.36);
 z+=.36;
 const uint32 woods[]={0xad7851,0x916049,0xbc8c63,0xa27b5e,0x92694b,0x89624a};
 const uint32 warm=woods[(r.seed/13)%6],iron=0x303b3e,stone=0xb0aaa0;
 // Four staggered planks per course, open joints and a metal perimeter fascia.
 FRandomStream rng(r.seed);
 for(int i=0;i<80;i++){
  double y=-7.11+i*.18,x=-10.71;
  while(x<10.709){
   double len=FMath::Min(10.71-x,x< -10.7?2.2+1.28*(i%3):5.4);
   if(len<.02)break;
   uint32 c=woods[rng.RandRange(0,5)];
   double a=x+.005,d=x+len-.005;
   panel(c,at(a,y-.086,.025),at(d,y-.086,.025),at(d,y+.086,.025),at(a,y+.086,.025));
   x+=len;
  }
 }
 auto slat=[&](uint32 c,double x,double y,double h,double w,double d,double thick,int mat=Heritage){
  b.ink(c);b.beam(mat,q(x,y),u,z+h,w,d,thick);
 };
 auto grass=[&](double x,double y,double h,double radius){
  static const uint32 colours[]={0x536d31,0x63753b,0x9b9b56,0x305234,0x728646,0x576542};
  for(int i=0;i<48;i++){
   double a=i*2.39996,l=radius*sqrt((i+.5)/48.);
   double X=x+l*cos(a),Y=y+l*sin(a),A=rng.FRand()*6.283;
   double H=h+(.17+.32*rng.FRand())*(1.-.46*l/radius);
   double dx=.05*sin(A),dy=.05*cos(A);
   b.ink(colours[rng.RandRange(0,5)]);
   V left=at(X-dx,Y+dy,h),right=at(X+dx,Y-dy,h),tip=at(X+cos(A)*.17,Y+sin(A)*.17,H);
   b.face(Heritage,left,right,tip,tip,P(),P(),true);
   b.face(Heritage,right,left,tip,tip,P(),P(),true);
  }
 };
 auto planter=[&](double x,double y,double length){
  block(iron,x,y,.02,length-.18,1.06,.17);
  block(stone,x,y,.19,length,1.18,.465);
  block(0x4a4131,x,y,.655,length-.115,1.04,.03);
  uint32 blossoms[]={0xbb5960,0xe5aea2,0xd1c2e0,0xe5d686};
  for(int j=0;j<6;j++){
   double X=x+length*(rng.FRand()-.5)*.82,Y=y+(rng.FRand()-.5)*.63;
   for(int t=0;t<5;t++){
    double h=.88+rng.FRand()*.31;
    double dx=rng.FRand()*.27,dy=rng.FRand()*.18;
    block(0x526232,X+dx,Y+dy,.68,.013,.013,h-.68);
    disc(blossoms[(r.seed/7)%4],X+dx,Y+dy,h,.031,.078,5,1.36);
   }
  }
  for(double dx=.48;dx<length;dx+=.68)grass(x-length*.5+dx,y,.67,.49);
 };
 // Clear parapet built from steel balusters, horizontal safety cables and a wood cap.
 for(int s:{-1,1}){
  for(int i=0;i<=16;i++){
   block(iron,-10.56+1.32*i,7.04*s,.024,.064,.064,1.14);
   if(i<16)block(iron,10.56*s,-7.04+i*.88,.024,.057,.057,1.14);
  }
  for(int i=1;i<=8;i++){
   block(0x566161,0,s*7.04,i*.133,21.12,.017,.017);
   block(0x566161,s*10.56,0,i*.133,.017,14.08,.017);
  }
  slat(warm,0,7.04*s,1.16,21.22,.108,.065);
  slat(warm,10.56*s,0,1.16,.105,14.08,.065);
  for(int j:{-1,1}){
   planter(7.85*j,6.19*s,4.2);
   block(iron,10.2*j,6.19*s,.02,.26,.26,.78);
   block(0xfcebb7,10.2*j,6.19*s,.8,.21,.21,.17,Light);
   block(iron,10.2*j,6.19*s,.97,.24,.24,.05);
  }
  planter(.3,6.19*s,6.72);
  // Long inset benches facing the centre walk.
  for(int k:{-1,1})block(iron,.3+2.16*k,5.16*s,.025,.16,.68,.405);
  for(int k=0;k<6;k++)slat(warm,.3,(4.85+.126*k)*s,.43,5.63,.114,.058);
  for(int k=0;k<3;k++)slat(warm,.3,5.53*s,.54+.141*k,5.63,.065,.129);
 }
 // Lift enclosure with recessed doors, smoked transom and a narrow entrance canopy.
 block(0xaba89e,-8.44,-3.49,.025,3.58,3.99,3.24);
 for(int i=0;i<20;i++)block(0x6e7168,-6.62,-5.38+i*.2,.025,.06,.055,3.18);
 block(iron,-6.53,-3.48,.028,.164,2.03,2.61);
 for(int s:{-1,1})block(0x8f9a98,-6.433,-3.48+s*.44,.04,.05,.861,2.27);
 block(iron,-8.44,-3.49,3.265,3.85,4.23,.16);
 slat(warm,-6.23,-3.49,2.69,1.22,3.31,.115);
 block(0xffecc7,-6.19,-3.49,2.655,.064,2.92,.04,Light);
 // Ribbed screen, contrasting service door and ventilation grilles.
 for(int j=0;j<22;j++)block(0x777a72,-10.249,-5.36+j*.177,.053,.06,.05,3.149);
 for(int i:{-1,1}){
  double x=-8.44+i*.879;
  block(0x798488,x,-3.49,3.425,1.35,2.24,.404);
  for(int j:{-1,1}){
   double y=-3.49+.525*j;
   disc(0x394044,x,y,3.831,.427,.054);
   disc(0x818580,x,y,3.888,.097,.035);
   for(int k=-3;k<=3;k++)block(0x94999a,x,y+k*.11,3.921,.82,.016,.019);
  }
 }
 for(int j=0;j<18;j++)block(warm,-10.06+j*.19,-1.479,.032,.122,.055,3.1);
 block(iron,-8.1,-1.43,1.285,1.01,.061,.651);
 block(0xffdf96,-8.1,-1.386,1.62,.81,.051,.04,Light);
 // Timber pergola at the south seating bank, with suspended warm lamps.
 for(int j:{0,1})for(int k:{-1,1}){
  double x=.3+3.22*k,y=3.05+j*2.53;
  block(iron,x,y,.024,.23,.23,.33);block(warm,x,y,.354,.16,.16,2.36);
  block(iron,x,y,2.71,.217,.217,.18);
 }
 for(double y:{3.05,5.58})slat(iron,.3,y,2.89,7.12,.18,.192);
 for(int j=0;j<29;j++)slat(warm,-3.2+.25*j,4.32,3.079,.094,3.49,.165);
 for(int j:{-1,0,1}){
  double x=.3+j*2.25;
  block(iron,x,4.35,2.38,.028,.028,.73);
  disc(0x896242,x,4.35,2.28,.249,.164,16,.24);
  block(0xffe2a9,x,4.35,2.19,.146,.146,.09,Light);
  lights.Add(at(x,4.35,2.135));
 }
 // Cafe tables and chairs.
 for(int s:{-1,1}){
  double x=s*4.71,y=-3.97;
  disc(iron,x,y,.025,.298,.061);
  disc(iron,x,y,.086,.055,.68);
  disc(warm,x,y,.766,.602,.072,24);
  disc(0xab6044,x,y,.84,.11,.17,12,1.22);grass(x,y,1.,.125);
  for(int k:{-1,1}){
   double Y=y+.889*k;
   for(int j:{-1,1})for(int t:{-1,1})block(iron,x+j*.188,Y+t*.184,.025,.033,.033,.417);
   block(warm,x,Y,.442,.468,.48,.055);
   for(int j:{-1,1})block(iron,x+j*.188,Y+.21*k,.497,.03,.031,.38);
   for(int j=0;j<2;j++)slat(warm,x,Y+.224*k,.654+.132*j,.47,.044,.111);
  }
 }
 lights.Add(at(-6.11,-3.49,2.53));
 for(int i=0;i<6;i++){
  double x=-9.81+i*3.92;
  if(i%2==1)lights.Add(at(x,-6.74,2.52));
  block(iron,x,-6.83,.03,.147,.147,2.82);
  for(int j=0;j<7&&i!=5;j++){
   double a=j/7.,d=(j+1)/7.;
   auto bulb=[&](double t){return at(x+3.92*t,-6.83,2.78-.36*sin(PI*t));};
   V l=bulb(a),e=bulb(d);
   panel(iron,l,e,e+V(0,0,.02),l+V(0,0,.02));
   block(0xffdd95,x+3.92*a,-6.83,l.Z-z-.085,.064,.064,.08,Light);
  }
 }
}
