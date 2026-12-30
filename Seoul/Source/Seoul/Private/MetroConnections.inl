// Grade separation is an additional layer. Never lower the hillside or the
// plaza when placing the road below it. See Tools/connection_build.py.
#include "MetroRaised.inl"
RoadLevels::Map levels;
bool originalRoutes=false;
// A separate, reversible conflict layer. Both the visible walls and the
// collision polygon use the same residual footprint. The original tile and
// all address, tour and registry indices keep their original numbering.
struct SurfaceConflict{
 int sourceCount=0;
 P low,high;
 TArray<P> poly;
 TArray<int> ends,roof;
};
TMap<FIntPoint,TMap<int,SurfaceConflict>> roadOverlaps;
bool readOverlaps(){
 Bytes change;
 if(!change.load(TEXT("PilotFootprints.bin"))||change.i()!=0x31545046)return false;
 int count=change.i();
 if(count<0||count>20000)return false;
 for(int k=0;k<count;k++){
  int x=change.i(),y=change.i(),id=change.i();
  if(x< -60||x>60||y< -60||y>60||id<0||id>=100000)return false;
  auto& district=roadOverlaps.FindOrAdd(FIntPoint(x,y));
  if(district.Contains(id))return false;
  auto& item=district.Add(id);
  item.sourceCount=change.i();item.low=change.point();item.high=change.point();
  if(item.low.ContainsNaN()||item.high.ContainsNaN()||item.sourceCount<3||item.sourceCount>50000)return false;
  int nr=change.i(),np=change.i(),ni=change.i();
  if(nr<0||nr>5000||np<nr*3||np>50000||ni%3||ni<3*nr||ni>200000||(!nr&&(np||ni)))return false;
  int previous=0;
  for(int j=0;j<nr;j++){
   int stop=change.i();if(stop<previous+3||stop>np)return false;
   item.ends.Add(stop);previous=stop;
  }
  if(previous!=np)return false;
  for(int j=0;j<np;j++){
   P p=change.point();
   if(p.ContainsNaN()||p.X<item.low.X-.025||p.Y<item.low.Y-.025||p.X>item.high.X+.025||p.Y>item.high.Y+.025)return false;
   item.poly.Add(p);
  }
  for(int j=0;j<ni;j++){
   int n=change.i();if(!item.poly.IsValidIndex(n))return false;
   item.roof.Add(n);
  }
  // An unregistered strip remained inside the turn at Wirye. Keep all
  // three remaining parts. Roof, walls and collision share the same ring.
  if(x==14&&y==11&&id==121){
   if(item.poly.Num()!=StreetFits::originalCount)return false;
   item.poly.Reset();item.ends.Reset();item.roof.Reset();
   for(const auto& v:StreetFits::outline)item.poly.Add(P(v.x,v.y));
   item.ends.Append(StreetFits::ends,UE_ARRAY_COUNT(StreetFits::ends));
   item.roof.Append(StreetFits::roof,UE_ARRAY_COUNT(StreetFits::roof));
  }
 }
 return change.n==change.b.Num();
}
TMap<FIntPoint,TSet<int>> modelRamps;
bool readRamps(){
 Bytes lanes,widths;
 if(!lanes.load(TEXT("PilotRamps.bin"))||!network.loadFeeders(lanes.b.GetData(),lanes.b.Num())||
    !widths.load(TEXT("PilotWidths.bin"))||widths.i()!=0x31575052)return false;
 int count=widths.i();
 if(count<=0||count>10000||widths.b.Num()!=8+12*count)return false;
 for(int j=0;j<count;j++){
  int x=widths.i(),y=widths.i(),index=widths.i();
  if(x< -60||x>60||y< -60||y>60||index<0||index>=100000)return false;
  auto& set=modelRamps.FindOrAdd(FIntPoint(x,y));
  if(set.Contains(index))return false;
  set.Add(index);
 }
 return true;
}
int boundaryFirst=-1;
bool boundaryRoad(P p)const{
 if(boundaryFirst<0)return false;
 bool onRoad=false;
 auto q=xy(p);
 network.around(q,2.,[&](int id){
  if(id<boundaryFirst||onRoad)return;
  const auto& link=network.links[id];
  const auto axis=network.dir(id);
  auto d=q-network.nodes[link.a].p;
  auto along=std::clamp(d.dot(axis),0.,link.len);
  // Permit only the mapped approach itself beyond the district boundary.
  if((d-axis*along).size2()<=link.width*link.width*.25)onRoad=true;
 });
 return onRoad;
}
bool loadLevels(){
 originalRoutes=FParse::Param(FCommandLine::Get(),TEXT("OriginalLinks"));
 if(originalRoutes)return true;
 Bytes roads,graph;
 if(!roads.load(TEXT("GradedRoads.bin"))||!levels.load(roads.b.GetData(),roads.b.Num())||
    !graph.load(TEXT("Connections.bin"))||!network.loadConnections(graph.b.GetData(),graph.b.Num()))return false;
 Bytes feeder;
 if(!feeder.load(TEXT("PilotLinks.bin"))||!network.loadFeeders(feeder.b.GetData(),feeder.b.Num()))return false;
 Bytes crossingData,openings;
 if(!openings.load(TEXT("PilotSurfaces.bin"))||!levels.augment(openings.b.GetData(),openings.b.Num())||
    !crossingData.load(TEXT("PilotCrossings.bin"))||!network.loadFeeders(crossingData.b.GetData(),crossingData.b.Num()))return false;
 if(!readRamps()||!readOverlaps()||!readRaisedBuildings())return false;
 boundaryFirst=int(network.links.size());
 Bytes approachData;
 if(!approachData.load(TEXT("PilotBoundary.bin"))||!network.loadFeeders(approachData.b.GetData(),approachData.b.Num()))return false;
 Bytes accessData;
 if(!accessData.load(TEXT("PilotAccess.bin"))||!network.loadFeeders(accessData.b.GetData(),accessData.b.Num()))return false;
 Bytes tunnelMesh,tunnelLanes;
 if(!tunnelMesh.load(TEXT("PilotBore.bin"))||!levels.augment(tunnelMesh.b.GetData(),tunnelMesh.b.Num(),true)||
    !levels.gradeApproach(network,375713525ULL)||
    !tunnelLanes.load(TEXT("PilotMemorial.bin"))||!network.loadFeeders(tunnelLanes.b.GetData(),tunnelLanes.b.Num()))return false;
 Bytes overpasses;
 if(!overpasses.load(TEXT("PilotDecks.bin"))||!network.loadDecks(overpasses.b.GetData(),overpasses.b.Num()))return false;
 Bytes tubes,passages,grades;
 if(!tubes.load(TEXT("PilotOpenings.bin"))||!levels.augment(tubes.b.GetData(),tubes.b.Num(),true)||
    !passages.load(TEXT("PilotPassages.bin"))||!grades.load(TEXT("PilotGrades.bin"))||
    !network.loadPassages(grades.b.GetData(),grades.b.Num(),passages.b.GetData(),passages.b.Num()))return false;
 Bytes forks;
 if(!forks.load(TEXT("PilotForks.bin"))||!levels.loadForks(network,forks.b.GetData(),forks.b.Num()))return false;
 Bytes layers;
 if(!layers.load(TEXT("PilotLayers.bin"))||!network.loadStacks(layers.b.GetData(),layers.b.Num()))return false;
 levels.bankFit=true;
 Bytes sectionData;
 if(!sectionData.load(TEXT("PilotLanes.bin"))||!network.loadSections(sectionData.b.GetData(),sectionData.b.Num()))return false;
 if(!network.separatedDecks||!SeoulRoads::Terminal::elevate(network))return false;
 Bytes twinLanes,twinBanks,twinRoofs;
 if(!twinRoofs.load(TEXT("PilotVaults.bin"))||
    !levels.augment(twinRoofs.b.GetData(),twinRoofs.b.Num(),true)||
    !twinBanks.load(TEXT("PilotBanks.bin"))||!twinLanes.load(TEXT("PilotShared.bin"))||
    !network.loadPassages(twinBanks.b.GetData(),twinBanks.b.Num(),
                          twinLanes.b.GetData(),twinLanes.b.Num(),true))return false;
 Bytes prefixes,joinTiles;
 if(!prefixes.load(TEXT("PilotJoins.bin"))||!joinTiles.load(TEXT("PilotJoinTiles.bin"))||
    !network.loadJoins(prefixes.b.GetData(),prefixes.b.Num(),joinTiles.b.GetData(),joinTiles.b.Num()))return false;
 network.registerLandings([&](SeoulRoads::XY p){return terrain(pt(p));});
 Bytes turnWidths;
 if(!turnWidths.load(TEXT("PilotPockets.bin"))||!network.loadPockets(turnWidths.b.GetData(),turnWidths.b.Num()))return false;
 Bytes profiles;
 if(!profiles.load(TEXT("PilotCurbs.bin"))||!network.loadProfiles(profiles.b.GetData(),profiles.b.Num()))return false;
 Bytes laneSplits;
 if(!laneSplits.load(TEXT("PilotSplits.bin"))||!network.loadSplits(laneSplits.b.GetData(),laneSplits.b.Num()))return false;
 Bytes bars;
 if(!bars.load(TEXT("PilotBars.bin"))||!network.loadBars(bars.b.GetData(),bars.b.Num()))return false;
 Bytes estimated;
 if(!estimated.load(TEXT("PilotCrossbars.bin"))||!network.loadCrossbars(estimated.b.GetData(),estimated.b.Num()))return false;
 Bytes speeds;
 if(!speeds.load(TEXT("PilotSpeeds.bin"))||!network.loadSpeeds(speeds.b.GetData(),speeds.b.Num()))return false;
 if(!SeoulRoads::Venezia::bind(network))return false;
 levels.prepareLandings([&](SeoulRoads::XY p){return sampledTerrain(P(p.x,p.y));});
 UE_LOG(LogTemp,Display,TEXT("ROAD_LANDINGS %d superseded %d"),int(levels.landings.size()),int(network.hiddenTraces()));
 UE_LOG(LogTemp,Display,TEXT("ROAD_CONNECTIONS %d strips %d lanes %d vertices"),int(levels.strips.size()),int(network.links.size()),int(network.nodes.size()));
 return true;
}
RoadLevels::Hit layerAt(P p,double h,double slack=.42,double tolerance=1.08)const{
 auto layer=levels.find({p.X,p.Y},h-.137,slack,tolerance);
 if(gyoActive&&layer.road&&SeoulGyo::merge(layer.road->way,p.X,p.Y))
  layer.level=terrain(p);
 return layer;
}
static P planar(SeoulRoads::XY p){return P(p.x,p.y);}
void cutGround(const RoadLevels::Tile& part,Tile& tile,Builder& b){
 for(const auto& a:part.faces){
  auto nodeAt=[&](int j){
   return V(a[j],a[j+1],samilGrade(P(a[j],a[j+1]),levels.joinTerrain({a[j],a[j+1]},a[j+2])));
  };
  auto& vertices=b.parts[GroundField].ProcVertexBuffer;
  int firstVertex=vertices.Num();
  const V v0=nodeAt(0),v1=nodeAt(3),v2=nodeAt(6);
  if(gyoActive&&SeoulGyo::region(v0.X,v0.Y,16.)){
   // The stored terrain cut clips around the ramp. A single triangle
   // can have its tip on the upper bank and span three expressway lanes.
   // Follow the same metre spacing as nokCell while preserving that cut.
   const auto lift=[&](int i,int j){
    V v=v0+(v1-v0)*(.1*i)+(v2-v0)*(.1*j);
    v.Z+=SeoulGyo::lift(v.X,v.Y);
    return v;
   };
   for(int i=0;i<10;++i)for(int j=0;j<10-i;++j){
    const V right=lift(i+1,j),bottom=lift(i,j+1);
    b.tri(GroundField,lift(i,j),right,bottom);
    if(i+j<9)b.tri(GroundField,right,lift(i+1,j+1),bottom);
   }
  }else b.tri(GroundField,v0,v1,v2);
  for(int k=firstVertex;k<vertices.Num();k++){
   V w=vertices[k].Position*.01+b.base;
   vertices[k].UV0=(P(w.X,w.Y)-tile.origin+P(12,12))/1024.;
  }
 }
 // Walls only on the outside of the footprint union. Internal split and
 // merge boundaries remain open to vehicles.
 for(auto a:part.sides){
  P p(a[0],a[1]),q(a[2],a[3]);
  if(samilActive&&((p-plazaEdge()-18.*plazaAxis()).Size()<45.||(p-P(234.97,2219.43)).Size()<29.)){
   a[6]=samilGrade(p,a[6]);a[7]=samilGrade(q,a[7]);
  }
  if(gyoActive){
   a[6]+=SeoulGyo::lift(p.X,p.Y);a[7]+=SeoulGyo::lift(q.X,q.Y);
  }
  if(gyoActive&&gyoShoulder((p+q)*.5))continue;
  double len=(q-p).Size(),z=a[4]+.137,h=a[5]+.137;
  double up=FMath::Max(z+.11,double(a[6])+.12),end=FMath::Max(h+.11,double(a[7])+.12);
  double foot=FMath::Min(z-.28,double(a[6])-.28),toe=FMath::Min(h-.28,double(a[7])-.28);
  auto sheet=[&](int m,double za,double zb,double zc,double zd){
   b.face(m,pos(p,za),pos(q,zb),pos(q,zc),pos(p,zd),P(0,0),P(len*.38,FMath::Max(.1,(zd-za)*.27)));
   b.face(m,pos(q,zb),pos(p,za),pos(p,zd),pos(q,zc),P(0,0),P(len*.38,FMath::Max(.1,(zc-zb)*.27)));
  };
  sheet(Cement,foot,toe,end,up);
  // A buried retaining wall already has a lining. Outdoor guard
  // rails and coping would project into its visible surface.
  if(!originalRoutes&&p.X>3780.&&p.X<4080.&&p.Y>350.&&p.Y<395.&&
     !SeoulRoads::Venezia::openings({p.X,p.Y},{q.X,q.Y}).empty())continue;
  // The retaining-wall cap and rails belong at open ramps only.
  auto lined=layerAt((p+q)*.5,(z+h)*.5,1.95,.44);
  if(lined.road&&lined.road->covered())continue;
  if(len>.33&&(up-z>.82||end-h>.82)){
   P axis=(q-p)/len;
   // Caps, railings and joints must follow the terrain slope exactly.
   P normal(-axis.Y,axis.X);
   auto beamAlong=[&](int mat,double za,double zb,double breadth,double depth){
    P l=normal*(breadth*.5);
    V x=pos(p-l,za),y=pos(q-l,zb),v=pos(q+l,zb),w=pos(p+l,za),t(0,0,depth);
    b.face(mat,x+t,y+t,v+t,w+t,P(0,0),P(len,breadth),false,true);
    b.face(mat,x,y,y+t,x+t);b.face(mat,v,w,w+t,v+t);
    b.face(mat,x+t,y+t,y,x);b.face(mat,v+t,w+t,w,v);
   };
   beamAlong(Concrete,up-.11,end-.11,.25,.168);
   if(FMath::Min(up-z,end-h)>.98){
    for(double f:{.47,.85})beamAlong(Metal,up+f,end+f,.074,.067);
    b.box(Metal,p,up,.082,.082,.921);
   }
   double cap=FMath::Min(up-z,end-h);
   for(double f=2.45;f<cap-.33;f+=2.45)beamAlong(Slate,z+f,h+f,.036,.029);
  }
 }
}
void gradedSpan(Builder& b,Tile& t,const RoadLevels::Strip& r,int k,const Bytes& grid){
 using namespace RoadLevels;
 const auto& a=r.samples[k-1];const auto& v=r.samples[k];
 P p=planar(a.p),q=planar(v.p),n=planar(a.n),m=planar(v.n);
 P u=(q-p).GetSafeNormal(),side(-u.Y,u.X);
 double za=a.z+.137,zb=v.z+.137;
 double len=v.s-a.s,midZ=(za+zb)*.5,half=r.half,edge=r.edge;
 bool firstSpan=k==1,lastSpan=k+1==int(r.samples.size());
 auto A=[&](double w,double h){return pos(p+n*w,za+h);};
 auto B=[&](double w,double h){return pos(q+m*w,zb+h);};
 auto sheet=[&](int material,double w1,double h1,double w2,double h2,bool both=false){
  V x=A(w1,h1),y=B(w1,h1),z=B(w2,h2),end=A(w2,h2);
  double band=FMath::Max(.02,FMath::Sqrt((w2-w1)*(w2-w1)+(h2-h1)*(h2-h1)));
  b.face(material,x,y,z,end,P(a.s*.44,0),P(v.s*.44,band*.44));
  if(both)b.face(material,y,x,end,z,P(v.s*.44,0),P(a.s*.44,band*.44));
 };
 auto inset=[&](int material,double x,double y,double z,double depth,double width,double high){
  b.beam(material,p+u*x+side*y,u,za+(zb-za)*x/len+z,depth,width,high);
 };
 // A measured fork stays on grade until the first separate pair of
 // pavement edges. Continue the surface here, with no parapet across it.
 bool apron=r.apron(k);
 t.roads.Add({p,q,r.localLane()?half*(n.Size()+m.Size())*.5:half,a.z,v.z,r.kind==Viaduct&&!apron,false,r.one,r.lanes,r.limit,0.,apron?0:r.kind+1});
 // The last portion of the feeder shares the existing 5-lane
 // pavement. Close its outer shoulder, without laying a raised
 // second ribbon down the middle of the expressway.
 if(gyoActive&&SeoulGyo::merge(r.way,p.X,p.Y)){
  if(underGyo(p).Y>3.7){
   auto apronPoint=[&](P root,P normal,double offset){
    P at=root+normal*offset;
    return pos(at,terrain(at)+.083);
   };
   b.face(Boulevard,apronPoint(p,n,-2.5),apronPoint(q,m,-2.5),apronPoint(q,m,2.49),apronPoint(p,n,2.49),
          P(a.s*.44,0.),P(v.s*.44,2.2));
  }
  return;
 }
 if(namsanActive&&SeoulNamsan::part(r.way)){
  thirdStrip(b,t,r,k);return;
 }
 if(seoripulActive&&SeoulSeoripul::part(r.way)){
  seoriStrip(b,t,r,k);return;
 }
 if(sinwolActive&&SeoulSinwol::underground(r.way)){
  sinwolBore(b,t,r,k);return;
 }
 if(sinwolActive&&SeoulSinwol::approach(r.way)){
  sinwolRamp(b,r,k);return;
 }
 PaintPlan design;design.limit=r.limit;
 double full=r.samples.back().s;
 P run(-.35,full+.35);
 if(seatPins()&&r.way==379747415ULL){
  // Only the exposed Seokgwan approach. End the centre line outside
  // the raised yellow school crossing on the same strip.
  const P pin(8221.816,-3710.765),axis=q-p;
  const double f=FMath::Clamp(((pin-p)|axis)/FMath::Max(.001,axis.SizeSquared()),0.,1.);
  if((p+axis*f-pin).Size()<3.06)run=P(0.,0.);
 }
 // The yellow crossing belongs to the exposed approach to Seokgwan.
 const int beginSpan=b.parts[Boulevard].ProcVertexBuffer.Num();
 // Slight overlap closes sub-pixel cracks at changes in tangent and grade.
 applyLane(b,A(-half,0.)-V(u.X,u.Y,0)*.018,B(-half,0.)+V(u.X,u.Y,0)*.018,
           B(half,0.)+V(u.X,u.Y,0)*.018,A(half,0.)-V(u.X,u.Y,0)*.018,
           a.s,v.s,-half,half,(r.localLane()||apron)?P(0.,0.):run,design,2.*half,r.lanes,r.one||r.localLane(),!r.localLane()&&!apron,r.kind==Viaduct&&!apron);
 if(seatPins()&&r.way==379747415ULL)
  b.upperPaint.Add({151,beginSpan,b.parts[Boulevard].ProcVertexBuffer.Num()});
 if(apron)return;
 for(double sign:{-1.,1.}){
  double lo=half*sign,hi=edge*sign;
  sheet(Road,FMath::Min(lo,hi),-.012,FMath::Max(lo,hi),-.012);
 }
 if(r.way==SeoulRoads::Venezia::LowerWay&&r.kind==Open){
  accessLining(b,p,q,n,m,za,zb,k);
  if(firstSpan||lastSpan)accessEnds(b,r,firstSpan);
 }
 if(r.covered()){
  // Keep the lining in front of the excavated terrain or concrete
  // rail deck. Coplanar triangles flicker even on straight sections.
  const double liningEdge=edge-.054;
  double clearance=r.headroom(),spring=r.kind==Arch?3.21:clearance;
  for(double sign:{-1.,1.}){
   double curb=(half+.052)*sign,wall=liningEdge*sign;
   sheet(Concrete,curb,0.,curb,.189,true);
   sheet(Concrete,FMath::Min(curb,wall),.189,FMath::Max(curb,wall),.189);
   auto lining=[&](int slot,double z,double h,double lip=.0){
    double x=wall-sign*lip;
    sheet(slot,x,z,x,h,true);
   };
   lining(Slate,.12,.57);
   lining(Concrete,.57,spring);
   lining(Metal,.56,.625,.01);
   lining(r.name==3?Slate:Gold,1.16,1.27,.015);
   lining(Metal,1.30,1.335,.012);
   lining(Slate,spring-.125,spring+.04,.02);
   for(double y=.79;y<spring-.15;y+=.28)
    lining(Cement,y,y+.009,.006);
   inset(Metal,.02,wall-.016*sign,.55,.027,.055,spring-.56);
   if(k%3==1)inset(Paint,.24,curb+.055*sign,.187,.38,.091,.036);
   if(k%5==2)inset(Gold,.36,wall-.054*sign,.74,.28,.074,.19);
   if(r.kind==Underpass){
    sheet(Metal,curb,.86,curb,.94,true);
    sheet(Metal,curb,.47,curb,.52,true);
    inset(Metal,.11,curb,.17,.083,.094,.81);
   }
  }
  // Arch soffit and lamp housings follow the same station tangent as the
  // asphalt. The lower plaza underpass and railway deck have flat soffits.
  auto top=[&](double x){
   double ratio=FMath::Clamp(x/liningEdge,-1.,1.);
   return spring+(clearance-spring)*FMath::Sqrt(FMath::Max(0.,1.-ratio*ratio));
  };
  int divisions=r.kind==Arch?18:1;
  for(int j=0;j<divisions;j++){
   double l=liningEdge*cos(PI*j/divisions),h=liningEdge*cos(PI*(j+1)/divisions);
   sheet(Cement,l,top(l),h,top(h),true);
  }
  for(double sign:{-1.,1.}){
   double band=sign*FMath::Min(edge*.56,2.65),z=top(band)-.185;
   sheet(Metal,band+.153,z,band-.153,z,true);
   sheet(Slate,band+.135,z+.035,band+.135,z+.27,true);
   if(k%3==1){
    double f=.5*len;
    inset(Metal,f,band,z-.125,1.55,.37,.16);
    inset(Light,f,band,z-.16,1.31,.261,.057);
    if(sign>0)t.tunnelLamps.Add(pos((p+q)*.5,midZ+z-.23));
   }
  }
  // Facade returns, keystone band and raised eyebrow around the actual hole.
  if(firstSpan||lastSpan){
   bool start=firstSpan;
   P centre=start?p:q,across=start?n:m;
   double level=start?za:zb;
   P out=across.Y==0.&&across.X==0.?u:P(across.Y,-across.X);
   if(start)out=-out;
   auto lip=[&](double x,double h,double f){return pos(centre+across*x+out*f,level+h);};
   auto face=[&](int material,V x,V y,V z,V e){
    b.face(material,x,y,z,e);b.face(material,y,x,e,z);
   };
   for(int j=0;j<20;j++){
    double l=edge*cos(PI*j/20),h=edge*cos(PI*(j+1)/20);
    double cap=clearance+.94;
    double highL=FMath::Max(cap,terrain(centre+across*l)-level+.35);
    double highR=FMath::Max(cap,terrain(centre+across*h)-level+.35);
    face(Concrete,lip(l,top(l),.04),lip(h,top(h),.04),lip(h,highR,.04),lip(l,highL,.04));
    face(Slate,lip(l,top(l),.09),lip(h,top(h),.09),lip(h,top(h)+.32,.09),lip(l,top(l)+.32,.09));
    face(Metal,lip(l,top(l),.091),lip(h,top(h),.091),lip(h,top(h),-.51),lip(l,top(l),-.51));
   }
   b.beam(Slate,centre+out*.19,across,level+clearance+.77,2*edge+.7,.6,.27);
   b.beam(Slate,centre+out*.16,across,level+clearance+.17,2*edge-.16,.29,.48);
   for(double sign:{-1.,1.}){
    if(r.kind==Underpass){
     // The covered section includes walkways. Return their lining into
     // the narrower ramp mouth so the player never sees under the city.
     double left=sign*(half+.27),right=sign*edge;
     auto shutter=[&](int material,double bottom,double high,double delta){
      face(material,lip(left,bottom,delta),lip(right,bottom,delta),lip(right,high,delta),lip(left,high,delta));
     };
     shutter(Concrete,-.32,clearance+.12,-.02);
     shutter(Slate,.12,.57,-.033);
     shutter(Slate,1.16,1.27,-.034);
     for(double h=.79;h<clearance-.15;h+=.28)shutter(Cement,h,h+.009,-.035);
    }
    P post=centre+across*(sign*(edge+.14));
    b.beam(Concrete,post,across,level-.38,.43,.69,clearance+1.27);
    b.beam(Slate,post+out*.38,across,level+.08,.46,.12,1.78);
    for(int j=0;j<4;j++)b.beam(Gold,post+out*.459,across,level+.22+.4*j,.411,.051,.17);
   }
   // Reflective down chevrons above the entrances in the direction of travel.
   for(int j=0;j<r.lanes;j++){
    double l=((j+.5)*2./r.lanes-1.)*half;
    if(r.one?!start:((l>0.)!=start))continue;
    for(double sign:{-1.,1.})
     face(GreenLight,lip(l,clearance+.235,.34),lip(l+sign*.18,clearance+.421,.34),
          lip(l+sign*.18,clearance+.516,.34),lip(l,clearance+.341,.34));
   }
  }
  if(r.kind==Rail){
   sheet(Concrete,-edge,clearance+.75,edge,clearance+.75);
   for(double sign:{-1.,1.})sheet(Cement,edge*sign,.05,edge*sign,clearance+.94,true);
   if(k%2==1)for(double dx:{-.64,.64})b.beam(Metal,(p+q)*.5+u*dx,side,midZ+clearance+.76,edge*2,.096,.147);
  }
 }else if(r.kind==Viaduct){
  sheet(Slate,edge,-1.04,-edge,-1.04,true);
  for(double sign:{-1.,1.}){
   double e=sign*edge;
   sheet(Concrete,e,-1.05,e,.61,true);
   sheet(Concrete,e-sign*.186,.61,e,.61,true);
   sheet(Cement,e-sign*.186,.61,e-sign*.186,0.,true);
   for(double h:{.72,.91,1.096})sheet(Metal,e,h,e,h+.057,true);
   inset(Metal,len*.5,e,.51,.088,.12,.67);
   if(k%5==1)inset(Paint,.23,e-sign*.201,.31,.18,.052,.124);
  }
  double clearance=midZ-terrain((p+q)*.5);
  if(clearance<1.45){
   for(double edgeX:{-edge,edge})sheet(Cement,edgeX,-1.06,edgeX,-2.05,true);
  }
  // The original dry-road pier solver checks building and street buffers
  // in the full-resolution ground raster, then offsets or omits each pier.
  double station=41.*FMath::FloorToDouble((v.s+19.)/41.)-19.;
  if(station>a.s&&station<=v.s){
   double f=(station-a.s)/len;
   P anchor=FMath::Lerp(p,q,f);
   double z=FMath::Lerp(za,zb,f);
   t.joints.Add({anchor,u,half,z+.014});
   FColor saved=b.color;
   b.ink(0x282a31);b.beam(Rubber,anchor,side,z+.002,2.*half,.102,.009);
   for(double sign:{-1.,1.})b.beam(Metal,anchor+u*(sign*.081),side,z,2.*half,.045,.012);
   if(z-terrain(anchor)>4.96)streetSupport(b,t,grid,anchor,side,2.*edge,z-1.04);
   b.color=saved;
  }
  if(k%10==4&&clearance>3.3){
   P mast=(p+q)*.5+side*(edge-.19);
   b.box(Metal,mast,midZ+.6,.112,.112,6.94);
   b.beam(Metal,mast-side*1.19,side,midZ+7.37,2.53,.15,.19);
   b.beam(Light,mast-side*2.24,side,midZ+7.32,1.09,.423,.067);
   t.bulbs.Add(pos(mast-side*2.24,midZ+7.2));
  }
 }
}
void connectionMeshes(const RoadLevels::Tile& part,Tile& t,Builder& b,const Bytes& grid){
 for(const auto& item:part.spans)gradedSpan(b,t,levels.strips[item.first],item.second,grid);
}

