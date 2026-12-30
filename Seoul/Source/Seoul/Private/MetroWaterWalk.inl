// Included by FMetroScene. The source records describe the plan, not the
// section. Fit a shallow, bounded camber above the rendered terrain while
// keeping both banks at the existing footpath level.
bool priorWater=false;
static const SeoulStreams::Run* waterMatch(FIntPoint key,int mesh){
 int lo=0,hi=int(UE_ARRAY_COUNT(SeoulStreams::runs));
 while(lo<hi){
  int m=(lo+hi)/2;
  const auto& r=SeoulStreams::runs[m];
  if(r.x==key.X&&r.y==key.Y&&r.mesh==mesh)return &r;
  if(r.x!=key.X?r.x<key.X:r.y!=key.Y?r.y<key.Y:r.mesh<mesh)lo=m+1;
  else hi=m;
 }
 return nullptr;
}
static P streamPoint(const SeoulStreams::Run& r,int i){
 const auto& v=SeoulStreams::positions[r.first+i];
 return P(v.x,v.y);
}
static double waterMiter(const SeoulStreams::Run& r,int i,P u){
 if(!i||i>=r.n-1)return 0.;
 const P x=streamPoint(r,i),l=(x-streamPoint(r,i-1)).GetSafeNormal(),d=(streamPoint(r,i+1)-x).GetSafeNormal();
 const P bend=(d+l).GetSafeNormal();
 const double m=(P(-bend.Y,bend.X)|u)/FMath::Max(.51,bend|u);
 // Do not let opposing miters consume the inside edge of a short leg.
 const double cap=.42*FMath::Min((x-streamPoint(r,i-1)).Size(),(streamPoint(r,i+1)-x).Size())/r.half;
 return FMath::Clamp(m,-cap,cap);
}
bool waterPiece(Builder& b,Tile& t,const SeoulStreams::Run& r,int j,int points,
                int flags,double width,P a,P e,double distance){
 if(points!=r.n||j<1||j>=points||flags!=r.flags||FMath::Abs(width-r.width)>.012||
    (a-streamPoint(r,j-1)).Size()>.024||(e-streamPoint(r,j)).Size()>.024)return false;
 // Source coordinates are kept to centimetres, including the common point
 // at a tile boundary. Rendering and collision use this same pair.
 a=streamPoint(r,j-1);e=streamPoint(r,j);
 const int run=int(&r-SeoulStreams::runs);
 if(r.mate){
  if(r.way>r.mate)return true;  // consume the second record without a divider between lanes
  a=P(r.ax,r.ay);e=P(r.bx,r.by);
 }
 const double metres=(e-a).Size(),half=r.mate?r.across:r.half;
 const double total=r.mate?metres:r.length;
 const bool campus=r.way==Techno::walkway;
 const int cuts=FMath::Max(1,FMath::CeilToInt(metres/2.12));
 const P u=(e-a)/metres,v(-u.Y,u.X);
 const double from=r.start+distance;
 const bool amber=r.style==SeoulStreams::Amber;
 const bool wood=r.style==SeoulStreams::Timber;
 const uint32 rail=amber?0x633d29:wood?0x503e33:0x4b5557;
 const int cover=wood?TimberWalk:amber?Heritage:r.style==SeoulStreams::Asphalt?Road:
                      r.style==SeoulStreams::Pavers?Ground:Concrete;
 auto height=[&](double s,P q){
  const double f=FMath::Clamp((from+s)/total,0.,1.);
  const double arc=4.*f*(1.-f)*FMath::Min(1.31,total*.027);
  if(campus)return FMath::Lerp(terrain(a)+.137,cubeLevel(e),f)+.032*sin(f*PI);
  const double field=terrain(q);
  const double onBank=field+.137;
  const double room=FMath::Max3(publicLevel(q),publicLevel(q+v*half),publicLevel(q-v*half))+.076;
  return FMath::Max(onBank+arc,FMath::Lerp(onBank,room,FMath::SmoothStep(0.,2.,FMath::Min(from+s,total-from-s))));
 };
 auto tint=b.color;
 // Retain the path in the bin used when planting trees and seating props.
 const int index=t.roads.Add({a,e,half,0.,0.,false,true,flags==9,1,0});
 const FIntPoint lo=t.bin(P(FMath::Min(a.X,e.X)-half,FMath::Min(a.Y,e.Y)-half));
 const FIntPoint hi=t.bin(P(FMath::Max(a.X,e.X)+half,FMath::Max(a.Y,e.Y)+half));
 for(int x=lo.X;x<=hi.X;x++)for(int y=lo.Y;y<=hi.Y;y++)t.pathBins.FindOrAdd(FIntPoint(x,y)).Add(index);
 const double firstSkew=waterMiter(r,j-1,u);
 double z=height(0.,a),skew=firstSkew;
 const double last=waterMiter(r,j,u);
 const double ds=metres/cuts;
 for(int i=0;i<cuts;i++){
  double begin=i*ds,finish=(i+1)*ds;
  // Interpolate the longitudinal offset for a continuous inside edge.
  const double next=FMath::Lerp(firstSkew,last,double(i+1)/cuts);
  WaterPanel q{a+u*begin,u,ds,half,z,height(finish,a+u*finish),skew,next,run};
  const int panel=t.waterPanels.Add(q);
  auto bin0=t.bin(q.start-P(7.,7.)),bin1=t.bin(q.start+P(7.,7.));
  for(int x=bin0.X;x<=bin1.X;x++)for(int y=bin0.Y;y<=bin1.Y;y++)t.waterBins.FindOrAdd(FIntPoint(x,y)).Add(panel);
  auto spot=[&](double f,double offset,double h){return pos(q.at(f,offset),q.level(f)+h);};
  const double d0=from+begin,d1=from+finish;
  if(amber)b.ink(0xc8985b);
  b.face(cover,spot(0.,-half,0.),spot(1.,-half,0.),spot(1.,half,0.),spot(0.,half,0.),
         P(d0,wood?-1.:-half),P(d1,wood?1.:half),false,true);
  if(r.mate)b.face(Paint,spot(0.,-.041,.004),spot(1.,-.041,.004),spot(1.,.041,.004),spot(0.,.041,.004));
  b.face(Concrete,spot(0.,half,-.169),spot(1.,half,-.169),spot(1.,-half,-.169),spot(0.,-half,-.169));
  for(int side:{-1,1}){
   double edge=side*(half-.062);
   int l=side>0?1:0;
   b.face(Concrete,spot(l,side*half,-.17),spot(1-l,side*half,-.17),
          spot(1-l,side*half,0.),spot(l,side*half,0.),P(d0,0.),P(d1,.17));
   b.ink(rail);
   auto along=[&](double offset,double up,double w,double h){
    railBeam(b,MetalTint,spot(0.,offset,up),spot(1.,offset,up),w,h);
   };
   along(edge,-.082,.161,.228);
   along(side*(half-.21),-.254,.167,.216);
   // A raised lip, a broad coping and two lighter longitudinal members.
   along(edge,.058,.113,.097);
   along(edge,1.143,.092,.066);
   along(edge,.432,.041,.043);along(edge,.772,.041,.043);
   {
    b.beam(MetalTint,q.at(0.,edge),u,z+.071,.084,.087,1.088);
    if(amber||wood)b.beam(MetalTint,q.at(0.,edge),u,z+1.149,.11,.115,.066);
   }
   if(i==cuts-1&&j==points-1&&total-d1<.02)
    b.beam(MetalTint,q.at(1.,edge),u,q.high+.071,.084,.087,1.088);
  }
  // Discrete support bents for longer open spans. Their spacing and sizes
  // are structural estimates. Omit extra posts at the grounded ends.
  int spaces=FMath::CeilToInt(total/20.);
  if(spaces>1){
   double spacing=total/spaces;
   int which=FMath::FloorToInt(d0/spacing)+1;
   if(which<spaces&&which*spacing<=d1+.00001){
    double f=FMath::Clamp((spacing*which-d0)/ds,0.,1.);
    P p=q.at(f,0.);
    double foot=publicLevel(p)-1.,top=q.level(f)-.188;
    if(top-foot>1.04){
     b.beam(Concrete,p,u,foot,.44,half*.94,top-foot);
     b.beam(Concrete,p,u,top-.22,.6,half*1.96,.226);
    }
   }
  }
  z=q.high;skew=next;
 }
 b.color=tint;
 return true;
}
bool waterSupport(P p,double previous,double margin,double& level)const{
 for(const auto& pair:tiles){
  const auto& t=pair.Value;
  if(!t.waterPanels.Num()||(t.origin+P(500,500)-p).GetAbsMax()>506.)continue;
  if(const auto* bucket=t.waterBins.Find(t.bin(p)))for(int id:*bucket){
   double top;
   if(!t.waterPanels[id].hit(p,margin,top))continue;
   if(previous>-1.e5&&FMath::Abs(previous-top)>.61)continue;
   level=top;return true;
  }
 }
 return false;
}
bool onBoundaryWalk(P p,double h)const{
 for(const auto& pair:tiles){
  const auto& t=pair.Value;
  if(!t.waterPanels.Num()||(t.origin+P(500,500)-p).GetAbsMax()>506.)continue;
  if(const auto* bucket=t.waterBins.Find(t.bin(p)))for(int id:*bucket){
   const auto& q=t.waterPanels[id];
   double z;
   if(SeoulStreams::runs[q.run].reach==2&&q.hit(p,.24,z)&&FMath::Abs(h-z)<.12)return true;
  }
 }
 return false;
}
bool waterBarrier(P p,double radius,double height)const{
 for(const auto& pair:tiles){
  const auto& t=pair.Value;
  if(!t.waterPanels.Num()||(t.origin+P(500,500)-p).GetAbsMax()>507.)continue;
  if(const auto* bucket=t.waterBins.Find(t.bin(p)))for(int id:*bucket){
   const auto& q=t.waterPanels[id];
   for(double side:{-1.,1.}){
    double edge=side*(q.half-.062);
    P a=q.at(0.,edge),d=q.at(1.,edge)-a;
    double f=project(p,a,d),vertical=height-q.level(f);
    if(vertical<1.20&&vertical> -2.25&&(p-a-d*f).SizeSquared()<FMath::Square(radius+.064))return true;
   }
  }
 }
 return false;
}
// Verify walking at the centre and on both sides with the player's surface,
// collision and boundary tests. Visit the original road meshes in both
// orders and carry the same height across a streamed tile seam.
bool reviewWater(){
 using namespace SeoulStreams;
 car.walking=true;
 int ways=0,total=0,samples=0,errors=0,wet=0,sides=0,bounds=0,obstacles=0,joined=0;
 int shared=0,crossBorder=0,twinChecks=0;
 double maximum=0.,length=0.;
 TSet<int64> done;
 for(const auto& origin:runs){
  if(done.Contains(origin.way))continue;
  done.Add(origin.way);
  TArray<int> group;
  for(int id=0;id<int(UE_ARRAY_COUNT(runs));id++)if(runs[id].way==origin.way)group.Add(id);
  group.Sort([](int i,int j){return runs[i].start<runs[j].start;});
  ways++;joined+=int(group.Num()>1);total+=group.Num();length+=origin.length;
  TSet<FIntPoint> near;
  for(int id:group){
   const auto& r=runs[id];
   near.Add(FIntPoint(r.x,r.y));
   for(int i=0;i<r.n;i++)for(double dx:{-4.,4.})for(double dy:{-4.,4.}){
    FIntPoint key=cell(streamPoint(r,i)+P(dx,dy));
    if(available.Contains(key))near.Add(key);
   }
  }
  for(auto it=tiles.CreateIterator();it;++it)if(!near.Contains(it.Key())){it.Value().clear();it.RemoveCurrent();}
  for(FIntPoint key:near)if(!tiles.Contains(key)&&!build(key))return false;
  if(origin.way==Techno::walkway&&!throughFoyer())return false;
  bool failed=false,outside=false,road=false;
  auto fault=[&](P p,int kind,double a,double d){
   if(!failed)UE_LOG(LogTemp,Display,TEXT("RILL_GAP way=%lld kind=%d xy=%.3f %.3f values=%.3f %.3f"),origin.way,kind,p.X,p.Y,a,d);
   failed=true;
  };
  if(!origin.reach)bounds++;
  if(origin.reach==2)crossBorder++;
  if(origin.mate){
   if(origin.way<origin.mate)shared++;
   P start=streamPoint(origin,0),end=streamPoint(origin,1);
   int steps=FMath::CeilToInt((start-end).Size()/.11);
   for(int i=0;i<=steps;i++){
    P p=FMath::Lerp(start,end,double(i)/steps);
    double h;
    if(!waterSupport(p,-1.e6,.24,h)||!roadClear(p,.24,h,true))fault(p,7,i,steps);
    ++twinChecks;
   }
  }
  for(int direction:{1,-1})for(double shift:{0.,-.49,.49}){
   bool firstPoint=true;
   for(int n=0;n<group.Num();n++){
    int id=group[direction>0?n:group.Num()-1-n];
    const auto& r=runs[id];
    const auto& tile=tiles.FindChecked(FIntPoint(r.x,r.y));
    TArray<int> slabs;
    const int64 ownerWay=r.mate?FMath::Min(r.way,r.mate):r.way;
    for(int i=0;i<tile.waterPanels.Num();i++)if(runs[tile.waterPanels[i].run].way==ownerWay)slabs.Add(i);
    if(!slabs.Num())return false;
    for(int i=0;i<slabs.Num();i++){
     const auto& q=tile.waterPanels[slabs[direction>0?i:slabs.Num()-1-i]];
     const int steps=FMath::Max(2,FMath::CeilToInt(q.metres/.19));
     for(int j=0;j<=steps;j++){
      double f=direction>0?double(j)/steps:1.-double(j)/steps;
      P p=q.at(f,q.half*shift);
      if(firstPoint){lastZ=terrain(p)+.137;firstPoint=false;}
      if(!tiles.Contains(cell(p))){fault(p,5,0.,0.);continue;}
      bool on=false;
      double h=surface(p,on),expect=0.;
      if(!q.hit(p,0.,expect)||!on||FMath::Abs(expect-h)>.006)fault(p,1,h,expect);
      double gap=FMath::Abs(h-lastZ);
      maximum=FMath::Max(maximum,gap);
      if(gap>.22)fault(p,2,h,lastZ);
      if(!roadClear(p,.24,h,on))fault(p,3,h,q.half);
      if(origin.reach&&!within(p)&&!onBoundaryWalk(p,h))outside=true;
      if(tiles.FindChecked(cell(p)).type(p)==2)wet++;
      if(!clearOfTraffic(p,.24))road=true;
      samples++;lastZ=h;
     }
     if(shift==0.&&direction>0)for(double sign:{-1.,1.}){
      P edge=q.at(.5,sign*(q.half-.08));
      if(roadClear(edge,.24,q.level(.5),true))fault(edge,4,q.half,0.);
      sides++;
     }
    }
   }
  }
  if(outside){failed=true;UE_LOG(LogTemp,Display,TEXT("RILL_LIMIT way=%lld"),origin.way);}
  if(road){++obstacles;UE_LOG(LogTemp,Display,TEXT("RILL_LANE way=%lld"),origin.way);}
  errors+=int(failed);
 }
 UE_LOG(LogTemp,Display,TEXT("RILL_PAIRS shared=%d probes=%d city=%d border=%d scenery=%d"),shared,twinChecks,ways-bounds,crossBorder,bounds);
 UE_LOG(LogTemp,Display,TEXT("RILL_CLEAR ways=%d parts=%d joined=%d metres=%.2f walks=%d samples=%d wet=%d rails=%d step=%.3f outside=%d lanes=%d failed=%d"),
        ways,total,joined,length,ways*6,samples,wet,sides,maximum,bounds,obstacles,errors);
 return errors==0&&obstacles==0&&total==int(UE_ARRAY_COUNT(runs))&&samples>10000&&wet>10000&&sides>100;
}
