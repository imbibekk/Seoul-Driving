// Two independent streets pass above Samil-daero. Keep the map vertices,
// grade profile and the deck shell separate from the approach graph.
bool samilActive=false;
// Only generated lamps are candidates for omission. Check every nearby
// elevated road, including ramps belonging to another road or map tile.
// The lamp shell spans 8.25 m. Reserve a 2.2 m car and the deck surface.
// The 16 cm inset keeps parapet lights on the edge of their own deck.
int testedLamp=0,omittedSideLamp=0,omittedLowerLamp=0;
int intrusionAt(P p,double z)const{
 int result=0;
 network.around({p.X,p.Y},17.,[&](int k){
  if(result)return;
  const auto& e=network.links[k];
  if(!(e.flags&2)||(e.flags&SeoulRoads::Network::coveredFlag))return;
  const auto d=xy(p)-network.nodes[e.a].p,heading=network.dir(k);
  const double along=std::clamp(d.dot(heading),0.,e.len);
  const double lateral=(d-heading*along).size2();
  if(lateral>FMath::Square(.5*e.width+.18))return;
  const double roadZ=network.zAt(k,along);
  if(roadZ+.137+2.2<z||roadZ>z+8.65)return;
  const bool below=roadZ-z>1.65;
  if(below||lateral<FMath::Square(.5*e.width-.16))result=below?2:1;
 });
 return result;
}

// Lamp bases are at road-deck height. A light high over a different
// street must not occupy a car-length rectangle in the lower layer.
bool elevatedLamp(P p,double radius,double z)const{
 const auto* t=tiles.Find(cell(p));
 if(!t)return false;
 const auto* postsAbove=t->elevatedPosts.Find(t->bin(p));
 if(!postsAbove)return false;
 for(const V& lamp:*postsAbove){
  if(z+2.2<lamp.Z||z>lamp.Z+8.25)continue;
  if((P(lamp.X,lamp.Y)-p).SizeSquared()<FMath::Square(.14+radius))return true;
 }
 return false;
}