bool confined(const RoadLevels::Hit& hit)const{
 if(!hit.road)return false;
 if(hit.road->apron(hit.index))return false;
 if(hit.road->kind!=RoadLevels::Open)return true;
 const auto& s=hit.road->samples[hit.index];
 return FMath::Abs(terrain(planar(s.p))-s.z)>.64;
}
// OSM one-lane ramps and the narrow one-way loop at the other entrance.
// These IDs refer to the same frozen tile inventory as Connections.bin.
bool plazaSideRoad(FIntPoint key,int index)const{
 return !originalRoutes&&((key==FIntPoint(-1,-1)&&(index==419||index==487))||
                          (key==FIntPoint(0,-1)&&(index==307||index==308)));
}
bool roadClear(P p,double radius,double h,bool deck)const{
 if(gyoActive&&gyoBarrier(p,radius,h))return false;
 if((samilActive&&nearScreen(p,radius))||samilObstacle(p,radius,h)||(deck&&samilActive&&elevatedLamp(p,radius,h)))return false;
 double upperZ=0.;
 if(car.walking&&deck&&upperWalk(p,h,0.,upperZ))return upperWalk(p,h,radius,upperZ)&&tiles.Contains(cell(p));
 if(edgeHit(p,radius,h)||railwayHit(p,radius,h)||bridgeSolid(p,radius,h)||forkCushion(p,radius,h))return false;
 if(car.walking&&waterBarrier(p,radius,h))return false;
 if(car.walking&&deck&&waterSupport(p,h,0.,upperZ))
  return waterSupport(p,h,radius+.107,upperZ)&&free(p,radius,true,h);
 if(deck&&isuSupport(p,h,radius,upperZ,false))return free(p,radius,true,h);
 if(namsanActive&&namsanVicinity(p)){
  if(thirdBooth(p,radius))return false;
  const auto local=layerAt(p,h,.6,.91);
  if(local.road&&SeoulNamsan::part(local.road->way)){
   if(SeoulNamsan::lower(local.road->way)&&FMath::Abs(local.lateral)<.228+radius)return false;
   if(!local.inside(radius)&&confined(local))return false;
  }
 }
 if(seoripulActive&&nearSeori(p)){
  const auto local=seoriLayer(p,h);
  if(SeoulSeoripul::eastJunction(local,{p.X,p.Y}))return free(p,radius,false);
  if(local.road)return seoriClear(local,radius)&&tiles.Contains(cell(p));
 }
 auto hit=layerAt(p,h,1.12,.86);
 if(hit.road&&hit.road->apron(hit.index))return free(p,radius,false);
 if(hit.road){
  if(!hit.inside(radius)&&confined(hit)){
   // Adjacent ribbons may cover this point at the same elevation. A
   // bumper must fit on at least one of them, never on a layer above it.
   hit=levels.find({p.X,p.Y},h-.137,1.12,.52,radius);
   if(!hit.road)return false;
  }
  if(hit.road->kind!=RoadLevels::Open||FMath::Abs(terrain(p)-hit.level)>1.45)
   return tiles.Contains(cell(p));
  if(hit.inside(radius))return free(p,radius,true,h);
 }
 if(!deck&&levels.aboveCut({p.X,p.Y},h-.137,radius))return false;
 // The centre of the vehicle may already be on the embankment while
 // its rear axle is still on the bridge. Check this contact against the
 // actual span at matching height before treating a water cell as open.
 if(!deck&&tiles.Contains(cell(p))&&tiles.FindChecked(cell(p)).type(p)==2){
  for(const auto& pair:tiles){
   const auto& tile=pair.Value;
   if(const auto* group=tile.bridgeBins.Find(tile.bin(p)))for(int idx:*group){
    auto& span=tile.roads[idx];if(span.foot||span.w<1.42)continue;
    P tangent=span.b-span.a;
    double at=project(p,span.a,tangent);
    if((span.a+tangent*at-p).Size()>span.w-.45*radius)continue;
    if(FMath::Abs(FMath::Lerp(span.za,span.zb,at)+.137-h)<.58)return free(p,radius,true,h);
   }
  }
 }
 return free(p,radius,deck,h);
}
// A bounded light pool follows the nearest fixtures. Daylight still illuminates
// the portals, but the same fixtures are available at noon and after dark.
TArray<USpotLightComponent*> tunnelLights;
void lightPassages(){
 V at=pos(here(),lastZ);
 TArray<V,TInlineAllocator<32>> lamps;
 if(!aerial)for(auto& item:tiles)for(const V& bulb:item.Value.tunnelLamps){
  double height=bulb.Z-at.Z;
  if(height>-.5&&height<10.&&(bulb-at).SizeSquared()<67.*67.)lamps.Add(bulb);
 }
 lamps.Sort([&](const V& a,const V& b){return (a-at).SizeSquared()<(b-at).SizeSquared();});
 int count=FMath::Min(lamps.Num(),14);
 while(tunnelLights.Num()<count){
  auto* lamp=NewObject<USpotLightComponent>(owner);
  lamp->SetMobility(EComponentMobility::Movable);lamp->SetCastShadows(false);
  lamp->SetIntensityUnits(ELightUnits::Candelas);
  lamp->SetLightColor(FLinearColor(1.,.925,.793));
  lamp->SetInnerConeAngle(39.f);lamp->SetOuterConeAngle(65.f);
  lamp->SetAttenuationRadius(1090.f);lamp->SetIntensity(205.f);
  lamp->RegisterComponent();tunnelLights.Add(lamp);
 }
 for(int i=0;i<tunnelLights.Num();++i){
  tunnelLights[i]->SetVisibility(i<count);
  if(i<count)tunnelLights[i]->SetWorldLocationAndRotation(lamps[i]*100.,FRotator(-90,0,0));
 }
}
static P yonseiGate(){return P(-3533.,1541.6);}
static P palaceReturn(){return P(-27.,-128.5);}
bool westGuide(bool back){
 return guide(back?palaceReturn():yonseiGate(),back?TEXT("Gwanghwamun"):TEXT("Yonsei Main Gate"));
}
bool westStart(bool back,bool sajik=false){
 if(sajik&&!back){
  if(!sajikStart())return false;
 }else{
  P site=back?P(-3510.,1561.0):P(17.1,-71.);
  if(!jump(site,-1)||!stream(site,true))return false;
  car.x=site.X;car.y=site.Y;car.heading=back?-.055:atan2(-1.,-.0272);car.speed=0;
  headView=false;first=false;hide=false;showKeys=false;aerial=false;orbit=tilt=0.;
  bool deck=false;lastZ=terrain(site)+.137;lastZ=surface(site,deck);
  if(!roadClear(site,.95,lastZ,deck))return false;
  locate();readLimit();camera(0);
 }
 if(!westGuide(back))return false;
 UE_LOG(LogTemp,Display,TEXT("WEST_ROUTE %d %.2f %.2f %.2f %.2f %.1f"),int(back),car.x,car.y,marker().X,marker().Y,gps.length());
 return true;
}
