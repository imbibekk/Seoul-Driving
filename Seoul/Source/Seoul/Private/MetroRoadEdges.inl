// Street furniture on the verified turns, with dimensions in metres.
// The screens, rail profiles and paint colours are visual estimates. The
// mesh coordinates, lane counts and endpoint checks are in the road tables.
static void addEdge(Tile& t,V a,V c){
 const P pad(3.,3.);
 const auto lo=t.bin(P(FMath::Min(a.X,c.X),FMath::Min(a.Y,c.Y))-pad);
 const auto hi=t.bin(P(FMath::Max(a.X,c.X),FMath::Max(a.Y,c.Y))+pad);
 for(int x=lo.X;x<=hi.X;++x)for(int y=lo.Y;y<=hi.Y;++y)
  t.guard.FindOrAdd(FIntPoint(x,y)).Add({a,c});
}
bool edgeHit(P p,double radius,double h)const{
 if(!namsanActive)return false;
 // Look across tile borders too. Cars below a raised footway must pass.
 for(const auto& it:tiles){
  const auto& t=it.Value;
  if(t.guard.IsEmpty()||(t.origin+P(500.,500.)-p).GetAbsMax()>525.)continue;
  if(const auto* parts=t.guard.Find(t.bin(p)))for(const auto& s:*parts){
   const P a(s.a.X,s.a.Y),d(s.c.X-s.a.X,s.c.Y-s.a.Y);
   double f=project(p,a,d);
   if((a+d*f-p).SizeSquared()<FMath::Square(radius+.079)&&
      FMath::Abs(h-FMath::Lerp(s.a.Z,s.c.Z,f))<1.14)return true;
  }
 }
 return false;
}
// The remeasured line crosses the x=1000 tile boundary at the fourth
// vertex. Measure along the final, continuous line for paint repeat phase.
static double toegyeStart(){
 static const double start=[](){
  double length=0.;
  for(int j=0;j<4;j++){
   const auto& v=SeoulSlips::entry[j];
   const auto& w=SeoulSlips::entry[j+1];
   length+=P(w.ex-v.ex,w.ey-v.ey).Size();
  }
  return length;
 }();
 return start;
}
void olympicPlanting(TArray<FTransform>& herbs)const{
 // One narrow row within the fenced median. Keep foliage inside the
 // smallest measured clearance to the opposing carriageway (0.86 m).
 int series=0;
 for(const auto& m:SeoulOlympic::lanes){
  if(m.mesh!=71)continue;
  const P a(m.ax,m.ay),delta=P(m.bx,m.by)-a;
  const double length=delta.Size();
  const P n=P(-delta.Y,delta.X)/length;
  const int pieces=FMath::Max(1,FMath::FloorToInt(length/.615));
  for(int k=0;k<pieces;++k){
   double u=(k+.5)/pieces;
   uint32 seed=uint32(++series)*2654435761u;
   P q=a+u*delta+n*(network.centreShift(m.id,u)-6.91);
   double height=1.19+.016*double((seed>>15)%21);
   FRotator turn(0.,FMath::RadiansToDegrees(FMath::Atan2(delta.Y,delta.X))+double((seed>>16)%29)-14.,0.);
   herbs.Emplace(turn,pos(q,terrain(q)+.19)*100.,V(.775,.388,height));
  }
 }
}

