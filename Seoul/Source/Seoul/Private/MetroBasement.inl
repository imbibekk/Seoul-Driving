// Seomun Building, 32 Jandari-ro. The venue is on B1. Door, stair and room layout inferred.
// A separate enclosed walk volume below the terrain keeps the city terrain intact.
UProceduralMeshComponent* venueMesh=nullptr;
UPointLightComponent* boothLamps[3]{};
double floorB1=0.;
void endVenue(){
 if(venueMesh){venueMesh->DestroyComponent();venueMesh=nullptr;}
 for(auto* m:boothLamps)if(m)m->SetVisibility(false);
 if(attendant[1].mesh)attendant[1].mesh->SetVisibility(false);
}
double stairHeight(double y)const{return floorB1+FMath::Clamp(6.-y,0.,5.)*.723;}
P soundBooth()const{return runSite().at(0,9.34);}
bool atVenue()const{return specialRun()&&(runPhase==RunPhase::Club||runPhase==RunPhase::Exchange||runPhase==RunPhase::Receipt);}
void makeVenue(){
 const auto& site=runSite();
 P u=site.axis(),v=site.inward();
 double z=terrain(site.origin());floorB1=z-10.;
 Builder b(pos(site.origin(),z));
 auto panel=[&](int m,int c,double x,double y,double level,double width,double length,double high){
  b.ink(c);b.beam(m,site.at(x,y),u,level,width,length,high);
 };
 // Street entrance and double canopy, mounted to the surveyed frontage.
 panel(Heritage,0x181b22,0,-.185,z-.28,6.02,.315,4.61);
 panel(MetalTint,0x34353b,0,-.64,z+3.23,6.33,1.27,.197);
 panel(Heritage,0x242529,0,-.21,z+3.44,5.97,.34,.913);
 Sign sign;sign.ids={685,991,869,0,84,543,1316};
 words(b,sign,site.at(0,-.412),u,z+3.55,5.19,.644,0xfffff3);
 Sign down;down.ids={16,6};
 words(b,down,site.at(2.13,-.369),u,z+1.4,.99,.53,0xff7144);
 for(int side:{-1,1}){
  panel(PanelGlass,0x244c56,side*.691,-.357,z+.06,1.29,.022,2.793);
  panel(MetalTint,0xd0c4a6,side*.124,-.411,z+.95,.051,.055,.76);
  panel(FestivalPoint,0xb95129,side*1.425,-.365,z+.09,.041,.025,2.852);
  panel(FestivalPoint,0xffcc99,side*1.45,-1.201,z+3.201,2.74,.031,.033);
  for(int i=0;i<7;i++)panel(MetalTint,0x656267,side*(2.58+i*.058),-.364,z-.1,.027,.075,3.31);
 }
 sign.ids={130,1116,0,1295,806,0,1300};
 words(b,sign,site.at(-2.01,-.365),u,z+1.65,1.,.225,0xffb07b);
 // Flight of twenty steps with brushed rails, then a compact music room.
 auto piece=[&](int m,int c,double x,double y,double h,double width,double depth,double high){
  panel(m,c,x,y,floorB1+h,width,depth,high);
 };
 piece(Heritage,0x27232a,0,.405,3.41,3.17,1.22,.21);
 piece(Heritage,0x181b24,0,-.23,3.02,3.48,.132,3.32);
 piece(Heritage,0x141721,0,3.,6.027,3.51,6.64,.134);
 for(int j=0;j<20;j++){
  double h=.18075*(19-j),y=1.125+.25*j;
  piece(Heritage,0x534f4b,0,y,h-.22,3.22,.251,.22);
  piece(MetalTint,0xb9b6a6,0,y+.102,h-.002,3.21,.036,.007);
  for(int side:{-1,1}){
   piece(MetalTint,0x897257,1.44*side,y,h+.901,.066,.264,.144);
   piece(FestivalPoint,0xff6321,1.588*side,y,h+.125,.04,.112,.052);
  }
 }
 for(int side:{-1,1}){
  piece(Heritage,0x423738,1.681*side,2.91,-.17,.166,6.54,6.25);
  piece(Heritage,0x292e3d,3.79*side,6.19,-.26,4.35,.132,6.34);
  piece(Heritage,0x1a1e27,6.*side,10.94,-.27,.174,9.59,6.32);
  for(int j=0;j<26;j++){
   piece(Heritage,0x724c36,5.88*side,6.4+j*.352,.231,.123,.11,4.29);
   if(j%5==0)piece(FestivalPoint,side>0?0x3e6cff:0xff571d,5.806*side,6.4+j*.352,.31,.047,.034,4.27);
  }
  for(int j=0;j<3;j++){
   piece(Heritage,0x11141b,3.92*side,13.443,.564+j*.82,1.022,.93,.801);
   for(int k=0;k<8;k++)piece(MetalTint,0x383942,3.92*side,12.967,.62+j*.82+k*.084,.937,.034,.031);
  }
 }
 // Touring equipment and an acoustic lining in the stairwell.
 for(int side:{-1,1}){
  for(int n=0;n<19;n++){
   double y=.42+.301*n,h=stairHeight(y)-floorB1;
   piece(MetalTint,0x312d34,side*1.591,y,h+.19,.039,.105,5.76-h);
   piece(MetalTint,0x777075,side*1.554,y,h+.75,.055,.262,.027);
   if(n%4==1)piece(FestivalPoint,0xee9458,side*1.526,y,h+1.33,.032,.242,.044);
  }
  for(int n=0;n<3;n++){
   double x=side*(2.74+n*.82);
   piece(Heritage,0x232529,x,12.15,.04,.781,.565,.76);
   for(double a:{-.369,.369}){
    piece(MetalTint,0x838588,x+a,11.85,.038,.051,.055,.77);
    piece(MetalTint,0x9d9d98,x,11.848,.409+a,.78,.043,.038);
   }
   piece(MetalTint,0x666970,x,11.85,.447,.23,.047,.14);
   piece(Heritage,0x141619,x,11.813,.479,.174,.026,.058);
  }
  for(int n=0;n<4;n++){
   piece(Rubber,0x11131a,side*2.96,13.17,3.32+n*.344,.879,.56,.321);
   for(int j=0;j<5;j++)piece(MetalTint,0x373944,side*2.96,12.886,3.35+n*.344+j*.054,.807,.045,.02);
  }
  piece(MetalTint,0x323743,side*1.74,12.965,.55,.035,.032,1.43);
  piece(Rubber,0x171919,side*1.74,12.95,1.921,.066,.257,.089);
 }
 piece(Heritage,0x191724,0,15.56,-.21,12.,.126,6.32);
 piece(Heritage,0x181824,0,10.929,5.97,12.,10.07,.122);
 piece(Heritage,0x494048,0,10.8,-.196,12.,9.64,.196);
 piece(Heritage,0x272733,0,14.,0,10.,2.86,.561);
 for(int i=-8;i<=8;i++){
  piece(FestivalPoint,i%2?0x5f4bff:0xf24825,i*.63,15.37,.58,.063,.083,2.737+1.13*cos(i*.78));
  piece(MetalTint,0x313339,i*.645,11.085,5.262,.089,8.65,.13);
 }
 piece(Heritage,0x161720,0,14.936,1.48,6.399,.313,1.485);
 Sign club;club.ids={520,1216,800};
 words(b,club,site.at(0,14.75),u,floorB1+1.672,4.2,1.031,0xf5dfce);
 piece(Heritage,0x593928,0,10.27,0,4.,.772,1.);
 piece(MetalTint,0x966f4c,0,10.27,.99,4.129,.85,.062);
 // Faders and level meters on the house console, clear of the parcel.
 piece(Heritage,0x242830,-.94,10.264,1.048,.903,.52,.083);
 for(int c=0;c<12;c++){
  double x=-1.323+.069*c;
  piece(Rubber,0x13181e,x,10.276,1.127,.013,.188,.01);
  piece(MetalTint,0xa6adb4,x,10.21+.031*((c*5)%6),1.135,.042,.046,.017);
  for(int n=0;n<3;n++)piece(MetalTint,n?0x808593:0xe64d32,x,10.039+.048*n,1.13,.034,.033,.023);
  for(int n=0;n<=c%4;n++)piece(FestivalPoint,n<3?0x40e8ad:0xffbd65,x,10.42+n*.021,1.13,.019,.015,.008);
 }
 piece(FestivalPoint,0xff9446,0,9.87,.872,3.96,.026,.025);
 for(int i=-11;i<=11;i++)piece(MetalTint,0xb58452,i*.159,9.865,.082,.037,.058,.717);
 piece(Heritage,0x1a1920,-1.28,10.1,1.06,.5,.093,.36);
 piece(PanelGlass,0x62919c,-1.28,10.044,1.09,.435,.018,.278);
 venueMesh=b.finish(owner);
 for(int i=0;i<3;i++){
  auto*& light=boothLamps[i];if(!light){
   light=NewObject<UPointLightComponent>(owner);light->SetMobility(EComponentMobility::Movable);
   light->SetIntensityUnits(ELightUnits::Candelas);light->SetCastShadows(false);light->RegisterComponent();
  }
  light->SetLightColor(i==1?FLinearColor(.18,.29,1.):i==2?FLinearColor(1.,.616,.372):FLinearColor(1.,.37,.147));
  light->SetWorldLocation(pos(site.at(i==1?2.4:0.,i==0?3.54:i==1?13.6:9.22),floorB1+(i==0?4.54:3.14))*100.);
  light->SetIntensity(i==1?87.:53.);light->SetAttenuationRadius(i==0?523.:437.);light->SetVisibility(true);
 }
}
bool boothFree(P p)const{
 auto q=runSite().local(p);double x=FMath::Abs(q.X);
 if(q.Y<.18||q.Y>12.12||x>5.42)return false;
 if(q.Y<6.56&&x>1.13)return false;
 return x>2.397||q.Y<9.58||q.Y>11.05;
}
void boothView(){
 auto& clerk=attendant[1];clerk.p=runSite().at(0.,10.94);
 auto direction=runSite().inward()*-1.;
 clerk.yaw=atan2(direction.Y,direction.X);clerk.phase=animationTime;clerk.blend=0.;
 clerk.mesh->SetWorldLocationAndRotation(pos(clerk.p,floorB1)*100.,FRotator(0.,FMath::RadiansToDegrees(clerk.yaw),0.));
 clerk.mesh->SetVisibility(true);pose(clerk,false);
 owner->SetActorLocation(pos(here(),lastZ)*100.);
 double t=runSite().local(here()).Y;
 double pitch=tilt-.39*(1.-FMath::SmoothStep(4.55,7.29,t));
 V eye=pos(here(),lastZ+1.607);
 skylineView(eye,eye+V(cos(car.heading),sin(car.heading),pitch),81.);
}
