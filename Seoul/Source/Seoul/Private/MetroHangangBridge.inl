// Hangang railway. Dimensions in metres. The centrelines and structural
// form come from the source records. Supports use the game clearance fit.
static bool railwayRegion(P p,double pad=0.){
 return p.X>=-2690.-pad&&p.X<=-1700.+pad&&p.Y>=5480.-pad&&p.Y<=6595.+pad;
}
static bool railwaySide(P p,double radius,double top,P mid,P normal,double half,double depth,double h){
 if(h>top+.13||(p-mid).GetAbsMax()>half+depth+radius+.24)return false;
 const P d=p-mid;
 const double u=FMath::Max(0.,FMath::Abs(d|normal)-half);
 const double v=FMath::Max(0.,FMath::Abs(d.X*normal.Y-d.Y*normal.X)-depth);
 return u*u+v*v<=radius*radius;
}
bool railwayHit(P p,double radius,double h,bool afloat=false)const{
 if(!namsanActive||!railwayRegion(p,radius))return false;
 for(const auto& s:SeoulRail::piers){
  if(FMath::Abs(s.x-p.X)>radius+6.4)continue;
  if(railwaySide(p,radius,s.top,P(s.x,s.y),P(s.ux,s.uy),s.r,1.46,h))return true;
 }
 if(afloat)return false;
 for(const auto& v:SeoulRail::banks){
  if(!v.solid||FMath::Abs(v.x-p.X)>radius+18.)continue;
  const P a(v.x,v.y),d=P(v.ex,v.ey)-a;
  if(railwaySide(p,radius,v.z+1.1,a+d*.5,d.GetSafeNormal(),d.Size()*.5,v.half-.085,h))return true;
 }
 return false;
}
static bool beneathRail(P p){
 if(!railwayRegion(p,5.))return false;
 for(const auto& s:SeoulRail::spans){
  if(p.X<FMath::Min(s.x,s.ex)-8.5||p.X>FMath::Max(s.x,s.ex)+8.5)continue;
  const P a(s.x,s.y),d=P(s.ex,s.ey)-a;
  const double t=FMath::Clamp(((p-a)|d)/d.SizeSquared(),0.,1.);
  if((p-a-d*t).Size()<FMath::Lerp(s.half,s.other,t)+1.7)return true;
 }
 for(const auto& v:SeoulRail::banks){
  const P a(v.x,v.y),d=P(v.ex,v.ey)-a;
  if((p-a-d*FMath::Clamp(((p-a)|d)/d.SizeSquared(),0.,1.)).Size()<v.half+1.7)return true;
 }
 return false;
}
// A member is a closed rectangular section in its own 3D coordinate frame.
static void railBeam(Builder& b,int material,V a,V c,double width,double depth){
 const V axis=(c-a).GetSafeNormal();
 if(axis.SizeSquared()<.81)return;
 const V side=(axis^(FMath::Abs(axis.Z)<.93?V(0.,0.,1.):V(0.,1.,0.))).GetSafeNormal();
 const V u=side*(width*.5),v=(axis^side)*(depth*.5);
 const V corners[]={-u-v,u-v,u+v,-u+v};
 for(int j=0;j<4;++j){
  const V p=corners[j],q=corners[(j+1)%4];
  b.face(material,a+p,a+q,c+q,c+p,P(0.,0.),P((c-a).Size()*.44,width*.8));
 }
 b.face(material,a+corners[3],a+corners[2],a+corners[1],a+corners[0]);
 b.face(material,c+corners[0],c+corners[1],c+corners[2],c+corners[3]);
}
static void railBed(Builder& b,int line,P a,P e,double low,double high,double start,double finish,bool detailed){
 const P axis=(e-a).GetSafeNormal(),u(-axis.Y,axis.X);
 const double l=(e-a).Size();
 auto at=[&](double f,double side,double height){
  return pos(a+(e-a)*f+u*side,FMath::Lerp(low,high,f)+height);
 };
 const uint32 steel=line==2?0x358975:line==3?0x87999c:line==0?0x328473:0x579785;
 const double z=1.56;
 b.ink(steel);
 b.face(MetalTint,at(0.,-start,.0),at(0.,start,.0),at(1.,finish,.0),at(1.,-finish,.0),P(0,0),P(l*.24,2.));
 b.face(Slate,at(0.,-start,z),at(1.,-finish,z),at(1.,finish,z),at(0.,start,z),P(0,0),P(l*.21,2.),false,true);
 for(double s:{-1.,1.}){
  const double r0=s*(start-.075),r1=s*(finish-.075);
  railBeam(b,MetalTint,at(0.,r0,z*.5),at(1.,r1,z*.5),.16,z);
  railBeam(b,MetalTint,at(0.,r0,z-.084),at(1.,r1,z-.084),.31,.19);
  railBeam(b,MetalTint,at(0.,r0,.12),at(1.,r1,.12),.296,.21);
  if(!detailed)continue;
  for(double h:{z+.21,z+.96})railBeam(b,Metal,at(0.,r0,h),at(1.,r1,h),.083,.084);
  int count=FMath::CeilToInt(l/2.35);
  for(int j=0;j<count;++j){
   double f=(j+.41)/count,offset=FMath::Lerp(r0,r1,f);
   railBeam(b,MetalTint,at(f,offset,z-.08),at(f,offset,z+1.),.084,.08);
  }
  // 1,435 mm between the inner rail faces on each mapped track.
  for(int track=0;track<(line>=2?2:1);++track){
   double across=(line>=2?(track?2.19:-2.19):0.)+s*.753;
   railBeam(b,Metal,at(0.,across,z+.14),at(1.,across,z+.14),.071,.16);
  }
 }
 if(!detailed)return;
 b.ink(line==3?0x677579:0x235c55);
 const int ties=FMath::CeilToInt(l/4.25);
 for(int j=0;j<ties;++j){
  const double t=(j+.5)/ties,half=FMath::Lerp(start,finish,t);
  railBeam(b,MetalTint,at(t,-half,.062),at(t,half,.062),.211,.124);
 }
 for(double s:{-1.,1.})
  railBeam(b,MetalTint,at(0.,s*start*.48,.034),at(1.,s*finish*.48,.034),.38,.066);
}