template<class Vertex>
void rampDetail(Tile& t,Builder& b,int arm,uint64 way,const SeoulOlympic::Fit* olympic,bool uphill,FIntPoint key,
                double distance,double from,double to,double half,Vertex&& pt){
 const double mid=distance+.5*(from+to);
 const FColor save=b.color;
 auto stripe=[&](int mat,double off,double width,double z=.023){
  b.face(mat,pt(from,off-width*.5,z),pt(to,off-width*.5,z),pt(to,off+width*.5,z),pt(from,off+width*.5,z),
         P(distance+from,0.),P(distance+to,width),false,true);
 };
 auto dashed=[&](int mat,double off,double width,double delta,double dash,double z=.023){
  double at=FMath::FloorToDouble((distance+from)/delta)*delta-distance;
  for(;at<to;at+=delta){
   double a=FMath::Max(at,from),c=FMath::Min(at+dash,to);
   if(a<c)b.face(mat,pt(a,off-width*.5,z),pt(c,off-width*.5,z),pt(c,off+width*.5,z),pt(a,off+width*.5,z));
  }
 };
 auto post=[&](double off,double every,double phase,bool red){
  double x=FMath::CeilToDouble((distance+from-phase)/every)*every+phase-distance;
  if(x<from||x>=to)return;
  V a=pt(x,off,0.);P q(a.X,a.Y);
  if(!red){
   b.box(Metal,q,a.Z-.156,.126,.13,.962);
   b.box(MetalTint,q,a.Z+.691,.145,.145,.076);
   b.box(Paint,q,a.Z+.713,.149,.149,.032);
  }else{
   b.box(Rubber,q,a.Z+.031,.218,.219,.047);
   b.ink(0xc6432e);b.box(Heritage,q,a.Z+.076,.096,.096,.659);
   for(double z:{.471,.567,.661})b.box(Paint,q,a.Z+z,.105,.105,.043);
   b.color=save;
  }
 };
 auto guard=[&](double off,bool low=false){
  const double z=low?.32:.47;
  V a=pt(from,off,0.),c=pt(to,off,0.);
  addEdge(t,a,c);
  b.ink(0x9ba3a6);
  railBeam(b,MetalTint,a+V(0.,0.,z),c+V(0.,0.,z),.111,.258);
  for(double rise:{z-.115,z+.092})
   railBeam(b,MetalTint,a+V(0.,0.,rise),c+V(0.,0.,rise),.166,.054);
  post(off,3.03,.829,false);
  b.color=save;
 };
 auto guided=[&](double off,uint32 tint){
  b.ink(tint);
  stripe(Heritage,off,.432,.025);
  // White chevrons point in the direction of travel. Trim to the
  // segment, including when the tip lies in the next road tile.
  double a=FMath::FloorToDouble((distance+from)/9.)*9.+2.-distance;
  for(;a<to;a+=9.){
   double u=FMath::Max(from,a),v=FMath::Min(to,a+1.16);
   if(v<=u)continue;
   for(double sign:{-1.,1.}){
    auto wing=[&](double x,double shift){
     return pt(x,off+sign*((1.-(x-a)/1.16)*.29+shift),.033);
    };
    b.face(Paint,wing(u,-.062),wing(v,-.062),wing(v,.062),wing(u,.062),P(0,0),P(1,1),false,true);
   }
  }
  b.color=save;
 };
 auto line=[&](double sign,int material=Paint){stripe(material,sign*(half-.18),.118);};
 if(olympic){
  if(olympic->mesh==71){
   guard(-half-.347);
   // Keep the right side open along the merge and after the gore.
   if(mid>94.&&mid<374.)guard(half+.41);
   if(mid>457.&&mid<618.)guard(half+.39);
  }
 }else if(arm==16){ // Nodeul-ro east loop
  if(mid>8.){
   if(mid<87.)line(-1.);
   else if(mid<99.)dashed(Paint,-half+.19,.135,3.2,1.18);
   line(1.);guard(half+.21);
   if(mid<78.)guard(-half-.21);
  }
  if(mid>75.&&mid<76.)stripe(Paint,.0,half*1.64);
 }else if(arm==33){
  if(mid>193.){
   line(-1.);
   // OSM node 13698704131 at station 193.86 is also the start
   // of mesh 17 (the right exit). Its 3.2 m road and the continuing
   // ramp separate at 31 degrees. Resume the barrier beyond the fork,
   // using the same interval for collision, steel and edge paint.
   if(mid>203.8&&mid<242.){guard(half+.24);line(1.);}
   if(mid>202.5&&mid<222.)post(half-.08,2.46,.2,true);
   if(mid>207.)guard(-half-.24);
  }
 }else if(arm==32){
  if(mid<117.)guard(-half-.29);
  if(mid<133.)guard(half+.34);
  if(mid<138.)line(1.);
  if(mid<123.)line(-1.);
  else if(mid<153.)dashed(Paint,-half+.22,.115,5.,2.);
 }else if(uphill){
  // A separate right branch. Do not paint across the straight movement.
  if(mid>23.){
   b.ink(0x894c42);stripe(Heritage,0.,2.*half-.44,.014);
   guided(-half*.47,0xdd759d);
   stripe(Gold,half-.25,.114,.026);stripe(Paint,-half+.27,.11,.025);
   dashed(Paint,0.,.125,6.,2.84,.024);
   if(mid>26.&&mid<30.4)dashed(Gold,0.,2.*half-.54,.935,.45,.031);
  }
 }else if(way==783692390ULL){
  if(mid>2.7&&mid<125.)guided(.04,0x439886);
  if(mid>14.&&mid<118.)line(-1.);
  if(mid>25.5&&mid<114.)line(1.,Gold);
  if(mid>24.4&&mid<36.)post(half+.08,2.12,.7,true);
  if(mid>26.&&mid<93.)guard(-half-.25,true);
  if(mid>40.&&mid<82.){
   // Low pedestrian rail, with the two path mouths left clear.
   const double side=half+.297;
   addEdge(t,pt(from,side,0.),pt(to,side,0.));
   for(double z:{.39,.821})railBeam(b,Metal,pt(from,side,z),pt(to,side,z),.06,.071);
   post(side,2.51,.1,false);
  }
 }else if(way==275631097ULL){
  if(mid>10.5&&mid<139.3){line(-1.,Gold);line(1.);}
 }else if(way==522341591ULL){
  if(mid>16.&&mid<222.){
   line(-1.);line(1.,Gold);
   guard(half+.36);
   if(mid>22.)guard(-half-.36,true);
  }
 }else if(way==981882988ULL){
  if(mid>5.&&mid<46.){line(-1.);line(1.,Gold);}
 }else if(way==1212097839ULL){
  if((key.Y==5&&mid>6.)||(key.Y==6&&mid<13.)){
   line(-1.,Gold);line(1.);
  }
 }else if(way==86099096ULL){
  if(key.Y==1&&mid>6.&&mid<89.){
   line(-1.);line(1.);guard(-half-.334);guard(half+.35);
  }
 }else if(way==522946377ULL){
  if(key.X==5&&key.Y==9&&mid>4.&&mid<45.){
   line(-1.);line(1.,Gold);
   if(mid<28.)post(-half-.068,2.41,1.04,true);
  }
 }
 b.color=save;
}

