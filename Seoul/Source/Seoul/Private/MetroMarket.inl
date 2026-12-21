// Furniture on Baegun market's shared street. The names and wayfinding
// notices use the game's Hangul type atlas. Colours and dimensions of the
// canvas are approximations. Do not place boxes on the moving lane.
void marketAwning(Builder& b,const Block& block,int id,P a,P d){
 uint32 fabric=0;
 switch(id){
  case 920:case 925:case 875:fabric=0x245289;break;
  case 867:case 869:case 874:case 915:case 962:case 969:fabric=0xbc3947;break;
  case 868:case 878:case 885:case 887:case 959:case 961:fabric=0x207862;break;
  default:return;
 }
 const P mid=(a+d)*.5,u=(d-a).GetSafeNormal();
 const double width=(d-a).Size();
 if(width<2.5)return;
 // Find the public-facing edge, not a party wall or a courtyard.
 P facing=P::ZeroVector;
 double best=5.7;
 for(int j=0;j<8;j++){
  const auto& leg=network.links[SeoulMarket::west[j]];
  P left=planar(network.nodes[leg.a].p);
  P delta=planar(network.nodes[leg.b].p)-left;
  P off=left+delta*project(mid,left,delta)-mid;
  if(off.Size()>=best)continue;
  best=off.Size();facing=off.GetSafeNormal();
 }
 const P n(u.Y,-u.X);
 if((n|facing)<.865||best<2.47||best>=5.7)return;
 const FColor old=b.color;
 int count=FMath::Max(1,FMath::RoundToInt(width/4.23));
 for(int k=0;k<count;k++){
  double r=width/count;
  P p=a+u*(r*(k+.5));
  double height=FMath::Max(terrain(p-u*(.48*r)),terrain(p+u*(.48*r)))+2.63;
  if(height+.25>block.top)height=block.top-.26;
  if(height<terrain(p)+2.28)continue;
  double reach=FMath::Clamp(best-2.,.47,1.37);
  P lip=p+n*reach;
  P flank=u*(r*.5-.029);
  V na=pos(p-flank+n*.035,height+.218),nb=pos(p+flank+n*.035,height+.218);
  V la=pos(lip-flank,height-.224),lb=pos(lip+flank,height-.224);
  b.ink(fabric);
  b.face(MetalTint,na,la,lb,nb);
  b.face(MetalTint,na,nb,lb,la);
  b.beam(MetalTint,lip,u,height-.401,r-.058,.039,.183);
  b.beam(Paint,lip+n*.021,u,height-.388,r-.066,.008,.018);
  b.beam(Slate,p+n*.068,u,height+.192,r-.064,.106,.086);
  for(double sign:{-1.,1.}){
   V qa=sign>0?na:nb,qb=sign>0?la:lb;
   V fall(0.,0.,.037);
   b.face(Metal,qa,qb,qb-fall,qa-fall);
   b.face(Metal,qa,qa-fall,qb-fall,qb);
  }
  if((id==961||id==920||id==869)&&r>2.9)
   sinwolText(b,lip+n*.024,-u,height-.358,1.2,.115,0xf9f4e3,{736,1165,989,1240}); // 백운시장
 }
 b.color=old;
}
void marketSign(Tile& t,Builder& b,P a,P dir){
 const FColor saved=b.color;
 const P side(-dir.Y,dir.X);
 P foot=a+dir*4.79-side*2.46;
 double soil=terrain(foot);
 b.beam(Metal,foot,side,soil-.19,.063,.073,2.86);
 auto disk=[&](double amount,double radius,uint32 color){
  b.ink(color);
  V c=pos(foot-dir*amount,soil+2.36);
  auto ray=[&](double f){return c+pos(side*(radius*cos(f)),radius*sin(f));};
  for(int j=0;j<32;j++){
   V p=ray(j*2.*PI/32.),q=ray((j+1)*2.*PI/32.);
   // Never force vertical faces to point skyward. At this distance a
   // tiny normal.z can reverse the winding of individual fan sectors.
   b.face(MetalTint,c,p,q,q,P(0,0),P(1,1),true,false);
   b.face(MetalTint,c,q,p,p,P(0,0),P(1,1),true,false);
  }
 };
 disk(.042,.349,0xd41e32);
 b.beam(Paint,foot-dir*.051,side,soil+2.284,.532,.01,.152);
 sinwolText(b,foot-dir*.062,side,soil+2.302,.48,.116,0xb61325,{1318,1224,174,1316}); // 진입금지
 b.beam(Paint,foot-dir*.056,side,soil+1.751,.66,.04,.209);
 sinwolText(b,foot-dir*.083,side,soil+1.782,.58,.14,0x242833,{1219,733,1588,1714}); // 일방통행
 t.posts.Add(foot);b.color=saved;
}
// No artificial crossing signal. The yellow and white diagonal marking is
// a traffic-calming band. No elevation or published hump height inferred.
template<class Vertex>
static void marketPaving(Builder& b,bool main,double distance,double from,double to,double half,Vertex&& pt){
 const FColor old=b.color;
 b.ink(main?0xa49e94:0xa49b8c);
 b.face(main?CivicStone:Road,pt(from-.008,-half,.006),pt(to+.008,-half,.006),pt(to+.008,half,.006),pt(from-.008,half,.006),
        P((distance+from)*.24,-half*.24),P((distance+to)*.24,half*.24),false,true);
 for(double sign:{-1.,1.}){
  double edge=sign*half;
  b.face(Concrete,pt(from,edge,.012),pt(to,edge,.012),pt(to,edge-sign*.21,.012),pt(from,edge-sign*.21,.012),
         P(0.,0.),P(1.,.31),false,true);
 }
 double x=FMath::Max(from,3.4-distance),y=FMath::Min(to,5.73-distance);
 if(main&&y>x+.0001){
  const double edge=half-.17;
  for(int k=-10;k<8;k++){
   auto off=[&](double station,double d){
    return FMath::Clamp(k*.515+.355*(distance+station-4.59)+d,-edge,edge);
   };
   // Split each stripe at the two side edges instead of stretching it.
   double v[6]={x,y,0,0,0,0};int count=2;
   for(double e:{-edge,edge})for(double d:{0.,.515}){
    double f=4.59-distance+(e-k*.515-d)/.355;
    if(f>x&&f<y)v[count++]=f;
   }
   std::sort(v,v+count);
   for(int q=1;q<count;q++){
    double c=v[q-1],d=v[q];
    double l=off(c,0.),r=off(c,.515),m=off(d,0.),n=off(d,.515);
    if(d-c<.0001||FMath::Max(r-l,n-m)<.0001)continue;
    int mat=MetalTint;
    b.ink(k%2==0?0xeee6d9:0xe0a334);
    V p0=pt(c,l,.026),p1=pt(d,m,.026),p2=pt(d,n,.026),p3=pt(c,r,.026);
    if(n-m>.0001)b.tri(mat,p0,p1,p2);
    if(r-l>.0001)b.tri(mat,p0,p2,p3);
   }
  }
 }
 b.color=old;
}
// Test both directions on the small lane and the legal direction past
// the stalls. Walkers are not subject to a motor vehicle restriction.
bool checkMarket(){
 const double oldX=car.x,oldY=car.y,oldZ=lastZ,oldHeading=car.heading;
 const bool wasOnFoot=car.walking;
 car.walking=false;
 int obstructions=0,steps=0,wrong=0;
 double worst=0.;
 auto strip=[&](int arc){
  const auto& link=network.links[arc];
  const int n=FMath::Max(2,FMath::CeilToInt(link.len/.154));
  const auto heading=network.dir(arc);
  car.heading=atan2(heading.y,heading.x);
  for(int i=0;i<=n;i++){
   const P p=planar(network.laneAt(arc,link.len*i/n));
   car.x=p.X;car.y=p.Y;
   if(!pilotStream(p))return false;
   if(!i)lastZ=terrain(p)+.106;
   bool deck=false;
   double h=surface(p,deck);
   bool clear=roadClear(p,1.076,h,deck);
   if(!clear||FMath::Abs(h-lastZ)>.21){
    if(++obstructions<=10)UE_LOG(LogTemp,Display,TEXT("MARKET_HOLD link=%d xy=%.2f,%.2f previous=%.3f now=%.3f id=%d free=%d"),
           arc,p.X,p.Y,lastZ,h,int(deck),int(clear));
   }
   worst=FMath::Max(worst,FMath::Abs(h-lastZ));lastZ=h;steps++;
  }
  return true;
 };
 for(int i=7;i>=0;i--){
  int in=SeoulMarket::east[i],out=SeoulMarket::west[i];
  if(network.activeLink(in)||pilotRules.accepts(network,in)||!network.activeLink(out)||!pilotRules.accepts(network,out))++wrong;
  if(!strip(out))return false;
 }
 for(int i=0;i<4;i++)if(!strip(SeoulMarket::south[i])||!strip(SeoulMarket::north[3-i]))return false;
 car.x=oldX;car.y=oldY;lastZ=oldZ;car.heading=oldHeading;car.walking=wasOnFoot;
 UE_LOG(LogTemp,Display,TEXT("MARKET_CLEAR links=16 steps=%d obstructions=%d wrong=%d largest_step=%.3f"),steps,obstructions,wrong,worst);
 return steps>1600&&obstructions==0&&wrong==0;
}
