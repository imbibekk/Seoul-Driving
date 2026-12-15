 // Geometry and movement share the same west-elevation reference frame.
 bool originalCorner=false,cornerReview=false;
 SejongWalk::Passage passage;
 UProceduralMeshComponent* spin[2]={};
 int replaced=0;
 P lobby(double u,double d)const{
  auto v=SejongWalk::world(u,d);return P(v.u,v.d);
 }
 bool readCorner(){
  if(originalCorner)return true;
  Bytes f;if(!f.load(TEXT("Corner.bin"))||f.i()!=0x434f5231)return false;
  P board=f.point(),axis=f.point();
  double height=f.f(),width=f.f(),depth=f.f();
  P centres[]={P(80,340),P(45.68,391.7),P(-16.32,-210.4)};
  auto plaque=[](Builder& b,P p,P u,double h,double w,double dh,int row,int pixels){
   b.color=FColor::White;
   P a=p-u*w*.5,c=p+u*w*.5;
   b.face(CornerType,pos(a,h-dh*.5),pos(c,h-dh*.5),pos(c,h+dh*.5),pos(a,h+dh*.5),P(.003,(row+pixels-2.)/1024.),P(.997,(row+2.)/1024.));
  };
  for(int k=0;k<3;k++){
   int count=f.i();if(count<2000||count>100000)return false;
   P p=centres[k];double z=terrain(p)+(k==2?-.133:.012);
   Builder b(pos(p,z));
   auto read=[&](){P v=f.point();double h=f.f();return pos(v,h+z);};
   int painted=0;
   for(int j=0;j<count;j++){
    uint32 c=f.i();int section=c>>24;
    if(section>4)return false;
    V a=read(),d=read(),e=read();
    int mats[]={k==0?Heritage:k==2||(c&0xff)>135?PalaceStone:Floodlit,AtriumPane,Light,KyoboRibbon,AtriumFinish};
    b.ink(c);b.face(mats[section],a,d,e,e,P(0,0),P(1,1),true);
    if(section>0)painted++;
   }
   if(k==0){
    plaque(b,board,axis,height+z,width,depth,0,384);
    // Reception counter. Front slats, monitors, trays and backlit wayfinding.
    auto fit=[&](double u,double d,double h,double w,double dz,double rise,unsigned tint,int mat=AtriumFinish){
     b.ink(tint);b.beam(mat,lobby(u,d),axis,h,w,dz,rise);
    };
    double mid=.48*SejongWalk::width;
    for(int i=-45;i<=45;i++)fit(mid+.072*i,10.79,.36,.044,.025,1.21,0x724231);
    fit(mid,10.78,1.54,6.57,.024,.031,0xf1bf85,Light);
    for(int i=-1;i<=1;i++){
     double x=mid+i*2.36;
     fit(x,11.25,1.658,.38,.27,.025,0x1d2327);
     fit(x,11.24,1.66,.047,.042,.28,0x393733);
     fit(x,11.27,1.753,.591,.061,.352,0x1a2324);
     fit(x,11.306,1.767,.565,.009,.326,0x396b79);
     fit(x+.18,11.63,1.658,.42,.16,.022,0x1c2021);
     fit(x+.61,11.01,1.658,.227,.27,.112,0xb99766);
     for(int card=0;card<7;card++)fit(x+.61,10.99+.014*card,1.76,.198,.012,.101+card*.012,card%2?0xe2dbb3:0x549398);
    }
    fit(mid,14.04,2.97,6.7,.12,.96,0x263336);
    plaque(b,lobby(mid,13.97),axis,3.45,6.4,.81,894,130);
    // A shallow ribbed oak ceiling around the two rows of luminaires.
    for(int i=0;i<120;i++)fit(.21+i*.382,11.6,6.615,.074,5.,.066,0x745039);
    for(int i=0;i<5;i++){
     double u=(i+.5)*SejongWalk::bay+1.84;
     fit(u+.43,14.0,1.28,.045,.11,.37,0xb4a683);
     fit(u-1.04,14.06,1.68,.36,.07,.16,0x423523);
     fit(u-1.04,14.02,1.78,.22,.02,.019,0xc6985d);
    }
    // Staggered granite slabs over the level part of the west apron.
    for(int i=0;i<29;i++)for(int j=0;j<29;j++){
     double u=-.83+i*1.7+(j%2)*.85;
     if(u<0||u>SejongWalk::width)continue;
     P at=lobby(u,-.41-j*.81);
     unsigned shade=(uint32(i)*751+uint32(j)*631+uint32(i*j)*37)%9;
     b.ink(0xa9a59e + shade*0x010101);b.beam(PalaceStone,at,axis,.115,1.69,.8,.055);
    }
    b.ink(0x444641);b.box(Heritage,P(90.5,337.4),87.05,46.,88.,.2);
    b.ink(0x817764);b.box(Heritage,P(94.3,328.4),87.2,17.,23.,4.1);
    for(int band=0;band<6;band++){b.ink(0x4d5557);b.box(Heritage,P(94.3,328.4),87.52+band*.62,17.26,23.26,.26);}
    plaque(b,P(89.65,384.96),P(1,0),84.82,12.,1.56,894,130);
   }else if(k==1)plaque(b,p+P(0,4.775),P(1,0),4.54+z,2.58,.62,384,240);
   else plaque(b,P(-16.32,-211.93),P(1,0),16.95,6.4,1.75,624,270);
   b.finish(owner);
   UE_LOG(LogTemp,Display,TEXT("CORNER_MESH site %d triangles %d special %d origin %.2f"),k,count,painted,z);
  }
  for(int slot=0;slot<2;slot++){
   P c=lobby(SejongWalk::centre(slot),1.47);
   Builder b(pos(c,.012));
   for(double a:{PI*.25,PI*.75}){
    P u(cos(a),sin(a));P l=c-u*1.286,r=c+u*1.286;
    b.ink(0x9baead);b.face(AtriumPane,pos(l,.42),pos(r,.42),pos(r,3.16),pos(l,3.16));
    b.ink(0x92816b);
    for(P w:{l,r})b.beam(AtriumFinish,w,u,.418,.05,.051,2.77);
    for(double h:{.42,1.35,3.14})b.beam(AtriumFinish,c,u,h,2.62,.063,.054);
   }
   spin[slot]=b.finish(owner,false);
  }
  return f.n==f.b.Num();
 }
 int specialBlock(const Block& b)const{
  if(originalCorner||b.lo.X<34||b.lo.X>65||b.lo.Y<285||b.lo.Y>390)return 0;
  if((b.lo-P(63.3,290.9)).GetAbsMax()<.03&&(b.hi-P(117.89,384.13)).GetAbsMax()<.03)return 1;
  if((b.lo-P(38.03,383.63)).GetAbsMax()<.03||(b.lo-P(41.62,387.76)).GetAbsMax()<.03)return 2;
  if((b.lo-P(35.54,357.59)).GetAbsMax()<.03)return 3;
  return 0;
 }
 bool cornerBlocked(P p,double r)const{
  if(originalCorner)return false;
  if(p.X>28&&p.X<125&&p.Y>275&&p.Y<410){
   auto a=SejongWalk::local(p.X,p.Y);
   if(a.u>=-1.-r&&a.u<=SejongWalk::width+1.+r&&a.d> -3.1-r&&a.d<16.){
    if(SejongWalk::blocked(a,r)||FMath::Abs(a.d)<.08+r||(r>.5&&a.d> -2.))return true;
   }
   P q=p-P(45.68,391.7);
   if(q.GetAbsMax()<=7.82+r)return true;
   if(FMath::Abs(q.X)<=1.9+r&&FMath::Abs(q.Y-8.35)<.47+r)return true;
  }
  if(p.Y< -155&&p.Y> -214&&p.X> -40&&p.X<5){
   auto a=SejongWalk::terrace(p.X,p.Y);
   if(a.d> -r&&a.d<48.7+r&&FMath::Abs(a.u)<14.86+r){
    if(r>.5)return true;
    if(a.d<47.7+r&&FMath::Abs(FMath::Abs(a.u)-14.5)<.27+r)return true;
   }
  }
  return false;
 }
 double raised(P p)const{
  if(const double level=plazaRise(p);level>0.)return level;
  if(originalCorner)return 0.;
  if(p.X> -40&&p.X<5&&p.Y< -158&&p.Y> -212)return SejongWalk::rise(SejongWalk::terrace(p.X,p.Y));
  if(p.X>38&&p.X<81&&p.Y>295&&p.Y<351){
   auto a=SejongWalk::local(p.X,p.Y);
   if(a.u>=0&&a.u<=SejongWalk::width&&a.d>=-23.5)return .034+.131*FMath::SmoothStep(-1.7,0.,a.d);
  }
  return 0.;
 }
 bool visitCourt(int place){
  P pt=place==0?lobby(1.5*SejongWalk::bay,-18.5):place==1?P(32.,404.5):P(-18.34,-159.8);
  if(!jump(place==0?P(24.,317.):place==1?P(25.,380.):P(13.,-118.),-1))return false;
  aerial=false;camera(0);
  if(!free(pt,.24))return false;
  car.walking=true;car.x=pt.X;car.y=pt.Y;car.speed=0;
  car.heading=place==0?-.00634264:place==1?-.74:-1.532;
  tilt=place==0?.29:place==1?.13:.155;orbit=0;
  bool deck=false;lastZ=surface(pt,deck,true);stream(pt,true);locate();camera(0);
  flash(place==0?TEXT("Kyobo   /   Walk ahead to the doors"):place==1?TEXT("Gojong monument"):TEXT("Gwanghwamun   /   Woldae"),3.);
  return true;
 }
 int entryDoor()const{
  if(!car.walking||aerial||originalCorner||passage.slot>=0)return -1;
  return SejongWalk::nearDoor(SejongWalk::local(car.x,car.y));
 }
 void useDoor(){
  if(entryDoor()<0)return;
  if(passage.begin(SejongWalk::local(car.x,car.y))){car.speed=0;tilt=orbit=0;notice=0;}
 }
 void throughDoor(double dt){
  int n=passage.slot;auto p=passage.advance(FMath::Min(.10,dt));
  P v=lobby(p.u,p.d);
  spin[n]->SetWorldRotation(FRotator(0.,FMath::RadiansToDegrees(passage.angle)-.3634,0));
  double target=(passage.sign==1?0.:PI)-.00634264;
  car.heading+=std::remainder(target-car.heading,2.*PI)*(1.-exp(-dt*6.));
  car.x=v.X;car.y=v.Y;bool deck=false;lastZ=surface(v,deck,true);
  if(passage.slot<0)flash(passage.sign==1?TEXT("Kyobo   /   Garden lobby"):TEXT("Sejong-daero"),2.);
 }