// Widths of the white zebra groups at the reviewed raised approaches.
// Restrict openings to the road edge at the same chainage, including
// skewed crossings. The side pads are fitted, not surveyed polygons.
static bool edgeOfCrossing(const SeoulSeats::Approach& r,P p){
 if(r.yellow)return false; // the yellow group is on the lower strip
 const P axis(r.ux,r.uy),d=p-P(r.cx,r.cy);
 const double width=r.x==-5?6.08:r.x==1?4.16:r.x==-4?2.4:r.x==3&&r.y==-4?3.12:r.x==3?3.45:r.x==12?3.85:r.x==-7?4.01:3.12;
 // A noise screen and retaining wall sit behind continuous footways
 // at the Jeungsan exit and the Ilshin apartments.
 if(r.x==-7&&FMath::Abs(d|axis)<5.2&&FMath::Abs(cross(axis,d))<13.5)return true;
 if(r.x==3&&r.y==-4&&FMath::Abs(d|axis)<6.&&FMath::Abs(cross(axis,d))<16.)return true;
 return FMath::Abs(d|axis)<r.length*.5+2.65&&FMath::Abs(cross(axis,d))<width*.5+.46;
}
template<class Vertex>
void crossingRefuge(Tile& t,Builder& b,const SeoulSeats::Approach& r,P dir,double from,double to,double sign,double half,Vertex&& pt){
 const double l=sign*half;
 const double span=r.x==-7&&sign<0.?1.01:1.462;
 const bool hillside=r.x==3&&r.y==-4;
 const FColor save=b.color;
 auto extent=[&](double s,double u,double h){return pt(s,l+sign*u,h);};
 V base=extent((from+to)*.5,.1,0.);
 const P q(base.X,base.Y),d=q-P(r.cx,r.cy);
 const bool close=FMath::Abs(cross(P(r.ux,r.uy),d))<1.52;
 double low=close?.018:.094;
 auto surfaceBar=[&](int mat,double u,double v,double z){
  b.face(mat,extent(from,u,z),extent(to,u,z),extent(to,v,z),extent(from,v,z),P(0.,0.),P(to-from,v-u),false,true);
  b.face(mat,extent(from,v,z),extent(to,v,z),extent(to,u,z),extent(from,u,z),P(0.,0.),P(to-from,v-u),false,true);
 };
 auto sideBar=[&](int mat,double u,double lo,double hi){
  auto a=extent(from,u,lo),c=extent(to,u,lo),e=extent(to,u,hi),f=extent(from,u,hi);
  b.face(mat,a,c,e,f);b.face(mat,f,e,c,a);
 };
 sideBar(Concrete,.011,-.12,low);
 sideBar(Concrete,span,-.491,low);
 surfaceBar(Concrete,.0,span,-.45);
 surfaceBar(Concrete,.0,.164,low);
 surfaceBar(CivicStone,.164,span,low);
 if(close){
  surfaceBar(Gold,.365,.669,low+.008);
  for(double u:{.427,.516,.606}){
   const V dot=extent((from+to)*.5,u,low+.014);
   b.beam(Gold,P(dot.X,dot.Y),dir,dot.Z,.045,.046,.012);
  }
 }
 const V a=extent(from,span*.5,low+.029),c=extent(to,span*.5,low+.029);
 t.landings.Add({a,c});
 V outside=extent((from+to)*.5,span,0.);
 double drop=outside.Z-terrain(P(outside.X,outside.Y));
 if(hillside&&sign>0.&&d.X<3.46){
  // The stone wall returns into the complex beside the service
  // entrance. Keep the white bars and driveway open.
  b.ink(0x827969);
  sideBar(CivicStone,span,-.56,2.21);
  const V outer0=extent(from,span,.01),outer1=extent(to,span,.01);
  addEdge(t,outer0,outer1);
  for(double y:{.32,.63,.94,1.25,1.56,1.87,2.19}){
   railBeam(b,Slate,extent(from,span-.012,y),extent(to,span-.012,y),.016,.012);
  }
  railBeam(b,Concrete,extent(from,span,2.21),extent(to,span,2.21),.275,.114);
  for(double y:{2.37,3.06})railBeam(b,Metal,extent(from,span,y),extent(to,span,y),.043,.048);
  V top=extent((from+to)*.5,span,2.22);
  b.box(Metal,P(top.X,top.Y),top.Z,.037,.037,.841);
 }else if(drop>.48&&!hillside&&r.x!=-7){
  // Recess the rail behind the warning strip. Keep a protective rail
  // wherever the fitted deck stands above its underlying terrain.
  addEdge(t,extent(from,span,.01),extent(to,span,.01));
  for(double z:{.24,.73,1.12})railBeam(b,Metal,extent(from,span,z),extent(to,span,z),.087,.074);
  b.box(Metal,P(outside.X,outside.Y),outside.Z,.061,.061,1.14);
 }
 b.color=save;
}
bool onRefuge(P p,double z,double& result)const{
 // Adjacent slabs overlap on inside curves. Choose the closest point
 // along the path before testing continuity with the previous footstep.
 double best=1.e6;
 for(const auto& pair:tiles){
  const auto& t=pair.Value;
  if(t.landings.IsEmpty()||(p-t.origin-P(500.,500.)).GetAbsMax()>522.)continue;
  for(const auto& edge:t.landings){
   P a(edge.a.X,edge.a.Y),d(edge.c.X-edge.a.X,edge.c.Y-edge.a.Y);
   double f=project(p,a,d);
   const double dist=(a+f*d-p).SizeSquared();
   if(dist>.753*.753)continue;
   const double h=FMath::Lerp(edge.a.Z,edge.c.Z,f);
   const double gap=FMath::Abs(z-h),score=dist+.185*gap*gap;
   if(gap<.44&&score<best){best=score;result=h;}
  }
 }
 return best<1.e6;
}