static void railTruss(Builder& b,const SeoulRail::Span& s,bool detailed){
 const P begin(s.x,s.y),edge=P(s.ex,s.ey)-begin;
 const P v=P(-edge.Y,edge.X).GetSafeNormal();
 const bool twin=s.kind==2;
 const int n=s.panels;
 auto point=[&](double j,double sign,double rise){
  double t=j/n;
  return pos(begin+edge*t+v*sign*(FMath::Lerp(s.half,s.other,t)-.39),FMath::Lerp(s.low,s.high,t)+1.75+rise);
 };
 auto crown=[&](int k){
  if(!twin)return 7.64;
  auto node=[&](int col){return col<9&&col%3!=0?12.04:8.36;};
  double t=double(k)/n;
  return FMath::Lerp(node(s.id),node(s.id+1),t)-((s.id%3==1&&s.id<9)?2.64:1.06)*4.*t*(1.-t);
 };
 const uint32 color=s.line==2?0x388c76:s.line==3?0x8b9fa4:s.line?0x67a796:0x409082;
 b.ink(color);
 for(int j=0;j<n;j++){
  for(double side:{-1.,1.}){
   V base=point(j,side,0.),step=point(j+1,side,0.);
   V up=point(j,side,crown(j)),next=point(j+1,side,crown(j+1));
   railBeam(b,MetalTint,up,next,.59,.55);
   railBeam(b,MetalTint,base,step,.55,.43);
   railBeam(b,MetalTint,base,up,.35,j?.285:.5);
   if(j==n-1)railBeam(b,MetalTint,step,next,.35,.42);
   if(twin||j%2==0)railBeam(b,MetalTint,base,next,.29,.39);
   if(twin||j%2==1)railBeam(b,MetalTint,up,step,.27,.372);
   if(detailed){
    const V accent=pos(v*side*.181,0.);
    railBeam(b,MetalTint,base+accent,next+accent,.094,(twin||j%2==0)?.086:.05);
    auto plate=[&](V p,double height){
     b.ink(s.line==3?0x879599:0x337963);
     b.beam(MetalTint,P(p.X,p.Y)+v*side*.221,edge.GetSafeNormal(),p.Z-height*.5,1.05,.079,height);
     b.ink(color);
    };
    plate(base,.91);plate(up,1.01);
   }
  }
  V a=point(j,-1.,crown(j)),b1=point(j,1.,crown(j));
  railBeam(b,MetalTint,a,b1,.32,.32);
  if(detailed){
   railBeam(b,MetalTint,a,point(j+1,1.,crown(j+1)),.128,.135);
   railBeam(b,MetalTint,b1,point(j+1,-1.,crown(j+1)),.128,.135);
   if(j==0||j==n-1)for(double side:{-1.,1.})
    railBeam(b,MetalTint,point(j,side,crown(j)-1.54),point(j,side*.58,crown(j)),.26,.27);
  }
 }
}
void railway(Builder& b,FIntPoint key,bool detailed){
 if(!namsanActive||key.X< -3||key.X> -2||key.Y<5||key.Y>6)return;
 auto tint=b.color;
 for(const auto& s:SeoulRail::spans){
  const P a(s.x,s.y),e(s.ex,s.ey);
  if(cell((a+e)*.5)!=key)continue;
  railBed(b,s.line,a,e,s.low,s.high,s.half,s.other,detailed);
  if(s.kind)railTruss(b,s,detailed);
 }
 for(const auto& c:SeoulRail::piers){
  const P p(c.x,c.y),u(c.ux,c.uy);
  if(cell(p)!=key)continue;
  double ground=riverFloor(p,terrain(p))-.63;
  if(channelGap(p))ground=FMath::Min(ground,Han::surface(p.X)-1.);
  const double size=2.*c.r;
  b.beam(Concrete,p,u,ground,size,2.92,c.top-.91-ground);
  b.beam(Slate,p,u,c.top-1.29,size+.061,2.96,.21);
  b.beam(Concrete,p,u,c.top-1.08,size+.47,3.04,.86);
  b.beam(Slate,p,u,c.top-.27,size+.54,3.06,.14);
  for(double sign:{-1.,1.})
   b.beam(Metal,p+u*sign*(c.r*.65),u,c.top-.14,.78,1.42,.21);
  if(detailed&&channelGap(p)){
   const double h=Han::surface(p.X);
   b.beam(Slate,p,u,h-.8,size+.18,3.06,1.21);
   b.beam(Concrete,p,u,h+.35,size+.22,3.13,.095);
  }
 }
 for(const auto& v:SeoulRail::banks){
  const P a(v.x,v.y),e(v.ex,v.ey),p=(a+e)*.5;
  if(cell(p)!=key)continue;
  railBed(b,v.line,a,e,v.z,v.z,v.half,v.half,detailed);
  if(v.solid){
   double foot=FMath::Min(terrain(a),terrain(e))-1.21;
   b.beam(Concrete,p,(e-a).GetSafeNormal(),foot,(e-a).Size()+.07,2.*v.half-.17,v.z-foot+.01);
   b.beam(Slate,p,(e-a).GetSafeNormal(),v.z-.43,(e-a).Size()+.11,2.*v.half-.12,.256);
  }
 }
 b.color=tint;
}

