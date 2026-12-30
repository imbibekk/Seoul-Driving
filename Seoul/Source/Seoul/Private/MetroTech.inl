// The three storey plinth has glazed blue ribbons with narrow vertical
// mullions. Its set-back upper block hangs over the west stairwell.
double cubeLevel(P p)const{
 const P q=Techno::local(p);
 const double z=terrain(Techno::point(0.,Techno::west))+.137;
 const double t=FMath::SmoothStep(0.,Techno::north,q.X);
 return FMath::Lerp(z,terrain(Techno::point(Techno::north,0.))+.137,t);
}
bool cubeFront(Builder& b,Block& block,int points,int partsCount){
 if(points!=7||partsCount!=1||block.poly.Num()!=7||block.coffee||block.special||
    (block.lo-P(9046.87,-6238.64)).GetAbsMax()>.03||(block.hi-P(9099.38,-6196.59)).GetAbsMax()>.03)return false;
 using namespace Techno;
 const P u=axis(),v=south();
 const double base=cubeLevel(Techno::point(0.,west)),rise=cubeLevel(Techno::point(north,0.))-base;
 if(FMath::Abs(rise)>1.5)return false;
 constexpr double wide=46.98,deep=33.815;
 constexpr uint32 stone=0xcaccc8,silver=0xb5babe,fascia=0x606e7c,blue=0x476f97,night=0x2b3946;
 const auto backup=b.color;
 block.tech=true;
 auto box=[&](int mat,uint32 col,double x,double y,double z,double w,double d,double h){
  b.ink(col);b.beam(mat,Techno::point(x,y),u,base+z,w,d,h);
 };
 auto panelAt=[&](uint32 col,double x,double y,double z,double w,double d,double h){
  box(Heritage,col,x,y,z,w,d,h);
 };
 auto pane=[&](double x,double y,double z,double w,double d,double h){
  box(TowerGlass,blue,x,y,z,w,d,h);
 };
 auto nameAt=[&](double x,double y,double z,P facing,double size,uint32 color,std::initializer_list<int> glyphs){
  b.ink(color);int k=0;
  for(int code:glyphs)letter(b,Techno::point(x,y)+facing*((.5*(glyphs.size()-1)-k++)*size),facing,base+z,size,size,code);
 };
 auto floor=[&](double x,double last,double y,double end){
  auto location=[&](double east,double down){P q=Techno::point(east,down);return pos(q,cubeLevel(q));};
  b.face(Concrete,location(x,y),location(last,y),location(last,end),location(x,end),P(x*.6,y*.6),P(last*.6,end*.6),false,true);
 };
 // Cut the original solid at the two recorded door points. Leave wall returns,
 // door frames and a continuous sloped floor between them.
 for(int i=0;i<32;i++)floor(i*.927,(i+1)*.927,0.,18.81);
 floor(-.028,.01,west-1.13,west+1.13);
 floor(north-1.72,north+1.72,-.58,0.);
 panelAt(0xe4e2db,14.858,9.41,3.44,29.82,18.83,.21);
 panelAt(0xd3cabb,14.85,18.774,-1.75,29.7,.18,5.26);
 panelAt(0xe1ded5,29.65,9.41,-1.75,.18,18.82,5.26);
 panelAt(0x929390,8.96,5.09,-1.75,17.93,10.24,5.41);
 panelAt(0x5d5652,17.97,5.08,-1.15,.08,10.32,4.59);
 // Stair flight and inclined rail behind a slatted balustrade.
 for(int j=0;j<20;j++){
  panelAt(0xa8a4a0,28.04,4.+j*.32,.169*j-.19,2.79,.337,.349);
  if(!(j%2))panelAt(silver,26.64,4.+j*.32,.169*j,.047,.047,1.1);
 }
 b.ink(fascia);railBeam(b,MetalTint,pos(Techno::point(26.64,4.),base+1.08),pos(Techno::point(26.64,10.09),base+4.292),.062,.062);
 // Low seats along the rear wall, an information counter and a wayfinding sign.
 for(double x:{5.57,7.35,9.13,10.36}){
  panelAt(0x716458,x,17.51,.09,.94,.58,.31);
  panelAt(0xb0966e,x,17.51,.394,1.27,.62,.086);
 }
 panelAt(0x736459,22.85,17.45,-.42,8.21,1.35,1.42);
 panelAt(0xdbd9cd,22.85,17.42,1.,8.51,1.46,.073);
 for(int i=0;i<32;i++)panelAt(0xb69e78,19.+i*.247,16.746,.042,.104,.088,.92);
 nameAt(22.85,18.66,2.04,u,.4,night,{1060,276});
 for(int i=0;i<9;i++)panelAt(0xbca58c,4.+i*.31,10.281,-.15,.189,.141,3.36);
 nameAt(11.52,10.28,1.72,-u,.483,0xe6e6e3,{1572,1533,312,1528,800});
 for(double x:{2.6,6.1,9.6,13.1,16.6,20.1,23.6,27.1}){
  box(Light,0xf5ecde,x,13.11,3.398,2.45,.12,.032);
  if(x>18.)box(Light,0xf5ecde,x,6.55,3.398,2.45,.12,.032);
 }
 // Plinth. The south/east wings are not enterable.
 for(int side=0;side<4;side++){
  const bool end=side==0||side==2;
  const double span=end?wide:deep;
  auto place=[&](int mat,uint32 rgb,double start,double stop,double out,double depth,double z,double height){
   double c=(start+stop)*.5,w=stop-start;
   double x=side==1?wide+out:side==3?-out:c;
   double y=side==0?-out:side==2?deep+out:c;
   box(mat,rgb,x,y,z,end?w:depth,end?depth:w,height);
  };
  auto glazing=[&](double a,double d){
   place(Heritage,stone,a,d,-.01,.13,-1.92,2.18);
   place(TowerGlass,blue,a,d,.0,.091,.26,2.96);
   int bays=FMath::Max(1,FMath::RoundToInt((d-a)/1.66));
   for(int i=0;i<=bays;i++){
    double s=FMath::Lerp(a,d,double(i)/bays);
    place(MetalTint,fascia,s-.032,s+.032,.055,.079,.22,3.04);
   }
   place(MetalTint,fascia,a,d,.052,.078,1.32,.057);
  };
  if(side==0||side==3){
   double c=end?north:west,half=end?1.72:1.13;
   glazing(0.,c-half);glazing(c+half,span);
   for(double s:{c-half,c+half})place(MetalTint,silver,s-.065,s+.065,.057,.226,-.11,3.34);
   place(Heritage,stone,c-half,c+half,.04,.296,2.58,1.04);
   place(MetalTint,fascia,c-half,c+half,.123,.21,2.49,.092);
   if(end){
    place(MetalTint,silver,c-3.34,c+3.34,.73,1.9,3.12,.167);
    nameAt(north+5.37,-.29,3.53,u,.47,0xf1d696,{11,7,0,1572,1533,312,1528,800});
   }else nameAt(-.234,west,2.72,-v,.238,fascia,{1572,1533,312,1528,800});
  }else glazing(0.,span);
  place(Heritage,fascia,0.,span,.11,.275,3.215,1.111);
  place(Heritage,stone,0.,span,.07,.18,4.3,8.49);
  for(int j=0;j<2;j++){
   double z=4.52+4.14*j;
   place(TowerGlass,blue,0.,span,.192,.082,z,2.26);
   place(MetalTint,silver,0.,span,.239,.112,z-.052,.063);
  }
  int mullions=FMath::RoundToInt(span/1.41);
  for(int j=0;j<=mullions;j++){
   double x=span*j/mullions;
   place(Heritage,silver,x-.046,x+.046,.284,.164,4.322,8.427);
  }
  place(MetalTint,fascia,-.05,span+.05,.127,.55,12.73,.467);
 }
 panelAt(0x949899,wide*.5,deep*.5,12.956,wide+.3,deep+.3,.225);
 // Long vertical reveals on the north elevation and a recessed blue west bay.
 double top=block.top-base;
 if(top<33.||top>64.)return false;
 for(int j=0;j<2;j++){
  double y=j?31.22:2.73,sign=j?1.:-1.;
  panelAt(stone,24.55,y,13.17,37.51,.184,top-13.21);
  for(int i=0;i<11;i++){
   double x=7.61+3.36*i;
   pane(x,y+sign*.117,13.4,1.668,.09,top-13.93);
   for(int k=0;k<6;k++){
    double z=13.41+(top-13.96)*k/6.;
    panelAt(0x98a1a4,x,y+sign*.16,z,1.697,.14,.583);
    box(MetalTint,fascia,x,y+sign*.217,z+1.539,1.686,.048,.038);
   }
   panelAt(0x878d91,x+1.7,y+sign*.099,13.3,.117,.11,top-13.92);
  }
 }
 panelAt(stone,5.866,11.72,13.17,.242,18.01,top-13.2);
 panelAt(stone,43.22,16.98,13.17,.242,28.6,top-13.2);
 pane(7.,23.91,13.18,.198,13.7,top-13.18);
 for(int i=0;i<7;i++){
  double z=13.36+(top-13.7)*i/7.;
  pane(5.69,17.63,z,.118,2.46,2.015);
  panelAt(fascia,6.847,25.3,z,.12,9.55,.106);
 }
 panelAt(stone,3.07,28.54,13.09,6.13,5.94,top-13.045);
 pane(3.114,25.47,13.11,6.21,.13,top-13.314);
 panelAt(stone,wide*.5,deep*.5,top-1.09,wide,deep,1.06);
 box(MetalTint,fascia,wide*.5,deep*.5,top-.049,wide+.11,deep+.11,.14);
 for(int j=0;j<6;j++)pane(3.43+1.81*j,31.609,top-1.,1.15,.121,.62);
 // Interior returns, movement joints, the entrance lintel and open leaves.
 for(int i=0;i<23;i++){
  double x=1.28*i;
  panelAt(0x807e79,x,18.664,.054,.018,.04,3.302);
  if(x>0.&&x<17.7)panelAt(0x63686b,x,10.228,.096,.023,.026,3.24);
  if(x<3.7||(x>11.3&&x<17.74))panelAt(0xa49b8b,x+.64,18.631,.068,1.276,.065,.125);
 }
 for(double y:{12.25,13.79,15.33,16.87})for(int j=0;j<32;j++){
  auto at=[&](double x,double offset){
   P p=Techno::point(x,y+offset);return pos(p,cubeLevel(p)+.004);
  };
  b.ink(0x777974);
  b.face(Heritage,at(j*.91,0.),at((j+1)*.91,0.),at((j+1)*.91,.014),at(j*.91,.014));
 }
 for(double x:{3.22,11.3,17.8,27.93}){
  panelAt(0x955f3b,x,18.29,.16,.58,.56,.66);
  shrub(b,Techno::point(x,18.29),v,base+.8,.54,.526,.54,85+int(x*19.));
 }
 for(double y:{west-1.096,west+1.096}){
  box(MetalTint,silver,.537,y,0.,1.073,.07,.087);
  box(MetalTint,silver,.537,y,2.346,1.073,.07,.102);
  box(MetalTint,silver,1.074,y,0.,.077,.07,2.424);
  box(MetalTint,fascia,.948,y,.823,.044,.14,.585);
  pane(.51,y,.094,1.025,.03,2.269);
 }
 for(double x:{north-1.676,north+1.676}){
  box(MetalTint,silver,x,.73,0.,.056,1.466,.07);
  box(MetalTint,silver,x,1.41,.061,.057,.053,2.41);
  box(MetalTint,fascia,x,1.29,.82,.133,.043,.61);
  pane(x,.67,.18,.031,1.27,2.26);
 }
 panelAt(0xb3b3aa,3.,12.,3.06,.126,1.1,.295);
 nameAt(2.92,12.,3.075,-v,.234,night,{1060,276});
 panelAt(0x36464f,29.44,13.59,.634,.07,3.73,2.175);
 nameAt(29.37,13.55,2.29,-v,.285,stone,{899,1166,133,1699,178,952,376,144});
 nameAt(29.37,13.55,1.54,-v,.588,stone,{11,7});
 for(int j=1;j<=6;j++){
  double at=13.17+(top-14.17)*j/7.;
  panelAt(0x979fa2,5.729,11.53,at,.05,17.66,.05);
  panelAt(0xa8aeaf,43.349,16.98,at,.126,28.6,.042);
  for(double y:{10.97,14.28,21.7,24.97})pane(43.42,y,at+.29,.077,1.49,1.932);
 }
 for(int i=0;i<5;i++)panelAt(0x9da2a2,5.731,5.143+2.41*i,13.12,.048,.05,top-14.33);
 // West balcony returns and recessed glass. Slim steel pickets on both levels.
 for(int j=0;j<2;j++){
  double z=4.52+j*4.14;
  panelAt(0x5a6267,-.276,23.04,z-.012,.139,7.29,2.306);
  for(int i=0;i<19;i++)box(MetalTint,silver,-.422,19.57+i*.391,z+.06,.037,.032,.84);
  box(MetalTint,silver,-.422,23.07,z+.894,.059,7.15,.071);
 }
 // Two paved approaches. Keep the north service lane open and mark
 // only the strip between its edge and the existing entrance footpath.
 auto paving=[&](int mat,double x0m,double y0m,double width,double depth,double extra){
  auto at=[&](double x,double y){P q=Techno::point(x0m+x*width,y0m+y*depth);return pos(q,publicLevel(q)+.079+extra);};
  b.face(mat,at(0.,0.),at(1.,0.),at(1.,1.),at(0.,1.),P(0.,0.),P(width*.35,depth*.35),false,true);
 };
 for(double x=0.;x<46.;x+=1.8){
  paving(Ground,x,-2.94,1.799,2.935,0.);
  if(x>=1.8&&x<=34.)paving(Road,x,-6.58,1.8,3.64,.019);
 }
 for(double x:{2.16,4.68,7.2,9.72,12.24,14.76,17.28,19.8,27.6,30.12,32.64,35.16})
  paving(Paint,x,-6.56,.11,3.52,.034);
 // Marked blue and white parking bay on the right of the entrance.
 b.ink(0x347bac);
 for(double x:{14.86,17.38}){
  paving(Heritage,x,-6.51,2.395,3.43,.032);
  paving(Paint,x,-6.52,2.393,.085,.046);
  paving(Paint,x,-3.13,2.393,.085,.046);
 }
 for(int i=0;i<4;i++){
  double x=i<2?15.38+3.54*i:28.6+(i-2)*3.42;
  P site=Techno::point(x,-.29);
  double z=publicLevel(site)+.086;
  b.beam(Metal,site,u,z,.06,.06,1.87);
  b.ink(0x1d6d9e);b.beam(Heritage,site,u,z+1.46,.513,.055,.53);
  b.beam(Paint,site-v*.036-u*.078,u,z+1.56,.061,.02,.294);
  for(double up:{1.69,1.826})b.beam(Paint,site-v*.036,u,z+up,.173,.02,.043);
  b.beam(Paint,site-v*.036+u*.074,u,z+1.70,.05,.02,.152);
 }
 // Shallow planter, low shrubs and the service louvre beside the bridge.
 for(double y:{7.,25.8})for(double x:{-2.,-5.8}){
  P at=Techno::point(x,y);
  double z=publicLevel(at);
  if(y>20.)shrub(b,at,u,z+.13,2.36,1.09,.58,142+int(-x));
  else{
   panelAt(0xb9b9ab,x,y,z-base-.26,3.32,6.34,1.66);
   for(int i=0;i<11;i++)panelAt(0x5c686f,x,y+3.21,z-base+.19+i*.098,3.16,.11,.038);
  }
 }
 // West entrance paving has transverse joints and a light border.
 for(int j=1;j<18;j++){
  double f=j/18.;
  P p=FMath::Lerp(P(9040.86,-6225.62),P(9050.39,-6223.79),f);
  double z=FMath::Lerp(terrain(P(9040.86,-6225.62))+.137,base,f)+.032*sin(f*PI);
  b.ink(0x777976);b.beam(Heritage,p,v,z-.012,2.006,.014,.015);
 }
 b.color=backup;
 UE_LOG(LogTemp,Display,TEXT("CUBE_PLAZA top=%.2f rise=%.3f"),top,rise);
 return true;
}
UPointLightComponent* foyerLights[4]{};
void lightFoyer(P eye){
 const bool close=namsanActive&&!priorWater&&(eye-Techno::origin()).SizeSquared()<78.*78.;
 if(!close&&!foyerLights[0])return;
 const P centres[]={P(5.1,13.4),P(13.1,13.4),P(22.6,13.7),P(22.7,5.6)};
 for(int i=0;i<4;i++){
  auto*& key=foyerLights[i];
  if(close&&!key){
   key=NewObject<UPointLightComponent>(owner);key->SetMobility(EComponentMobility::Movable);
   key->SetCastShadows(false);key->SetIntensityUnits(ELightUnits::Candelas);
   key->SetIntensity(10.3f);key->SetAttenuationRadius(525.f);key->SetSourceRadius(48.f);
   key->SetLightColor(FLinearColor(1.,.842,.65));key->RegisterComponent();
   P q=Techno::point(centres[i].X,centres[i].Y);
   key->SetWorldLocation(pos(q,cubeLevel(q)+2.69)*100.);
  }
  if(key&&key->IsVisible()!=close)key->SetVisibility(close);
 }
}
bool throughFoyer(){
 P route[]={P(9040.86,-6225.62),P(9050.39,-6223.79),Techno::point(4.,Techno::west),
            Techno::point(Techno::north,Techno::west),Techno::point(Techno::north,0.),Techno::point(Techno::north,-2.2)};
 int n=0;double maximum=0.;
 for(int sign:{-1,1})for(double offset:{-.51,0.,.51}){
  for(int i=0;i<5;i++){
   P d=sign==1?route[i+1]-route[i]:route[4-i]-route[5-i];
   P side=P(-d.Y,d.X).GetSafeNormal()*offset;
   int steps=FMath::CeilToInt(d.Size()/.1);
   for(int k=0;k<=steps;k++){
    P p=(sign==1?route[i]:route[5-i])+d*(double(k)/steps)+side;
    if(k==0&&i==0)lastZ=terrain(p)+.137;
    bool deck=false;
    double h=surface(p,deck);
    maximum=FMath::Max(maximum,FMath::Abs(h-lastZ));
    if(FMath::Abs(h-lastZ)>.23||!roadClear(p,.24,h,deck)||(!deck&&(approachBlocked(p,.24)||hitsDock(p,.24)))||!within(p)){
     UE_LOG(LogTemp,Error,TEXT("CUBE_BLOCKED direction=%d offset=%.2f segment=%d xy=%.2f %.2f height=%.3f change=%.3f deck=%d"),
            sign,offset,i,p.X,p.Y,h,h-lastZ,int(deck));return false;
    }
    lastZ=h;n++;
   }
  }
 }
 for(const P& p:{Techno::point(12.,7.),Techno::point(27.7,6.),Techno::point(8.,17.6),Techno::point(23.,17.4)})
  if(roadClear(p,.24,cubeLevel(p),false))return false;
 UE_LOG(LogTemp,Display,TEXT("CUBE_THROUGH doors=2 walks=6 samples=%d step=%.3f"),n,maximum);
 return true;
}