// Reviewed ground-level courtyards and the erroneous Jeungsan stair
// enclosure. The large Gaebong area overlaps 201 and both roads under
// its bridge. Tower 201 itself is a separate building (tile index 76).
struct EstateBaseFit{int x,y,id,kind,n;double x0,y0,x1,y1;};
static const EstateBaseFit* courtyardBase(FIntPoint key,int i){
 // Superseded one-storey polygons across the school zone centreline
 // and lanes on way 463988047. Keep parcel alignment for all other data.
 if(key==FIntPoint(-3,1)){
  static constexpr EstateBaseFit school[]={
  {-3,1,613,0,5,-2090.36,1672.23,-2080.65,1680.26},
  {-3,1,638,0,5,-2106.34,1674.40,-2089.90,1686.13},
  {-3,1,639,0,5,-2061.21,1650.42,-2050.41,1659.58},
  {-3,1,640,0,4,-2066.98,1653.27,-2057.24,1663.80},
  {-3,1,641,0,6,-2072.84,1657.19,-2062.57,1667.82},
  {-3,1,642,0,5,-2078.47,1661.85,-2069.68,1672.96},
  {-3,1,692,0,7,-2076.04,1643.39,-2066.03,1654.88},
  {-3,1,693,0,13,-2093.89,1644.76,-2078.87,1659.06},
  {-3,1,1114,0,7,-2122.20,1688.81,-2113.38,1698.96},
  {-3,1,1115,0,4,-2123.29,1685.48,-2115.30,1693.77},
  {-3,1,1116,0,4,-2115.14,1692.58,-2110.51,1701.39},
  {-3,1,1117,0,9,-2132.97,1692.86,-2122.14,1702.05},
  {-3,1,1126,0,10,-2137.08,1701.38,-2124.76,1714.49},
  {-3,1,1127,0,5,-2144.88,1698.23,-2137.94,1711.79},
  {-3,1,1134,0,6,-2163.22,1716.43,-2153.60,1726.33},
  {-3,1,1136,0,10,-2159.25,1703.58,-2147.67,1714.39},
  {-3,1,1137,0,4,-2164.72,1708.07,-2159.08,1714.81},
  {-3,1,1138,0,7,-2172.25,1714.21,-2163.23,1723.66},
  {-3,1,1145,0,6,-2182.63,1731.99,-2176.57,1737.49},
  {-3,1,1146,0,10,-2184.61,1722.15,-2174.73,1730.78},
  {-3,1,1147,0,8,-2185.53,1711.92,-2176.19,1720.05},
  {-3,1,1148,0,21,-2209.48,1712.40,-2186.46,1730.39},
  {-3,1,1149,0,13,-2197.23,1734.97,-2185.68,1746.23},
  {-3,1,1151,0,13,-2198.86,1743.49,-2187.21,1754.90},
  {-3,1,1152,0,4,-2207.62,1749.57,-2198.34,1758.17},
  {-3,1,1153,0,8,-2206.31,1738.77,-2198.87,1748.53},
  {-3,1,1208,0,5,-2222.47,1819.37,-2210.44,1828.17},
  {-3,1,1225,0,6,-2227.15,1793.32,-2220.43,1803.96},
  {-3,1,1226,0,4,-2227.76,1787.61,-2221.10,1793.51},
  {-3,1,1227,0,4,-2228.42,1779.27,-2221.23,1787.39},
  {-3,1,1511,0,7,-2117.63,1683.37,-2110.51,1692.16},
  {-3,1,1515,0,6,-2173.04,1709.20,-2165.18,1714.26},
  };
  for(const auto& r:school)if(i==r.id)return &r;
  return nullptr;
 }
 static constexpr EstateBaseFit records[]={
  {3,-3,619,3,22,3021.06,-3082.92,3252.64,-2863.65},
  {-12,8,26,0,22,-11595.69,8649.86,-11273.52,8791.44},
  {-7,-1,1228,0,6,-6738.34,-144.19,-6727.51,-128.98},
  {-11,8,1450,3,16,-10915.61,8496.12,-10560.23,8808.09}
 };
 for(const auto& r:records)if(r.id==i&&key==FIntPoint(r.x,r.y))return &r;
 return nullptr;
}
static const SeoulCourtPaths::Walk* courtyardPath(int road){
 for(const auto& s:SeoulCourtPaths::walks)if(s.mesh==road)return &s;
 return nullptr;
}
void jeungsanScreen(Tile& t,Builder& b){
 // OSM 839807115 is a stair head. Keep it off the adjoining exit lane
 // and leave the end at the crosswalk open. No fictitious tunnel link.
 const P centre(-6725.33447,-137.41963),u(.624293,-.781191),v(u.Y,-u.X);
 const FColor saved=b.color;
 auto at=[&](double s,double y,double z){
  P p=centre+u*s+v*y;
  return pos(p,terrain(p)+.148+z);
 };
 for(int j=0;j<5;j++){
  double lo=-12.27+1.92*j,hi=lo+1.92;
  b.ink(0x367866);
  V a=at(lo,3.66,0.),c=at(hi,3.66,0.);
  addEdge(t,a,c);addEdge(t,at(lo,6.25,0.),at(hi,6.25,0.));
  for(double off:{3.66,6.25}){
   auto side=[&](double z0,double z1,int mat){
    V q=at(lo,off,z0),r=at(hi,off,z0),s=at(hi,off,z1),p=at(lo,off,z1);
    b.face(mat,q,r,s,p);b.face(mat,p,s,r,q);
   };
   side(-.08,.25,Concrete);side(.25,1.79,Heritage);
   side(1.79,2.31,DeckGlass);
   for(double z:{.28,1.68,1.78,2.31})railBeam(b,MetalTint,at(lo,off,z),at(hi,off,z),.059,.069);
   for(double dx:{lo,hi})railBeam(b,MetalTint,at(dx,off,0.),at(dx,off,2.45),.088,.088);
  }
  b.ink(0x388679);
  V p=at(lo,3.56,2.37),q=at(hi,3.56,2.37),r=at(hi,6.34,2.57),s=at(lo,6.34,2.57);
  b.face(DeckGlass,p,q,r,s);b.face(DeckGlass,s,r,q,p);
  railBeam(b,MetalTint,p,s,.111,.126);
  for(double h:{.31,.89})railBeam(b,Metal,at(lo,3.84,h),at(hi,3.84,h),.049,.049);
 }
 for(double d:{-1.94,1.54}){
  V q=at(d,3.95,0.);
  b.box(Rubber,P(q.X,q.Y),q.Z,.144,.144,.928);
  for(double h:{.66,.765})b.box(Gold,P(q.X,q.Y),q.Z+h,.151,.151,.056);
 }
 b.color=saved;
}
void oryuRailScreen(Tile& t,Builder& b){
 // Residential side of the railway corridor, from the mapped land-use
 // boundary. Panel spacing, heights and colours are visual estimates.
 const P route[]={P(-11538.19,8782.13),P(-11378.35,8737.36),P(-11294.11,8719.18),P(-11282.7,8714.81)};
 FColor saved=b.color;
 for(int j=1;j<4;j++){
  P a=route[j-1],v=route[j]-a;int n=FMath::CeilToInt(v.Size()/3.37);
  for(int i=0;i<n;i++){
   P x=a+v*(double(i)/n),y=a+v*(double(i+1)/n);
   V low=pos(x,terrain(x)),high=pos(y,terrain(y));
   auto panel=[&](double z0,double z1,int material){
    V u(0.,0.,z0),w(0.,0.,z1);
    b.face(material,low+u,high+u,high+w,low+w);
    b.face(material,high+u,low+u,low+w,high+w);
   };
   panel(-.28,.84,Concrete);panel(.84,5.96,DeckGlass);
   b.ink(0x6d706c);
   railBeam(b,MetalTint,low,low+V(0.,0.,6.03),.127,.119);
   for(int k=0;k<6;k++){
    V bias(0.,0.,.84+1.023*k);
    railBeam(b,MetalTint,low+bias,high+bias,.095,.062);
   }
   addEdge(t,low,high);
  }
 }
 b.color=saved;
}

