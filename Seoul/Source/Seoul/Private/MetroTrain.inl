#include "MetroRailPeople.inl"
void buildUnit(RailBody& unit,const Track& r,int carIndex){
 Builder b(V::ZeroVector);
 const int steel=0xc8cece,trim=0x293239,seat=r.line==2?0x417796:0x506e9b;
 const bool cab=carIndex==0,tail=carIndex==ElevatedRail::cars-1;
 auto box=[&](double x,double y,double z,double l,double w,double h,uint32 c,int m=Heritage){
  b.ink(c);b.beam(m,P(x,y),P(1,0),z,l,w,h);
 };
 box(-7.444,0,3.303,.041,1.45,.343,0x172126);
 for(int side:{-1,1}){
  box(4.3,side*1.551,3.374,1.478,.04,.239,0x101716);
  box(0,side*.594,1.476,18.71,.028,.004,0x7c817c);
  for(int j=-2;j<=2;j++){
   double x=j*4.28;
   for(int k=-3;k<=3;k++)box(x+k*.22,side*1.454,3.568,.147,.017,.045,0x4b5865);
   if(FMath::Abs(j)<2)for(int k=-2;k<3;k++)box(x+k*.489,side*1.172,1.951,.018,.488,.01,0x274e6e);
  }
  for(int j=0;j<4;j++){
   double x=(j-1.5)*4.28;
   box(x,side*1.26,1.477,1.53,.09,.013,0xffc23f,Acrylic);
   box(x,side*1.439,3.592,1.53,.02,.088,r.color(),Acrylic);
   for(int k=-3;k<=3;k++)box(x+.191*k,side*1.42,3.58,.04,.053,.103,0xf1f2ed,Acrylic);
  }
 }
 box(0,0,1.03,19.29,3.08,.42,0x62686a);
 box(0,0,1.42,19.2,3.03,.055,0xb0af9e,Acrylic);
 box(0,0,3.84,19.25,3.05,.25,steel);
 box(0,0,3.79,19.15,3.,.06,0xf1eddb,Acrylic);
 box(0,0,.57,9.43,2.54,.57,0x3a4147);
 for(int i:{-1,1}){
  box(i*4.81,0,4.09,4.18,2.23,.28,0x959b99);
  for(int a=-6;a<=6;a++)box(i*4.81+a*.25,0,4.37,.155,1.8,.021,0x4b545b,MetalTint);
  box(i*6.54,0,.71,3.56,2.35,.55,0x333a42);
  for(int j:{-1,1}){
   double x=i*6.54+j*1.07;
   box(x,0,.69,.18,2.59,.18,trim,MetalTint);
   for(int side:{-1,1}){
    b.ink(0x515760);
    for(int k=0;k<14;k++){
     auto v=[&](int m,double y){double a=2.*PI*m/14;return V(x+.421*cos(a),side*.75+y,.748+.421*sin(a));};
     b.face(MetalTint,v(k,-.091),v(k,.091),v(k+1,.091),v(k+1,-.091));
     b.face(Heritage,v(k,.09*side),v(k+1,.09*side),V(x,.84*side,.75),V(x,.84*side,.75),P(0,0),P(1,1),true);
    }
    box(x,side*1.08,.71,.55,.29,.29,0x596166);
   }
  }
 }
 if(carIndex==1||carIndex==4){
  for(double side:{-.38,.38}){
   auto arm=[&](double x1,double z1,double x2,double z2){
    b.ink(0x48555b);b.face(Heritage,V(x1,side,z1),V(x2,side,z2),V(x2,side,z2+.08),V(x1,side,z1+.08));
   };
   arm(-.93,4.09,.94,4.66);arm(.94,4.66,-.36,5.22);
  }
  box(-.36,0,5.27,.135,1.82,.09,0x484851,MetalTint);
 }
 for(int side:{-1,1}){
  auto wall=[&](double x,double z,double w,double h,uint32 c,int m=Heritage,double offset=1.5,double d=.078){
   box(x,side*offset,z,w,d,h,c,m);
  };
  wall(0,1.01,19.32,.39,steel);
  wall(0,3.56,19.32,.31,steel);
  wall(0,3.67,19.34,.078,r.color(),Acrylic,1.55,.022);
  wall(0,3.82,19.15,.11,0xe5e9e5,Acrylic,1.38,.18);
  box(0,.666*side,3.745,18.83,.176,.065,0xfff6df,Light);
  box(0,.873*side,3.352,17.51,.04,.04,0xc3c2be,MetalTint);
  for(int i=-4;i<=4;i++){
   box(i*1.94,.87*side,3.35,.039,.038,.422,0xc4c5bd);
   for(double h:{-.36,.36}){
    box(i*1.94+h,.87*side,3.127,.026,.026,.222,0x96a1a0);
    box(i*1.94+h,.87*side,3.019,.14,.034,.027,0xf6d48b,Acrylic);
    for(double k:{-.059,.059})box(i*1.94+h+k,.87*side,3.04,.024,.026,.097,0xe8e1d8);
   }
  }
  for(int i=-2;i<=2;i++){
   bool end=FMath::Abs(i)==2;
   double x=end?(i<0?-8.52:8.52):i*4.28,w=end?2.28:2.78;
   wall(x,1.4,w,.904,steel);wall(x,3.35,w,.215,steel);
   wall(x,1.68,w,.349,r.color(),Acrylic,1.548,.024);
   wall(x,1.5,w,.11,0x657176,MetalTint,1.55,.024);
   for(int j:{-1,1}){
    wall(x+j*(w*.5-.11),2.29,.23,1.08,steel);
    wall(x+j*(w*.5-.255),2.29,.073,1.08,trim);
   }
   wall(x,2.286,w-.38,.062,trim);wall(x,3.289,w-.38,.073,trim);
   wall(x,2.306,.05,1.03,trim);
   b.ink(0x234660);
   b.face(AtriumPane,V(x-w*.5+.23,1.51*side,2.3),V(x+w*.5-.23,1.51*side,2.3),V(x+w*.5-.23,1.51*side,3.34),V(x-w*.5+.23,1.51*side,3.34));
   if(end&&(i>0?cab:tail))continue;
   wall(x,1.5,w-.19,.34,0x80888b,Heritage,1.22,.43);
   wall(x,1.85,w-.17,.107,i<0&&end?0x9f4762:seat,Acrylic,1.16,.51);
   wall(x,1.95,w-.2,.397,seat,Acrylic,1.39,.103);
   for(int j:{-1,1})wall(x+j*(w*.5-.035),1.47,.05,2.27,0xb2bebc,MetalTint,.932,.048);
  }

 }
 for(int end:{-1,1}){
  bool lead=end>0?cab:tail;
  double x=9.61*end;
  if(!lead){
   box(x,0,1.38,.092,3.05,2.52,0xa1a6a1);
   box(x,0,1.47,.124,1.05,2.08,0x434b4c);
   box(x,0,2.29,.13,.854,1.015,0x182124);
   box(9.765*end,0,1.17,.292,1.51,2.65,0x222729);
   continue;
  }
  box(x,0,1.01,.23,3.03,1.29,r.color(),Acrylic);
  box(x,0,2.284,.26,3.,.116,0x151e21);
  box(x,0,3.39,.25,3.,.613,0x192126);
  box(x+.146*end,0,3.462,.053,2.23,.382,0x080c10);
  box(x+.14*end,0,3.868,.061,2.38,.034,0x89979d,MetalTint);
  box(x+.115*end,0,2.259,.078,2.82,.047,0xe5e9e7);
  box(x+.115*end,0,1.394,.093,2.88,.033,0xdfe8e2);
  box(x+.172*end,0,1.495,.107,1.049,.302,0x161d23);
  for(int j=-1;j<=1;j++)box(x+.245*end,0,1.606+.071*j,.066,.973,.021,0x858b8b,MetalTint);
  for(int j:{-1,1}){
   box(x+.219*end,j*.783,1.444,.057,.125,.035,0xffedca,cab?Light:RedLight);
   box(x+.202*end,j*1.346,1.918,.037,.117,.042,0xf6bd51,Acrylic);
   box(x+.217*end,j*.866,1.078,.04,.226,.163,0x0d171c);
   box(x+.219*end,j*1.197,1.078,.04,.231,.163,0x0d171c);
   box(x+.169*end,j*1.389,2.281,.062,.059,1.116,0x93a19a,MetalTint);
   b.ink(0x192326);
   auto edge=[&](double y,double z){return V(x+.144*end,j*y,z);};
   b.face(Heritage,edge(.36,2.38),edge(.39,2.38),edge(1.04,2.836),edge(1.015,2.836));
   b.face(Heritage,edge(.84,2.578),edge(.867,2.578),edge(1.171,3.09),edge(1.15,3.09));
   box(x+.193*end,j*.36,2.38,.064,.091,.044,0x192523);
  }
  box(9.847*end,0,1.026,.243,.42,.23,0x181a1f);
  box(9.927*end,0,1.059,.189,.302,.212,0x494f53,MetalTint);
  box(x,0,3.91,.282,2.565,.124,steel);
  box(x,0,1.048,.42,2.75,.307,0x313a3a);
  box(x,0,.65,.28,2.5,.419,0x53585d);
  box(x-.47*end,0,2.11,.84,2.91,.24,0x252d34);
  for(int j:{-1,1}){
   box(x,1.415*j,2.34,.22,.23,1.08,0x142025);
   box(x+end*.154,j*1.03,1.586,.13,.71,.307,trim);
   box(x+end*.23,j*1.03,1.649,.021,.532,.137,0xffeabc,cab?Light:RedLight);
   for(double l:{.23,.71})box(x-.586*end,l*j,2.34,.27,.286,.035,0x58a3a1,Acrylic);
  }
  b.ink(0x172834);b.face(AtriumPane,V(x,-1.423,2.32),V(x,1.423,2.32),V(x,1.423,3.5),V(x,-1.423,3.5));
  box(x,0,2.32,.12,.067,1.119,trim);
  box(7.523*end,0,1.465,.071,3.,2.31,0xb6bdb9);
  box(7.58*end,0,2.19,.216,.821,1.02,0x263137);
 }

 for(int half=-2;half<2;half++){
  Builder movable(V::ZeroVector);Builder& d=half<0?b:movable;int sign=half%2?1:-1;
  for(int j=0;j<4;j++){
   double x=(j-1.5)*4.28+sign*.3735;
   int side=half<0?-1:1;{
    auto leaf=[&](double dx,double z,double w,double h,uint32 c,int mat=Heritage,double off=1.53,double depth=.075){
     d.ink(c);d.beam(mat,P(x+dx,side*off),P(1,0),z,w,depth,h);
    };
    leaf(0,1.4,.742,.923,steel);leaf(0,3.29,.742,.278,steel);
    leaf(0,1.68,.742,.349,r.color(),Acrylic,1.577,.016);
    for(int k:{-1,1})leaf(k*.305,2.32,.131,.98,0x697478);
    leaf(-.356*sign,1.43,.032,2.13,trim,Heritage,1.564,.05);
    leaf(0,2.194,.204,.075,0xffba46,Acrylic,1.575,.025);
    d.ink(0x233c56);d.face(AtriumPane,V(x-.27,1.536*side,2.29),V(x+.27,1.536*side,2.29),V(x+.27,1.536*side,3.32),V(x-.27,1.536*side,3.32));
   }
  }
  if(half<0)continue;
  if(!half)unit.shell=b.finish(owner);
  unit.panels[half]=d.finish(owner,false);
  unit.panels[half]->AttachToComponent(unit.shell,FAttachmentTransformRules::KeepRelativeTransform);
 }
}
void removeStock(){
 if(stockLine<0)return;
 for(auto& consist:stock)for(auto& unit:consist){
  for(auto* panel:unit.panels)panel->DestroyComponent();unit.shell->DestroyComponent();unit={};
 }
 stockLine=-1;
}
V stockPoint(const Track& r,double s,int way)const{return r.point(s,way*ElevatedRail::lateral,0);}
void placeTrain(int which,const Track& r,const RailPose& q){
 for(int i=0;i<ElevatedRail::cars;i++){
  auto& carUnit=stock[which][i];
  double s=ElevatedRail::centre(q.s,q.heading,i);
  if(r.underCover(s)){
   carUnit.shell->SetVisibility(false,true);continue;
  }
  auto a=stockPoint(r,s-6.54,q.heading),b=stockPoint(r,s+6.54,q.heading);
  V centre=(a+b)*.5;
  double gap=(centre-pos(here(),lastZ)).Size();
  if(gap<ambientDistance){ambientDistance=gap;ambientVelocity=q.speed;}
  bool visible=gap<1560.;
  carUnit.shell->SetVisibility(visible,true);
  if(!visible)continue;
  carUnit.shell->SetWorldLocationAndRotation(centre*100.,((b-a)*q.heading).Rotation());
  for(int k=0;k<2;k++)carUnit.panels[k]->SetRelativeLocation(V((k?1:-1)*75.*q.doors,9.*FMath::Min(1.,q.doors*15.),0));
 }
}
double opposingClock=0;
void railTick(double dt){
 ambientDistance=1.e7;backgroundTime+=dt;
 if(!onTrain&&railMenu)return;
 int route=-1;double near=1610.;
 for(auto& span:spans){
  double d=(span.middle-here()).Size();
  if(d<near){route=span.line;near=d;}
 }
 if(onTrain)route=departures[railSelection].line;
 if(route!=stockLine){
  removeStock();
  if(route<0)return;
  stockLine=route;
  for(auto& consist:stock)for(int j=0;j<ElevatedRail::cars;j++)buildUnit(consist[j],tracks[route],j);
 }
 if(route<0)return;
 auto& r=tracks[route];
 for(int i=0;i<2;i++){
  int way=i?-1:1;
  auto q=onTrain?(way==riderInfo.heading?riderInfo:ambientTrain(r,opposingClock,way)):
   ambientTrain(r,backgroundTime+(i?83.:23.)+route*37.,way);
  placeTrain(i,r,q);
 }
}
bool catchTrain(){
 auto d=departures[railSelection];auto& r=tracks[d.line];
 P p=r.groundAt(r.stations[d.from].s);
 aerial=false;
 if(!jump(p,-1))return false;
 activeRail=railSelection;railMenu=false;onTrain=true;railLeave=false;hide=false;railView=0;
 railTime=r.departure(d.from,d.way)+1.68;
 opposingClock=r.departure(d.from+d.way,-d.way)+3.38;
 riderInfo=trainPose(r,railTime,d.way,false);
 railCameraTick(0);
 return true;
}
void alight(){
 auto& r=tracks[departures[railSelection].line];
 int next=riderInfo.from+riderInfo.heading;
 int i=riderInfo.from;
 if(r.stations.IsValidIndex(next)&&riderInfo.into>r.leg(i,riderInfo.heading)*.5)i=next;
 idleRail();onTrain=false;railLeave=false;hide=false;
 if(!jump(r.groundAt(r.stations[i].s),-1))jump(stops[12].point,12);
 flash(r.stations[i].latin+TEXT("    /    I   Elevated trains"),3.);
 bustle(0);camera(0);
}
void railCameraTick(double dt){
 auto d=departures[railSelection];auto& r=tracks[d.line];
 railTime+=dt;opposingClock+=dt;
 riderInfo=trainPose(r,railTime,d.way,false);
 int way=d.way;
 double s=ElevatedRail::centre(riderInfo.s,way,0);
 V centre=stockPoint(r,s,way);car.x=centre.X;car.y=centre.Y;lastZ=centre.Z;
 V dir=r.dir(s)*way;car.heading=atan2(dir.Y,dir.X);
 if(railLeave&&riderInfo.stopAge>=1.45){alight();return;}
 stream(here());bustle(dt);updateIn-=dt;if(updateIn<=0)locate();
 owner->CarBody->SetVisibility(false,true);owner->SetActorLocation(centre*100.);
 lightStreet();
 V eye,target;
 auto* lead=stock[way<0?1:0][0].shell;
 travellers(r,lead,dt);
 auto local=[&](double x,double y,double z){return lead->GetComponentTransform().TransformPosition(V(x,y,z)*100.)*.01;};
 bool platform=riderInfo.stopAge>=0;
 if(railView==0){
  double end=platform?0:r.leg(riderInfo.from,way)-riderInfo.into;
  double outreach=ElevatedRail::smooth((FMath::Min(riderInfo.into,end)-56.)/65.);
  double side=.37+outreach*.993;
  eye=stockPoint(r,s+way*20.,way)+V(-dir.Y,dir.X,0.)*(side*7.2)+V(0,0,3.07+outreach*3.62);
  target=local(-6.,0.,2.04);
 }else if(railView==1){
  eye=local(8.27,.53,2.898);target=local(20.,.73,1.87);
 }else if(railView==2){
  eye=local(4.14,.23,2.83);target=local(5.1,3.2,2.67);
 }else if(railView==3){
  eye=local(6.74,-.19,2.94);target=local(-3.74,.41,2.57);
 }else if(railView==4){
  V v=r.dir(riderInfo.s)*way;
  eye=r.at(riderInfo.s)+V(v.Y,-v.X,0.)*77.+v*51.+V(0,0,37.);
  target=r.at(riderInfo.s);
 }else if(railView==5){
  eye=local(-.23,-.17,2.8);target=local(.88,-3.9,2.47);
 }else{
  eye=local(.19,3.97,2.97);target=local(1.36,1.,2.55);
  if(!platform){eye=local(.16,-.31,2.847);target=local(2.14,1.93,2.71);}
 }
 if(!platform&&railView!=4&&railView!=0){
  double t=railTime,amplitude=riderInfo.speed*.001;
  V shift(-dir.Y,dir.X,0);
  eye+=shift*(sin(4.6*t)*amplitude)+V(0,0,sin(7.3*t)*amplitude*.54);
 }
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());
 owner->Eye->SetFieldOfView(railView==1?80:railView==3?93:railView==4?73:railView==0?71:72);
}
void railInput(APlayerController* pc,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 if(railMenu){
  if(hit(EKeys::I)||hit(EKeys::Escape)){if(onTrain)railSelection=activeRail;railMenu=false;return;}
  int move=int(hit(EKeys::Down))-int(hit(EKeys::Up));
  int way=(hit(EKeys::Left)||hit(EKeys::Right))?1:0;
  const int options=departures.Num();
  railSelection=((railSelection+2*move+options)%options)^way;
  if(hit(EKeys::Enter))catchTrain();
  return;
 }
 if(hit(EKeys::Escape)){alight();return;}
 if(hit(EKeys::I)){railMenu=true;return;}
 if(hit(EKeys::V))railView=(railView+1)%7;
 if(hit(EKeys::B))hide=!hide;
 if(hit(EKeys::J))illuminate((mood+1)%3);
 if(hit(EKeys::N)){muted=!muted;owner->StreetMix->SetVolumeMultiplier(muted?0.f:.8f);}
 if(hit(EKeys::E)){
  if(riderInfo.stopAge>0){alight();return;}
  railLeave=!railLeave;
 }
 railCameraTick(FMath::Min(dt,.14));audio(0,false);
}
double trainPhase=0,trainBass=0,axleTiming=0,airBand=0;
void trackAudio(int16* dest,int count){
 if(!onTrain&&ambientDistance>120.)return;
 double velocity=onTrain?riderInfo.speed:ambientVelocity;
 double gain=onTrain?.73:FMath::Min(.66,9./(ambientDistance+5.));
 for(int i=0;i<count;i++){
  constexpr double sample=1./SeoulAudio::Interior::Rate;
  trainPhase+=sample*2*PI*(86.+velocity*13.7);trainBass+=sample*2*PI*(29.+velocity*1.7);
  axleTiming+=velocity*sample;if(axleTiming>=18.)axleTiming-=18.;
  double hum=.027*sin(trainBass)+.013*sin(2*trainBass);
  airBand+=.21*(cabin.random()-airBand);
  double railSound=velocity*(.00156*sin(trainPhase)+.00068*sin(trainPhase*2.)+.0092*airBand);
  for(double x:{0.,2.14,12.3,14.44})if(axleTiming>x)railSound+=.011*velocity*exp(-4.2*(axleTiming-x))*sin(trainBass*2.17);
  double t=riderInfo.stopAge+i*sample;
  if(onTrain&&riderInfo.stopAge>=0){
   if(t>.23&&t<1.47)railSound+=.17*airBand*sin((t-.23)*2.53);
   if(t>3.48&&t<4.93&&tracks[stockLine].stations.IsValidIndex(riderInfo.from+riderInfo.heading)){double m=FMath::Fmod(t-3.48,.49);railSound+=.114*sin(2*PI*813*m)*exp(-7.9*m);}
   if(t>4.96&&t<6.32&&tracks[stockLine].stations.IsValidIndex(riderInfo.from+riderInfo.heading))railSound+=.18*airBand;
  }
  dest[i]=int16(FMath::Clamp((onTrain?.15:1.)*dest[i]+gain*25000.*(railSound+hum),-32000.,32000.));
 }
}