// Vertical checks on each actual driveable strip near the tracks. Test a
// convoy at road height and the whole stretch of the in-game navigation line.
bool railwayReview(){
 int contacts=0,water=0,failed=0,crossedLines=0;
 double least=100.;const double holdZ=lastZ;
 for(const auto& s:SeoulRail::spans){
  if(s.id==0)++crossedLines;
  if(s.id>3&&s.id<26)continue;
  const P a(s.x,s.y),d=P(s.ex,s.ey)-a;
  const int steps=FMath::CeilToInt(d.Size()/.58);
  for(int i=0;i<=steps;++i){
   const double f=double(i)/steps;
   const P q=a+d*f;
   const double h=FMath::Lerp(s.low,s.high,f);
   if(!pilotStream(q))return false;
   const auto* tile=tiles.Find(cell(q));if(!tile)return false;
   for(const auto& rd:tile->roads){
    if(rd.foot||rd.w<1.52)continue;
    P v=rd.b-rd.a;double t=project(q,rd.a,v);P point=rd.a+v*t;
    if((q-point).Size()>rd.w+.02)continue;
    ++contacts;
    const double z=rd.bridge?deckProfile(terrain(q),rd.a,rd.b,rd.za,rd.zb,t,q):terrain(q);
    least=FMath::Min(least,h-z-.137);
    if(h-z-.137<4.57||railwayHit(q,.78,z)){
     if(++failed<5)UE_LOG(LogTemp,Display,TEXT("RAIL_HOLD line=%d bay=%d xy=%.2f,%.2f base=%.2f deck=%.2f"),s.line,s.id,q.X,q.Y,z,h);
    }
   }
  }
 }
 for(int i=1;i<channel.Num();i++){
  P a=channel[i-1],d=channel[i]-a;
  if(!railwayRegion(a,5.))continue;
  for(int j=0;j<=8;++j){
   const P q=a+d*(j/8.);
   ++water;
   if(railwayHit(q,5.1,Han::surface(q.X),true))++failed;
  }
 }
 lastZ=holdZ;
 UE_LOG(LogTemp,Display,TEXT("RAIL_CLEAR lines=%d piers=%d deck_samples=%d minimum=%.3f river_samples=%d blocked=%d"),crossedLines,
        int(UE_ARRAY_COUNT(SeoulRail::piers)),contacts,least,water,failed);
 return crossedLines==4&&contacts>=290&&water>=1500&&failed==0;
}