// Traverse both directions with the player collision radius and floor
// selector. Check that all paired gate sites and every raised seat load.
bool checkCourtyards(){
 int legs=0,walls=0,steps=0,blocked=0,stepJumps=0,contacts=0,landings=0,other=0;
 const auto oldCar=car;
 const double prior=lastZ;
 car.walking=true;
 auto move=[&](P p,int id,bool snap){
  if(!pilotStream(p))return false;
  if(snap)lastZ=terrain(p)+.137;
  car.x=p.X;car.y=p.Y;
  bool deck=false;
  double z=surface(p,deck);
  if(!roadClear(p,.30,z,deck)){
   ++blocked;
   if(blocked<=14)UE_LOG(LogTemp,Display,TEXT("COURT_STOP id=%d p=%.2f,%.2f z=%.2f d=%d"),id,p.X,p.Y,z,int(deck));
  }
  if(!snap&&FMath::Abs(z-lastZ)>.39)++stepJumps;
  lastZ=z;++steps;
  return true;
 };
 for(const auto& r:SeoulCourtPaths::walks){
  for(int dir:{1,-1}){
   ++legs;
   for(int i=1;i<r.newCount;++i){
    int x=dir==1?i-1:r.newCount-i;
    P a(r.line[x].x,r.line[x].y),d=P(r.line[x+dir].x,r.line[x+dir].y)-a;
    car.heading=FMath::Atan2(d.Y,d.X);
    int n=FMath::Max(1,FMath::CeilToInt(d.Size()/.242));
    for(int j=i==1?0:1;j<=n;++j)if(!move(a+d*(double(j)/n),r.mesh,!j))return false;
   }
  }
 }
 for(const auto& s:SeoulSeats::approaches){
  if(s.yellow)continue;
  P q(s.cx,s.cy);
  if(!pilotStream(q))return false;
  const auto* t=tiles.Find(FIntPoint(s.x,s.y));
  if(!t||t->landings.IsEmpty())return false;
  ++landings;
  int seen=0;
  for(const auto& edge:t->landings){
   V c=(edge.a+edge.c)*.5;
   const P p(c.X,c.Y);
   if((p-q).Size()>8.6)continue;
   bool deck=false;
   lastZ=c.Z;
   double h=surface(p,deck);
   if(!deck||FMath::Abs(h-c.Z)>.214||!roadClear(p,.26,h,deck)){
    if(++other<12)UE_LOG(LogTemp,Display,TEXT("REFUGE_STOP at=%d,%d:%d xy=%.2f,%.2f h=%.2f target=%.2f deck=%d"),s.x,s.y,s.pin,p.X,p.Y,h,c.Z,int(deck));
   }
   ++seen;
  }
  contacts+=seen;
  if(!seen)return false;
 }
 for(const FIntPoint& tile:{FIntPoint(-12,8),FIntPoint(3,-3),FIntPoint(-7,-1),FIntPoint(-11,8)}){
  int index=tile.X==-12?26:tile.X==3?619:tile.X==-11?1450:1228;
  const auto* r=courtyardBase(tile,index);
  if(!r||!pilotStream(P((r->x0+r->x1)*.5,(r->y0+r->y1)*.5)))return false;
  const auto* t=tiles.Find(tile);
  if(!t||!t->blocks.IsValidIndex(index)||!t->blocks[index].poly.IsEmpty())return false;
  ++walls;
 }
 car=oldCar;lastZ=prior;
 UE_LOG(LogTemp,Display,TEXT("COURT_CLEAR legs=%d steps=%d stops=%d grade=%d sites=%d seats=%d contacts=%d holds=%d"),
        legs,steps,blocked,stepJumps,walls,landings,contacts,other);
 return !blocked&&!stepJumps&&!other&&walls==4&&legs==16&&steps>6000&&landings==11&&contacts>80;
}

