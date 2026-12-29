// Small fittings observed at specific approaches, with no imagery embedded.
// The side is relative to the review drive. Spacing, shade and dimensions are
// modelled. Reject conflicts with the actual street mesh and pedestrian routes.
#include "MetroViewSites.inl"
struct ApproachEdge {P a,b;double radius;};
TArray<ApproachEdge> approachEdges;
int approachCount[3]={};
bool viewReview=false;
int approachFailures=0;
static double lineDistance2(P p,P a,P e){
 const P d=e-a;return (p-a-d*project(p,a,d)).SizeSquared();
}
bool approachClear(P p,P u,double r,bool divider)const{
 if(!free(p,r))return false;
 for(const auto& local:tiles){
  const Tile& t=local.Value;
  if((t.origin+P(500.,500.)-p).GetAbsMax()>580.)continue;
  for(const auto& mark:t.cityMarks){
   const P delta=p-mark.p;
   if(FMath::Abs(delta|mark.u)<mark.length*.5+1.3+r&&
      FMath::Abs(cross(delta,mark.u))<mark.width*.5+1.3+r)return false;
  }
  if(const auto* ids=t.vehicleBins.Find(t.bin(p)))for(int id:*ids){
   const auto& road=t.roads[id];if(road.grade||road.bridge||road.foot)continue;
   const double distance=lineDistance2(p,road.a,road.b);
   const bool parallel=FMath::Abs((road.b-road.a).GetSafeNormal()|u)>.955;
   if(divider&&parallel)continue;
   if(distance<FMath::Square(road.w+r+(parallel?.025:1.15)))return false;
  }
  if(const auto* ids=t.pathBins.Find(t.bin(p)))for(int id:*ids){
   const auto& foot=t.roads[id];if(foot.bridge||foot.grade)continue;
   // Keep a clear channel along the path. Give intersecting paths the full width.
   const double space=FMath::Abs((foot.b-foot.a).GetSafeNormal()|u)<.86?foot.w+.46:.36;
   if(lineDistance2(p,foot.a,foot.b)<FMath::Square(space+r))return false;
  }
  for(auto at:t.posts)if((p-at).SizeSquared()<FMath::Square(r+.22))return false;
  for(const auto& sign:t.signs)
   if((p-sign.p).SizeSquared()<FMath::Square(r+(sign.level?1.15:3.4)))return false;
 }
 return true;
}
static void spun(Builder& b,int m,P p,double z,double lower,double upper,double h,int n=10){
 // Concentric rings on a common axis, with a separate cap.
 double k=2.*PI/n;
 auto at=[&](int j,double r,double level){return pos(p+P(cos(j*k),sin(j*k))*r,z+level);};
 for(int j=0;j<n;++j){
  b.face(m,at(j,lower,0.),at(j+1,lower,0.),at(j+1,upper,h),at(j,upper,h));
  b.tri(m,pos(p,z+h),at(j,upper,h),at(j+1,upper,h));
 }
}
static void shrub(Builder& b,P p,P u,double z,double w,double depth,double h,int seed){
 // Tuck the darker lower crown under a broken, lighter canopy.
 const P v(-u.Y,u.X);
 const uint32 tones[]={0x304c28,0x415a29,0x526a32,0x456032,0x39552e,0x65803e};
 for(int i=0;i<3;++i){
  const int n=seed*53+i*17+161;
  const P mid=p+u*((i-1)*w*.277)+v*(depth*((n%9)*.014-.05));
  const double top=z+h*(.91+(n%7)*.016);
  auto rim=[&](int j,bool upper){
   const double theta=j*PI/4.,s=(upper?.84:1.)*(1.+.08*sin(n+(j%8)*23.));
   return pos(mid+(u*(cos(theta)*w*.237)+v*(sin(theta)*depth*.52))*s,
      upper?top-h*(.085+.04*cos(j*PI*.5+n)):z-h*.04);
  };
  for(int j=0;j<8;++j){
   b.ink(tones[(n+7*j)%5]);
   b.face(Heritage,rim(j,false),rim(j+1,false),rim(j+1,true),rim(j,true));
   b.ink(tones[2+(n+j)%4]);b.tri(Heritage,rim(j,true),rim(j+1,true),pos(mid,top));
  }
 }
}
static void localRail(Builder& b,Detail kind,V start,V finish,P u,bool cap,int number){
 const bool med=kind==Detail::black;
 const bool smooth=kind==Detail::tube2||kind==Detail::tube4||kind==Detail::stone;
 const bool narrow=kind==Detail::fence||kind==Detail::white||kind==Detail::picket;
 const bool grid=kind==Detail::mesh||kind==Detail::green;
 const uint32 tone=med?0x313536:kind==Detail::white||kind==Detail::picket?0xe1e7e5:
    smooth?0xadbbc1:kind==Detail::mint?0x86b9a3:grid?0x37675b:kind==Detail::wood?0x604837:0x343e44;
 const double bottom=kind==Detail::wood?.84:kind==Detail::fence?.61:kind==Detail::stone?.37:kind==Detail::white?.22:0.;
 const double high=bottom+(med?.784:grid?1.30:kind==Detail::wood?.78:kind==Detail::tube2?.81:.966);
 const V Z(0.,0.,1.);
 auto run=[&](int mat,double up,double w,double h){
  railBeam(b,mat,start+Z*up,finish+Z*up,w,h);
 };
 if(bottom>.01){
  b.ink(kind==Detail::wood?0xc8c6b9:0x898784);run(Heritage,bottom*.5-.071,.275,bottom+.142);
  b.ink(0xb9b8b0);run(Heritage,bottom-.034,.311,.068);
  b.ink(0x686a69);run(Heritage,bottom-.11,.278,.016);
 }
 const int rails=kind==Detail::tube4||grid?4:kind==Detail::wood?5:med||kind==Detail::dark?3:2;
 for(int j=0;j<rails;++j){
  b.ink(med&&number==14?0x92999b:tone);
  const double level=bottom+(high-bottom)*(.246+.754*j/(rails-1));
  double h=grid?.018:kind==Detail::wood?.109:j==rails-1?.051:.036;
  run(MetalTint,level,grid?.022:kind==Detail::wood?.061:h*1.12,h);
 }
 if(narrow||grid||kind==Detail::mint){
  int n=grid?14:kind==Detail::picket?10:7;
  for(int j=1;j<n;++j){
   auto low=FMath::Lerp(start,finish,j/double(n));
   const double w=grid?.014:kind==Detail::picket?.089:.029;
   railBeam(b,MetalTint,low+Z*(bottom+.14),low+Z*(high+(kind==Detail::picket?.112:0.)),w,grid?.016:.034);
  }
 }
 auto post=[&](V at){
  P p(at.X,at.Y);const double z=at.Z;
  b.ink(tone);
  b.beam(MetalTint,p,u,z+bottom-.072,.085,.085,high-bottom+.155);
  b.beam(MetalTint,p,u,z+bottom-.018,.177,.166,.094);
  b.ink(med?0x20242a:0xb2b5b7);b.beam(MetalTint,p,u,z+high+.081,.102,.102,.031);
  if(med){
   b.ink(0xffc339);
   for(double dh:{.018,.127})b.beam(Heritage,p,u,z+high-dh,.088,.098,.065);
  }
 };
 post(start);if(cap)post(finish);
}
static void roadBanner(Builder& b,P p,P u,double z,int number){
 const P n(-u.Y,u.X);
 b.ink(0x46515b);spun(b,MetalTint,p,z-.08,.108,.068,5.21);
 b.ink(0x2b3236);spun(b,MetalTint,p,z-.03,.153,.127,.46);
 const P mid=p+n*.467;
 b.beam(MetalTint,mid,n,z+5.014,.949,.044,.044);
 b.ink(number%2?0x34517c:0x38746b);b.beam(Heritage,mid,n,z+2.845,.73,.027,2.166);
 b.ink(0xf2b35e);b.beam(Heritage,mid,n,z+2.845,.74,.033,.111);
 Sign text;for(int code:{874,1404,413})text.ids.Add(code);
 words(b,text,mid-u*.019,-n,z+3.14,.43,1.647,0xf8f5e8,true);
}
static void kerbFeature(Builder& b,Detail kind,V start,V finish,bool cap,int number,int seq){
 const P a(start.X,start.Y),e(finish.X,finish.Y),u=(e-a).GetSafeNormal();
 const double w=(e-a).Size();
 const P mid=(a+e)*.5;const double z=(start.Z+finish.Z)*.5;
 const V Z(0.,0.,1.);
 if(kind==Detail::cone){
  b.ink(0x303235);b.beam(Heritage,mid,u,z-.04,.38,.38,.088);
  b.ink(0xd94824);spun(b,Heritage,mid,z+.048,.157,.036,.585);
  b.ink(0xf5f4f0);spun(b,Heritage,mid,z+.325,.102,.074,.128);
 }else if(kind==Detail::banner){
  roadBanner(b,mid,u,z,seq);
 }else if(kind==Detail::postGold||kind==Detail::posts){
  b.ink(kind==Detail::postGold?0x344144:0xd44928);spun(b,Heritage,mid,z-.063,.073,.057,.874);
  b.ink(0x292f35);spun(b,MetalTint,mid,z-.035,.122,.119,.118);
  b.ink(0xffcd42);for(double h:{.55,.67})spun(b,Heritage,mid,z+h,.068,.066,.064);
 }else if(kind==Detail::pot){
  b.ink(seq%2?0x9e6048:0x926446);spun(b,Heritage,mid,z-.044,.146,.215,.367);
  b.ink(0xb8734d);spun(b,Heritage,mid,z+.297,.226,.226,.063);
  shrub(b,mid,u,z+.345,.52,.49,.488,seq);
 }else if(kind==Detail::red){
  b.ink(0xa93732);railBeam(b,Heritage,start+Z*.029,finish+Z*.029,.215,.169);
 }else if(kind==Detail::planter||kind==Detail::brick||kind==Detail::lowHedge||kind==Detail::hedge||kind==Detail::bush){
  bool tub=kind==Detail::planter;
  const double h=tub?.54:kind==Detail::brick?.43:kind==Detail::hedge?.17:.088;
  auto run=[&](double dh,double breadth,double height){
   auto inset=tub?(finish-start)*.119:V::ZeroVector;
   railBeam(b,Heritage,start+inset+Z*dh,finish-inset+Z*dh,breadth,height);
  };
  b.ink(kind==Detail::brick?0x965a43:tub?0x52453b:0x8d8983);run(h*.5-.036,.559,h+.081);
  if(kind==Detail::brick){
   b.ink(0xbda698);for(int j=1;j<=4;++j)run(j*.082,.562,.012);
   for(int k=0;k<5;++k)for(int j=0;j<7;++j){
    V joint=FMath::Lerp(start,finish,(j+.24+.47*(k%2))/7.);
    b.beam(Heritage,P(joint.X,joint.Y),u,joint.Z+k*.082,.01,.564,.081);
   }
  }
  b.ink(tub?0x807065:0xb3b3a3);run(h,.588,.044);
  shrub(b,mid,u,z+h,w*(tub?.74:.993),.581,kind==Detail::lowHedge?.394:tub?.39:.669,seq);
 }else{
  localRail(b,kind,start,finish,u,cap,number);
 }
}
void approachDetail(Builder& b,P p){
 const auto saved=b.color;
 approachEdges.Reset();
 for(auto& count:approachCount)count=0;
 for(int id=0;id<int(UE_ARRAY_COUNT(ViewSites));++id){
  const auto& site=ViewSites[id];
  if((P(site.x,site.y)-p).SizeSquared()>198.*198.)continue;
  for(int side=0;side<3;++side){
   const Detail kind=side==0?site.left:side==1?site.right:site.centre;
   if(kind==Detail::none)continue;
   const bool median=side==2&&!site.one;
   const bool planting=kind==Detail::lowHedge||kind==Detail::hedge||kind==Detail::bush||kind==Detail::planter||kind==Detail::brick;
   const bool item=kind==Detail::cone||kind==Detail::pot||kind==Detail::posts||kind==Detail::postGold||kind==Detail::banner;
   const double r=planting?.31:kind==Detail::pot?.235:kind==Detail::cone?.203:kind==Detail::banner?.16:
        kind==Detail::fence||kind==Detail::wood||kind==Detail::stone||kind==Detail::white?.169:.102;
   const double margin=site.half+r+(kind==Detail::banner?1.21:.185);
   const double sign=side==1?1.:-1.;
   double lateral=median?0.:sign*margin;
   auto point=[&](int i){
    const auto& q=ViewLine[site.start+i];return P(q.x+lateral*q.nx,q.y+lateral*q.ny);
   };
   auto height=[&](P at){
    return median?terrain(at)+.137:FMath::Max(pavementLevel(at),terrain(at)+.107);
   };
   auto valid=[&](int i){
    if(i<0||i>=site.n-1)return false;
    P a=point(i),e=point(i+1),u=(e-a).GetSafeNormal();
    if(!item&&(FMath::Abs(height(e)-height(a))>.43||(e-a).SizeSquared()>10.))return false;
    for(int j=item?2:0;j<=(item?2:4);++j)
     if(!approachClear(FMath::Lerp(a,e,j*.25),u,r,median))return false;
    return true;
   };
   // Some measured kerbs are wider than the centreline export.
   // Choose one parallel, unobstructed offset for the whole run. Never
   // zig-zag between sides or relax a crosswalk or building exclusion.
   TArray<uint8,TInlineAllocator<48>> accepted;
   int best=-1;double useOffset=lateral;
   for(double extra:{0.,.22,.43,.62}){
    if(extra>0.&&(median||best>=(site.n-1)/3))break;
    if(!median)lateral=sign*(margin+extra);
    int n=0;TArray<uint8,TInlineAllocator<48>> mask;
    for(int i=0;i+1<site.n;++i){bool fits=valid(i);mask.Add(fits);n+=fits;}
    if(n>best){best=n;useOffset=lateral;accepted=MoveTemp(mask);}
   }
   lateral=useOffset;
   if(viewReview)UE_LOG(LogTemp,Display,TEXT("KERB_OFFSET %d side=%d fit=%d offset=%.3f"),id,side,best,lateral);
   int skip=0;
   for(int i=0;i+1<site.n;++i){
    if(skip){--skip;continue;}
    if(!accepted[i])continue;
    const P a=point(i),e=point(i+1),mid=(a+e)*.5;
    const bool stop=item||i+1>=accepted.Num()||!accepted[i+1];
    kerbFeature(b,kind,pos(a,height(a)),pos(e,height(e)),stop,id,i);
    if(!median)approachEdges.Add({item?mid:a,item?mid:e,r});
    ++approachCount[side];
    if(kind==Detail::banner)skip=8;
    if(kind==Detail::cone||kind==Detail::pot)skip=2;
   }
  }
 }
 b.color=saved;
}
bool approachBlocked(P p,double r)const{
 for(const auto& edge:approachEdges)
  if(lineDistance2(p,edge.a,edge.b)<FMath::Square(edge.radius+r))return true;
 return false;
}
void viewReviewTick(){
 if(shot>=int(UE_ARRAY_COUNT(ViewSites))){
  if(shot++==int(UE_ARRAY_COUNT(ViewSites))){
   if(approachFailures){UE_LOG(LogTemp,Error,TEXT("APPROACH_FAIL total=%d"),approachFailures);}
   else{UE_LOG(LogTemp,Display,TEXT("APPROACH_OK sites=26 districts=25"));}
   FPlatformMisc::RequestExit(false);
  }
  return;
 }
 const auto& site=ViewSites[shot];const P probe(site.x,site.y);
 if(!jump(probe,shot%25)){
  UE_LOG(LogTemp,Error,TEXT("APPROACH_FAIL jump %d"),shot);
  FPlatformMisc::RequestExit(false);return;
 }
 focus=P(1.e8,1.e8);details(probe);
 bool valid=true;
 int n=0;
 for(auto kind:{site.left,site.right,site.centre}){
  valid&=kind==Detail::none||approachCount[n]>0;++n;
 }
 int turn=0;
 if(shot==0)for(const auto& arrow:tiles.FindChecked(cell(probe)).appliedDirections)
  turn+=int((arrow.Key-P(25.543,-89.63)).Size()<.16);
 UE_LOG(LogTemp,Display,TEXT("APPROACH id=%d left=%d right=%d divider=%d edges=%d arrow=%d"),
  shot,approachCount[0],approachCount[1],approachCount[2],approachEdges.Num(),turn);
 UE_LOG(LogTemp,Display,TEXT("APPROACH_FIT id=%d trims=%d meters=%d fans=%d treeWells=%d"),
  shot,detailsDrawn,meterBoxes,intakes,wellsDrawn);
 valid&=meterBoxes<=28&&intakes<=32;
 if(!valid||(shot==0&&turn!=1)){
  ++approachFailures;
  UE_LOG(LogTemp,Error,TEXT("APPROACH_FAIL placement %d"),shot);
 }
 ++shot;
}