static P plazaEdge(){return P(1388.375,2037.805);}
static P plazaAxis(){return P(.90394225,-.42765455);}
static P plazaTravel(){return P(.42765455,.90394225);}
static P archCentre(){return P(1362.51,1883.22);}
static P archAxis(){return P(.18255,.983196).GetSafeNormal();}
static P archSide(){const P f=archAxis();return P(-f.Y,f.X);}
double plazaBed(double s,double u)const{
 const double sb=38.805-.024*u,nb=39.729-.081*FMath::Max(0.,u)-.008*FMath::Min(0.,u);
 return FMath::Lerp(sb,nb,FMath::SmoothStep(9.,28.,s));
}
double samilGrade(P p,double z)const{
 if(samilActive&&p.X>11870.&&p.X<12200.&&p.Y> -4940.&&p.Y< -4350.)z=sinnaeGrade(p,z);
 // The last section of Sowol-ro 3-gil lies below the coarsely sampled
 // hillside. Match the carriageway to the cutting. Blend its verges
 // into the park and leave the surface above the tunnel intact.
 if(samilActive&&p.X>179.&&p.X<267.&&p.Y>2190.&&p.Y<2329.){
  const auto& sowolProfile=SeoulSamil::curve;
  constexpr int lastKnot=int(UE_ARRAY_COUNT(SeoulSamil::curve))-1;
  double best=19.*19.,target=z,endBlend=0.;
  for(int k=0;k<lastKnot;k++){
   const P a(sowolProfile[k][0],sowolProfile[k][1]),m(sowolProfile[k+1][0]-a.X,sowolProfile[k+1][1]-a.Y);
   const double inv=1./m.Size(),length=1./inv;
   const double t=FMath::Clamp(((p-a)|m)*inv,k?0.:-17.,length+(k+1==lastKnot?17.:0.));
   const double dist2=(p-a-m*(t*inv)).SizeSquared();
   if(dist2>=best)continue;
   best=dist2;
   target=FMath::Lerp(sowolProfile[k][2],sowolProfile[k+1][2],t*inv);
   endBlend=1.-FMath::SmoothStep(2.,17.,FMath::Max(-t,t-length));
  }
  return FMath::Lerp(z,target,(1.-FMath::SmoothStep(8.,19.,FMath::Sqrt(best)))*endBlend);
 }
 if(!samilActive||p.X<1295.||p.X>1470.||p.Y<1796.||p.Y>2094.)return z;
 P d=p-plazaEdge();
 const double s=d|plazaAxis(),v=d|plazaTravel();
 if(s>-11.&&s<49.&&v> -57.&&v<30.){
  double g=1.-FMath::SmoothStep(v<0.?32.:8.,v<0.?57.:30.,FMath::Abs(v));
  g*=FMath::SmoothStep(-11.,1.,s)*(1.-FMath::SmoothStep(37.,49.,s));
  if(g>0.)return FMath::Lerp(z,plazaBed(s,v),g);
 }
 // A 50 m terrain cell has a severe cross-slope at the park footbridge.
 // Sample the centre of the two approaches, fading to unmodified hills.
 d=p-archCentre();
 const P f=archAxis();
 const double x=d|archSide(),along=d|f;
 if(FMath::Abs(along)<83.&&FMath::Abs(x)<23.){
  double blend=(1.-FMath::SmoothStep(15.,along>0.?41.:83.,FMath::Abs(along)))*(1.-FMath::SmoothStep(10.,23.,FMath::Abs(x)));
  if(blend>0.)return FMath::Lerp(z,sampledTerrain(archCentre()+f*along)-.012*FMath::Abs(x),blend);
 }
 return z;
}
// Fixed location and orientation of the registered four-corner toll roof.
// Heights, truss details and booth spacing are reconstructions. Preserve
// all four corners and use the actual islands, not the roof, for collision.
bool samilToll(Tile& t,Builder& b,Block& site,Bytes& file,int ni){
 const P ring[]={P(1391.55,2044.62),P(1385.20,2030.99),P(1419.21,2015.34),P(1425.94,2027.91)};
 if(site.poly.Num()!=4||site.ends.Num()!=1||ni!=6)return false;
 for(int i=0;i<4;i++)if((site.poly[i]-ring[i]).Size()>.025)return false;
 for(int i=0;i<ni;i++)if(!site.poly.IsValidIndex(file.i()))return false;
 FColor prior=b.color;
 const P axis=plazaAxis(),u=plazaTravel();
 auto ptAt=[&](double x,double y){return plazaEdge()+axis*x+u*y;};
 constexpr double roof=45.38;
 auto gatePart=[&](int material,double x,double y,double z,double w,double d,double h){b.beam(material,ptAt(x,y),axis,z,w,d,h);};
 // White fascia, dark upper strip, exposed steel ribs and narrow skylights.
 for(int i=0;i<4;i++){
  V p=pos(site.poly[i],roof),q=pos(site.poly[(i+1)%4],roof);
  V lip(0.,0.,.87),cap(0.,0.,1.12);
  b.face(Concrete,p,q,q+lip,p+lip);b.face(Concrete,q,p,p+lip,q+lip);
  b.face(Slate,p+lip,q+lip,q+cap,p+cap);b.face(Slate,q+lip,p+lip,p+cap,q+cap);
 }
 for(int i=0;i<18;i++){
  const double a=i/18.,d=(i+1)/18.;
  auto node=[&](double atEnd,int side){return pos(FMath::Lerp(site.poly[side],site.poly[3-side],atEnd),roof+.89);};
  int material=(i%5==2)?Glass:Slate;
  b.face(material,node(a,0),node(d,0),node(d,1),node(a,1),P(0,0),P(2,7),false,true);
  b.face(material,node(a,1),node(d,1),node(d,0),node(a,0));
  gatePart(Metal,(i+.5)*2.101,0.,roof-.13,.125,13.3,1.05);
 }
 for(int i=-3;i<=3;i++)gatePart(Metal,18.9,1.97*i,roof-.19,37.,.10,.17);
 for(double s:{2.,6.7,10.,14.3,18.65,22.9,26.5,29.99,34.4})for(double along:{-5.1,0.,5.1}){
  gatePart(Light,s,along,roof-.255,.66,.35,.053);
  if(along!=0.)continue;
  const P p=ptAt(s,0.);t.bulbs.Add(pos(p,roof-.27));
 }
 // Concrete islands outside both surveyed through-lane pairs. Colliders
 // share the geometry and use closed polygons in the existing parcel ID.
 site.poly.Reset();site.ends.Reset();site.top=roof+1.12;site.datum=38.4;
 for(double x:{.98,4.12,12.65,16.7,20.72,24.27,32.38,36.65}){
  const double z=plazaBed(x,0.);
  gatePart(Concrete,x,0.,z-.42,.95,8.8,.78);
  gatePart(Gold,x,0.,z+.36,.91,3.0,1.22);
  gatePart(Glass,x,0.,z+1.57,.88,2.97,.86);
  gatePart(Gold,x,0.,z+2.43,1.0,3.13,.17);
  for(double side:{-1.,1.}){
   gatePart(Slate,x+.44*side,0.,z+1.45,.048,3.05,.14);
   gatePart(Metal,x,side*3.1,z+.35,.32,.34,roof-z+.04);
   gatePart(Gold,x,side*3.1,z+.34,.37,.41,1.13);
   gatePart(Metal,x,side*1.49,z+1.52,.94,.065,.95);
   gatePart(Slate,x,side*4.18,z+.32,.9,.25,.54);
   for(int j=-1;j<2;j++)gatePart(Gold,x+j*.27,side*4.32,z+.35,.13,.062,.46);
  }
  for(double offset:{-.42,.42})gatePart(Metal,x+offset,0.,z+1.5,.06,.07,.97);
  site.poly.Add(ptAt(x-.49,-4.42));site.poly.Add(ptAt(x+.49,-4.42));
  site.poly.Add(ptAt(x+.49,4.42));site.poly.Add(ptAt(x-.49,4.42));
  site.ends.Add(site.poly.Num());
 }
 // The unmarked part of the apron ends at the surveyed lane edges.
 for(int i=0;i<38;i++)for(int j=-16;j<16;j++){
  const double x=i+.5;
  if(x<1.||x>37.)continue;
  if((x>4.8&&x<12.6)||(x>24.55&&x<32.55))continue;
  auto at=[&](double f,double a){P p=ptAt(f,a);return pos(p,terrain(p)+.073);};
  b.face(Road,at(i,j),at(i+1,j),at(i+1,j+1),at(i,j+1),P(i,j)*.15,P(i+1,j+1)*.15,false,true);
 }
 for(double x:{6.7,10.,14.7,18.7,22.5,26.6,29.95,34.46}){
  for(double sign:{-1.,1.}){
   gatePart(Slate,x,sign*7.22,roof+.06,1.1,.12,.56);
   gatePart(GreenLight,x,sign*7.3,roof+.14,.26,.06,.3);
  }
 }
 b.color=prior;
 return true;
}
// The two short OSM layer -1 ways are below a pedestrian bridge, not two
// new tunnels through the mountain. Continue the adjoining road material,
// lane count and vehicle bins below a separate roof, with no turn at XY.
static P samilWalkA(){return P(1337.47,1888.92);}
static P samilWalkB(){return P(1380.50,1877.69);}
static double samilVault(double x){
 return 8.42-.0208*FMath::Square(x-.825);
}
// The tread profile is estimated. At either landing the original height
// field and plan coordinates take over again. Clamp the roof to the walk
// centreline so wheel heights below do not affect the bridge.
double samilPathHeight(P p)const{
 const P a=samilWalkA(),b=samilWalkB(),axis=b-a,c=archCentre();
 const double x=(a+axis*project(p,a,axis)-c)|archSide();
 const double top=sampledTerrain(c)+1.05;
 if(x>10.90)return FMath::Lerp(top+samilVault(10.90),terrain(a),(x-10.90)/(((a-c)|archSide())-10.90));
 if(x< -9.25)return FMath::Lerp(top+samilVault(-9.25),terrain(b),(-9.25-x)/(-9.25-((b-c)|archSide())));
 return top+samilVault(x);
}
double samilFootContact(P p,double level,bool snap)const{
 if(!samilActive||!car.walking||(p-archCentre()).GetAbsMax()>29.)return level;
 const P a=samilWalkA(),axis=samilWalkB()-a;
 if((p-a-axis*project(p,a,axis)).Size()>1.14)return level;
 const double z=samilPathHeight(p)+.137;
 return FMath::Abs((snap?level:lastZ)-z)<.67?z:level;
}
bool samilObstacle(P p,double r,double z)const{
 if(!samilActive||(p-archCentre()).GetAbsMax()>31.)return false;
 const P a=samilWalkA(),axis=samilWalkB()-a;
 const double t=project(p,a,axis);
 const double pathDist=(p-a-axis*t).Size();
 const double x=(p-archCentre())|archSide(),v=(p-archCentre())|archAxis();
 if(car.walking&&pathDist<1.35&&FMath::Abs(z-samilPathHeight(p)-.137)<.56)
  return t>.004&&t<.996&&pathDist+r>1.12;
 if(FMath::Abs(v)>12.+r)return false;
 // Both concrete abutments and the narrow centre handrail are solid.
 if(x>=-9.25-r&&x<=10.9+r){
  if(x< -9.25+r||x>10.9-r)return true;
  const double median=FMath::Lerp(-.112,.335,(v+13.16)/26.36)-.085;
  if(FMath::Abs(x-median)<.065+r)return true;
 }
 if(pathDist<1.12+r&&z<samilPathHeight(p)-.36&&(x< -9.25||x>10.90))return true;
 return false;
}
// Procedural undergrowth does not override identified pavement. This uses
// the rendered tile's own index, which includes fitted and new roadways.
bool insidePaving(const Tile& t,P p,double pad)const{
 if(const auto* ids=t.vehicleBins.Find(t.bin(p)))for(int i:*ids){
  const Segment& s=t.roads[i];const P d=s.b-s.a;
  if((p-s.a-d*project(p,s.a,d)).SizeSquared()<FMath::Square(s.w+pad))return true;
 }
 if(samilActive){
  if((p-archCentre()).GetAbsMax()<29.){
   const P a=samilWalkA(),axis=samilWalkB()-a;
   if((p-a-axis*project(p,a,axis)).Size()<1.22+pad)return true;
   if(FMath::Abs((p-archCentre())|archAxis())<12.4&&FMath::Abs((p-archCentre())|archSide())<11.75)return true;
  }
  const P d=p-plazaEdge();
  if(FMath::Abs(d|plazaTravel())<16.6&&FMath::Abs((d|plazaAxis())-18.9)<19.)return true;
 }
 return false;
}
void greenOverpass(TArray<FTransform>& herbs)const{
 // The surface survey places the park over both carriageways. Sample
 // low foliage on the planted roof only. Keep the mapped path clear.
 const P a=samilWalkA(),axis=samilWalkB()-a;
 const double z=sampledTerrain(archCentre());
 for(int i=-8;i<=10;i++)for(int j=-11;j<=11;j++){
  uint32 rnd=uint32(i+18)*18285877u+uint32(j+21)*77176091u;
  rnd=(rnd^(rnd>>16))*0x7feb352du;
  const double x=i+((rnd%31)-15.)*.022,v=j+(((rnd>>9)%31)-15.)*.021;
  P p=archCentre()+archSide()*x+archAxis()*v;
  if((p-a-axis*project(p,a,axis)).Size()<1.91)continue;
  double scale=.54+double((rnd>>13)%51)*.012;
  herbs.Emplace(FRotator(0.,rnd%360,0.),pos(p,z+samilVault(x)+.916)*100.,V(scale,scale,scale*1.09));
 }
}
bool samilUnderpass(Tile& t,Builder& b){
 FColor previous=b.color;
 for(int j=0;j<2;j++){
  const auto& e=network.links[SeoulSamil::routes[j].last];
  const P a=pt(network.nodes[e.a].p),d=pt(network.nodes[e.b].p);
  if(e.way!=(j?769116602ULL:769116604ULL)||e.lanes!=(j?2:3)||e.len<24.||e.len>28.)return false;
  const P u=(d-a).GetSafeNormal(),v(-u.Y,u.X);
  const double half=e.width*.5;
  PaintPlan plan;plan.limit=50;plan.total=e.len;
  t.roads.Add({a,d,half,terrain(a),terrain(d),false,false,true,e.lanes,50});
  auto spot=[&](double k,double offset,double z){
   const P p=a+k*u+offset*v;return pos(p,terrain(p)+.123+z);
  };
  for(int l=0;l<22;l++){
   const double from=e.len*l/22.-.006,to=e.len*(l+1)/22.+.006;
   for(int i=0;i<6;i++){
    double x=half*(i/3.-1.),y=x+half/3.;
    applyLane(b,spot(from,x,0.),spot(to,x,0.),spot(to,y,0.),spot(from,y,0.),
      from,to,x,y,P(-.25,e.len+.25),plan,e.width,e.lanes,true,true,false);
   }
   // Guard painted outer edges. The divider between carriageways remains
   // separate and the ramps meet the exact endpoints of the tile meshes.
   for(double side:{-1.,1.}){
    double offset=(half+.085)*side;
    auto rail=[&](int material,double h,double dz){
     V a0=spot(from,offset,h),b0=spot(to,offset,h),up(0.,0.,dz);
     b.face(material,a0,b0,b0+up,a0+up);b.face(material,b0,a0,a0+up,b0+up);
    };
    rail(Concrete,-.09,.29);
    if(side<0.&&!j){
     if(l%2==0)b.box(Metal,P(spot(from,offset,0.).X,spot(from,offset,0.).Y),spot(from,offset,.18).Z,.078,.088,.73);
     rail(Metal,.56,.08);rail(Metal,.86,.062);
    }
   }
  }
 }
 const P f=archAxis(),left=archSide(),base=archCentre();
 const double floorBase=sampledTerrain(base);
 auto node=[&](double v,double x,double h){return pos(base+f*v+left*x,floorBase+h);};
 auto both=[&](int mat,V a,V d,V e,V c){
  b.face(mat,a,d,e,c);b.face(mat,c,e,d,a);
 };
 // Cast segments, a low parapet, and a planted deck follow the arch.
 // Use a reinforced edge at the two mouths and expansion bands below.
 for(int j=0;j<48;j++){
  double a=FMath::Lerp(-9.25,10.9,j/48.),d=FMath::Lerp(-9.25,10.9,(j+1)/48.);
  double lo=samilVault(a),hi=samilVault(d);
  both(Concrete,node(-12.,a,lo),node(12.,a,lo),node(12.,d,hi),node(-12.,d,hi));
  b.face(Park,node(-12.,a,lo+.97),node(-12.,d,hi+.97),node(12.,d,hi+.97),node(12.,a,lo+.97),
         P(a*.35,0.),P(d*.35,8.),false,true);
  for(double v:{-11.88,-6.1,5.85,11.63}){
   both(Cement,node(v,a,lo-.038),node(v+.25,a,lo-.038),node(v+.25,d,hi-.038),node(v,d,hi-.038));
  }
  for(double v:{-12.,12.}){
   auto band=[&](int m,double y,double z0,double z1){
    both(m,node(y,a,lo+z0),node(y,d,hi+z0),node(y,d,hi+z1),node(y,a,lo+z1));
   };
   band(Concrete,v,0.,1.07);
   band(Cement,v*1.001,.76,1.08);
   band(Cement,v*1.002,.03,.14);
   band(Metal,v*1.002,.69,.727);
   if(j%4==0)b.beam(Metal,base+v*f+left*a,left,floorBase+lo+1.05,.06,.06,1.16);
   for(double h:{1.145,1.62,2.17})band(Metal,v,h,h+.035);
   if(j%2==0)band(Metal,v,1.84,1.861);
  }
 }
 // The outer pieces are filled to the terrain, with a retaining face
 // underneath each landing. The bank never covers a driving lane.
 for(double side:{-9.25,10.9}){
  const double high=samilVault(side)+.975;
  const double sign=side>0.?1.:-1.;
  const P end=side>0.?samilWalkA():samilWalkB();
  const double toe=((end-base)|left);
  both(Cement,node(-12.,side,-12.),node(12.,side,-12.),node(12.,side,high),node(-12.,side,high));
  for(double s:{-1.,1.}){
   const double v=12.*s;
   auto edge=[&](double x){
    P p=base+left*x+f*v;
    double t=(x-side)/(toe-side);
    double grade=FMath::Lerp(floorBase+high,terrain(p)-.08,t);
    return pos(p,FMath::Max(grade,terrain(p)-.08));
   };
   for(int panelIndex=0;panelIndex<8;panelIndex++){
    double x=FMath::Lerp(side,toe,panelIndex/8.),y=FMath::Lerp(side,toe,(panelIndex+1)/8.);
    V l=edge(x),r=edge(y);
    both(Cement,node(v,x,-11.),node(v,y,-11.),r,l);
    auto centre=[&](double h){
     const double t=(h-side)/(toe-side);
     return node(0.,h,FMath::Lerp(high,terrain(end)-floorBase-.11,t));
    };
    b.face(Park,centre(x),centre(y),r,l,P(0.,0.),P(.45,3.5),false,true);
   }
   P edgePt=base+left*side+f*v;
   double ground=terrain(edgePt);
   b.beam(Cement,edgePt+left*sign*.265,left,ground-.4,.57,.71,floorBase+high-ground+.42);
   b.beam(Concrete,edgePt+left*sign*.265,left,ground-.15,.72,.89,1.13);
   double z0=terrain(edgePt);
   for(int k=0;k<12;k++){
    double start=v+k*s,finish=start+s,x=side+sign*k*.11,d=x+sign*.11;
    if((s>0.&&side<0.)||(s<0.&&side<0.&&k>8))continue;
    const double z1=terrain(base+left*d+f*finish);
    auto p=[&](double y,double across,double h){return pos(base+left*across+f*y,h);};
    double cap0=z0+1.1,cap1=z1+1.1;
    both(Cement,p(start,x,z0-.64),p(finish,d,z1-.64),p(finish,d,cap1),p(start,x,cap0));
    both(Concrete,p(start,x,cap0-.08),p(finish,d,cap1-.08),p(finish,d,cap1),p(start,x,cap0));
    z0=z1;
   }
  }
 }
 // Preserve the exact two ends of the 2.2 m mapped path. The narrow
 // lower landing uses steps under a continuous contact surface.
 P a=samilWalkA(),d=samilWalkB(),u=(d-a).GetSafeNormal(),v(-u.Y,u.X);
 for(int i=0;i<220;i++){
  P p=FMath::Lerp(a,d,i/220.),q=FMath::Lerp(a,d,(i+1)/220.);
  double lo=samilPathHeight(p)+.122,hi=samilPathHeight(q)+.122;
  bool steps=((p-base)|left)<-9.25;
  double top=steps?lo:hi;
  b.face(Floor,pos(p-v*1.10,lo),pos(q-v*1.10,top),pos(q+v*1.10,top),pos(p+v*1.10,lo),P(i*.07,0),P((i+1)*.07,.68),false,true);
  if(steps)both(Concrete,pos(q-v*1.10,lo),pos(q+v*1.10,lo),pos(q+v*1.10,hi),pos(q-v*1.10,hi));
  for(double sign:{-1.,1.}){
   P l=p+v*1.10*sign,r=q+v*1.10*sign;
   both(Concrete,pos(l,lo-.59),pos(r,hi-.59),pos(r,top),pos(l,lo));
   if(i%7==0)b.box(Metal,l,lo,.057,.057,1.08);
   for(double h:{.44,.97})both(Metal,pos(l,lo+h),pos(r,hi+h),pos(r,hi+h+.063),pos(l,lo+h+.063));
  }
 }
 b.color=previous;
 return true;
}
// Query the normal streamed collision data. The disabled surface-only
// test of the toll wall must never be used for an updated graded exit.
bool samilReview(){
 if(!samilActive||!pilotLoad())return false;
 int laneSamples=0,failed=0,covered=0,roadDeck=0;
 auto run=[&](int edge){
  const auto& link=network.links[edge];
  const int count=FMath::Max(2,FMath::CeilToInt(link.len/.55));
  bool logged=false;
  for(int j=0;j<count;j++){
   double at=(j+.5)*link.len/count;
   P p=pt(network.laneAt(edge,at)),u=pt(network.dir(edge));
   if(!pilotStream(p)){UE_LOG(LogTemp,Error,TEXT("SAMIL_STREAM %d %.2f,%.2f"),edge,p.X,p.Y);return false;}
   double z=network.zAt(edge,at)+.137;
   const bool deck=link.flags&2;
   if(link.flags&SeoulRoads::Network::gradedFlag){
    auto layer=levels.find(xy(p),z-.137,.16,.45);
    if(!layer.road||layer.road->way!=link.way||!layer.inside(1.03)){
     UE_LOG(LogTemp,Error,TEXT("SAMIL_LAYER_MISMATCH %d %.2f"),edge,at);return false;
    }
    if(layer.road->covered())covered++;
   }else if(!deck)z=terrain(p)+.137;
   if(deck)roadDeck++;
   laneSamples++;
   if(!within(p)||!roadClear(p,1.12,z,deck)||busReserve(p,u,1.46)||(!deck&&(hitsDock(p,1.12)||islandOverlap(p,2.82,u)))){
    if(!logged){
     UE_LOG(LogTemp,Display,TEXT("SAMIL_HOLD id=%d at=%.2f xy=%.3f,%.3f z=%.3f cause=%s"),edge,at,p.X,p.Y,z,pilotObstacle(p,1.12,deck,z));
     logged=true;
    }
    failed++;
   }
  }
  return true;
 };
 for(int i=SeoulSamil::first;i<SeoulSamil::first+SeoulSamil::count;i++)if(!run(i))return false;
 if(!run(691825)||!run(689345)||!run(689346)||!run(689347))return false;
 if(!pilotStream(archCentre()))return false;
 int pedestrian=0,soffit=0;
 double gap=1.e6,maxStepM=0.;
 const P axis=samilWalkB()-samilWalkA();
 auto snapshot=car;double previousZ=lastZ;
 for(bool forward:{true,false}){
  car.walking=true;
  lastZ=terrain(forward?samilWalkA():samilWalkB())+.137;
  for(int j=0;j<=256;j++){
   P p=samilWalkA()+axis*((forward?j:256-j)/256.);
   car.x=p.X;car.y=p.Y;
   bool deck=false;
   double z=surface(p,deck);
   if(deck||FMath::Abs(z-lastZ)>.49||FMath::Abs(z-samilPathHeight(p)-.137)>.022||!roadClear(p,.24,z,deck)){
    UE_LOG(LogTemp,Error,TEXT("SAMIL_FOOT_HOLD %d %d %.3f %.3f z=%.3f last=%.3f expected=%.3f deck=%d clear=%d"),int(forward),j,p.X,p.Y,z,lastZ,samilPathHeight(p)+.137,int(deck),int(roadClear(p,.24,z,deck)));
    return false;
   }
   maxStepM=FMath::Max(maxStepM,FMath::Abs(z-lastZ));lastZ=z;pedestrian++;
  }
 }
 car=snapshot;lastZ=previousZ;
 for(int k=0;k<2;k++){
  const auto& e=network.links[SeoulSamil::routes[k].last];
  const P a=pt(network.nodes[e.a].p),b=pt(network.nodes[e.b].p);
  const P u=(b-a).GetSafeNormal(),v(-u.Y,u.X);
  for(int j=0;j<=160;j++)for(int lane=0;lane<e.lanes;lane++){
   const double x=e.width*((lane+.5)/e.lanes-.5);
   P p=FMath::Lerp(a,b,j/160.)+v*x;
   if(FMath::Abs((p-archCentre())|archAxis())>12.)continue;
   double z=terrain(p)+.137;
   if(!roadClear(p,1.12,z,false)){
    UE_LOG(LogTemp,Error,TEXT("SAMIL_MOUTH_HOLD %d:%d %d %.3f %.3f"),k,lane,j,p.X,p.Y);return false;
   }
   for(double across:{-1.12,0.,1.12}){
    P at=p+v*across;
    const double clear=sampledTerrain(archCentre())+samilVault((at-archCentre())|archSide())-.038-terrain(at)-.137;
    gap=FMath::Min(gap,clear);soffit++;
   }
  }
 }
 UE_LOG(LogTemp,Display,TEXT("SAMIL_BRIDGE pedestrian=%d maxStep=%.3f clearance=%d minHeight=%.3f"),pedestrian,maxStepM,soffit,gap);
 if(pedestrian!=514||gap<4.50||soffit<1800)return false;
 // Four failures in the traffic replays. At Seogang a 5.8 m vertical
 // gap put a lamp on the road below through the upper carriageway.
 struct LampSite{P base;double z;int reason;int id;};
 const LampSite sites[]={
  {P(-9964.011,87.634),-17.10,1,82},
  {P(-4238.931,3464.167),-20.41,2,190703},
  {P(5602.561,-2462.413),3.10,1,522302},
  {P(2780.811,5071.724),-15.27,1,425922}
 };
 int spanChecks=0;
 for(const auto& site:sites){
  if(!pilotStream(site.base)||intrusionAt(site.base,site.z)!=site.reason){
   UE_LOG(LogTemp,Error,TEXT("DECK_LAMP_MISMATCH %d reason=%d"),site.id,intrusionAt(site.base,site.z));
   return false;
  }
  for(int edge=site.id-1;edge<=site.id+1;edge++){
   const auto& link=network.links[edge];
   if(!(link.flags&2))return false;
   for(int k=0;k<=40;k++){
    double along=link.len*k/40.;
    auto point=pt(network.laneAt(edge,along));
    auto height=network.zAt(edge,along)+.137;
    if(!roadClear(point,1.12,height,true)){
     UE_LOG(LogTemp,Error,TEXT("DECK_LAMP_HOLD %d k=%d p=%.3f,%.3f height=%.3f"),edge,k,point.X,point.Y,height);
     return false;
    }
    spanChecks++;
   }
  }
 }
 UE_LOG(LogTemp,Display,TEXT("DECK_LAMP_OK samples=%d"),spanChecks);
 // A through street passes under the southern deck. The base of this
 // right-hand lamp used to block the ground lane on trip 7941.
 const P lower(2340.039,3703.621),deckLight(2339.167,3704.157);
 if(!pilotStream(lower))return false;
 double h=terrain(lower)+.137;
 if(hitsDock(lower,.92)||elevatedLamp(lower,1.12,h)||!roadClear(lower,1.12,h,false)||
    !elevatedLamp(deckLight,.31,1.874+.137)||roadClear(deckLight,.31,1.874+.137,true)){
  UE_LOG(LogTemp,Error,TEXT("HANNAM_LAMP_FAIL %.3f dock=%d lower=%d upper=%d"),h,int(hitsDock(lower,.92)),int(elevatedLamp(lower,1.12,h)),int(elevatedLamp(deckLight,.31,2.011)));
  return false;
 }
 UE_LOG(LogTemp,Display,TEXT("HANNAM_LAMP_OK lower=clear deck=solid"));
 UE_LOG(LogTemp,Display,TEXT("SAMIL_REVIEW samples=%d bore=%d deck=%d rejected=%d"),laneSamples,covered,roadDeck,failed);
 return !failed&&covered>2600&&roadDeck>1300;
}