// Diagnostic surface evidence. Keep data in the isolated review directory.
// A rail inventory records the executed clipping callbacks for both tiers.
bool barrierReview=false;
TArray<float> railReviewParts,railReviewRoads;
void recordRail(FIntPoint key,int road,int leg,bool upper,double side,double u,double v,V a,V c){
 railReviewParts.Append({float(key.X),float(key.Y),float(road),float(leg),float(upper),float(side),
                         float(u),float(v),float(a.X),float(a.Y),float(a.Z),float(c.X),float(c.Y),float(c.Z)});
}
void recordSlab(FIntPoint key,int road,int leg,bool deck,double u,double v,V a,V c,V d,V e){
 railReviewRoads.Append({float(key.X),float(key.Y),float(road),float(leg),float(deck),float(u),float(v),
                         float(a.X),float(a.Y),float(a.Z),float(c.X),float(c.Y),float(c.Z),
                         float(d.X),float(d.Y),float(d.Z),float(e.X),float(e.Y),float(e.Z)});
}
bool saveRailInventory(){
 if(!barrierReview)return true;
 auto write=[](const TArray<float>& data,const TCHAR* name){
  auto file=FPaths::ProjectSavedDir()/name;
  return data.Num()&&FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(data.GetData()),data.Num()*sizeof(float)),*file);
 };
 UE_LOG(LogTemp,Display,TEXT("PARAPET_SURVEY rails=%d slabs=%d"),railReviewParts.Num()/14,railReviewRoads.Num()/19);
 return write(railReviewParts,TEXT("Parapets.bin"))&&write(railReviewRoads,TEXT("Carriageways.bin"));
}

bool useOpenings=true;
