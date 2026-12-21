// Preserve the four path shapes, all through-service connections and all
// signal IDs. Remap distances before the normal stop-bar and grade fit.
int centralLegs=0;
bool joinJongno(Leg& leg,int index){
 const SeoulJongno::Service* found=nullptr;
 if(leg.from!=100000387&&leg.to!=100000387&&leg.from!=100000385&&leg.to!=100000385)return true;
 for(const auto& entry:SeoulJongno::services)if(index==entry.index)found=&entry;
 if(!found||leg.route!=found->route||leg.line!=found->number||leg.seq!=found->sequence)return false;
 const auto& spec=SeoulJongno::profiles[found->profile];
 if(int(leg.path.track.size())!=spec.n||int(leg.path.stops.size())!=spec.lights||
    FMath::Abs(leg.b-spec.oldB)>.01||FMath::Abs(leg.a-spec.oldA)>.01)return false;
 Route changed;
 changed.track.reserve(leg.path.track.size());
 for(int i=0;i<spec.n;i++){
  const auto& sample=leg.path.track[i];auto point=sample.p;
  if(i>=spec.first&&i<=spec.last){
   const auto& pin=SeoulJongno::pathPoints[spec.index+i-spec.first];
   if((sample.p-SeoulRoads::XY{pin.x,pin.y}).length()>.002)return false;
   point.y=pin.to;
  }
  changed.add(point,sample.z,sample.id);
 }
 changed.stops=leg.path.stops;
 for(int i=0;i<spec.lights;i++){
  auto& mark=changed.stops[i];
  const auto& lightSpec=SeoulJongno::controls[spec.light+i];
  if(FMath::Abs(mark.s-lightSpec.before)>.002||mark.group!=lightSpec.group||mark.phase!=lightSpec.phase)return false;
  mark.s=lightSpec.after;
 }
 leg.path=MoveTemp(changed);leg.a=spec.a;leg.b=spec.b;
 centralLegs++;
 return true;
}
bool reviewJongno(){
 if(!samilActive||centralLegs!=40||!lines.IsValidIndex(194)||lines[194].line!=109||
    lines[194].from!=100000330||lines[194].to!=100000023)return false;
 int busProbes=0,busConflictCount=0,obstructingPads=0,streetObstacles=0,throughCount=0,landings=0;
 int example[4]={19,20,21,81};
 for(const auto& entry:SeoulJongno::services){
  const auto& testLeg=lines[entry.index];
  const auto& spec=SeoulJongno::profiles[entry.profile];
  if(!testLeg.passenger()||testLeg.path.stops.size()!=size_t(spec.lights)||FMath::Abs(testLeg.b-spec.b)>.002)return false;
  if(testLeg.next>=0&&(testLeg.to==100000385||testLeg.to==100000387)){
   const auto& nextLeg=lines[testLeg.next];
   if((testLeg.at(testLeg.b)-nextLeg.at(nextLeg.a)).Size()>.04||(testLeg.axis(testLeg.b)|nextLeg.axis(nextLeg.a))<.999)return false;
   throughCount++;
  }
  if(entry.profile==1){
   if(testLeg.path.stops[0].group!=975)return false;
   for(double along:{testLeg.a,testLeg.b}){
    P p=testLeg.landing(along);if(!pilotStream(p))return false;
    bool aboard=false;
    for(const auto& site:localStops)if(site.island&&stopStats[site.code].node==(along==testLeg.a?100000387:100000385)&&
        withinRefuge(p,site,-.25))aboard=true;
    if(!aboard){UE_LOG(LogTemp,Display,TEXT("JONGNO_DOOR %.2f,%.2f"),p.X,p.Y);return false;}
    landings++;
   }
  }
  for(double at=testLeg.a;at<testLeg.b;at+=.4){
   const P p=testLeg.at(at),u=testLeg.axis(at);
   const auto& reference=lines[example[entry.profile]];
   if((p-reference.at(at)).Size()>.002||(u|reference.axis(at))<.99999)return false;
   if(entry.index!=example[entry.profile]||p.X<43.||p.X>490.||p.Y<395.||p.Y>442.)continue;
   if(!pilotStream(p))return false;
   if(FMath::Abs(p.X-177.)<.2)UE_LOG(LogTemp,Display,TEXT("JONGNO_AXIS %.2f %.2f"),p.X,p.Y);
   bool island=false;
   for(const auto& site:localStops)if(site.island){
    const SeoulFlow::Body platform{xy(site.centre+site.normal*.58),xy(site.axis),site.along,site.across};
    const SeoulFlow::Body coachBody{xy(p),xy(u),5.38,1.33};
    if(platform.gap(coachBody)<.09)island=true;
   }
   bool obstruction=false;
   for(double along:{-4.21,-2.1,0.,2.1,4.21}){
    const P v=p+u*along;
    if(!within(v)||!roadClear(v,1.26,terrain(v)+.137,false)||hitsDock(v,1.26))obstruction=true;
   }
   if(island||obstruction){
    if((busConflictCount%12)==0)UE_LOG(LogTemp,Display,TEXT("JONGNO_CONFLICT at=%.2f p=%.2f,%.2f pad=%d street=%d"),at,p.X,p.Y,island,obstruction);
    busConflictCount++;obstructingPads+=int(island);streetObstacles+=int(obstruction);
   }
   busProbes++;
  }
 }
 UE_LOG(LogTemp,Display,TEXT("JONGNO_BUS legs=%d poses=%d conflicts=%d pads=%d fixed=%d joins=%d doors=%d"),centralLegs,busProbes,busConflictCount,obstructingPads,streetObstacles,throughCount,landings);
 return busProbes>1190&&busConflictCount==0&&landings==28&&throughCount==26;
}
// A legacy OSM busway was as wide as the three adjacent general lanes.
// Cover just the duplicate lane paint on the measured median corridor.
// No through connection, crossing or pedestrian surface is created here.
void markJongno(Tile& tile,Builder& paintBuilder){
 const FColor beforeColor=paintBuilder.color;
 const auto* crossingsHere=stripes.Find(FIntPoint(0,0));
 for(int k=1;k<int(UE_ARRAY_COUNT(SeoulJongno::bands));k++){
  const auto& a=SeoulJongno::bands[k-1];const auto& b=SeoulJongno::bands[k];
  if(b.x-a.x>2.01)continue; // unsurveyed opening
  const P start(a.x,a.axis),end(b.x,b.axis),midpoint=(start+end)*.5;
  reserveMedian(tile,start,end);
  bool cut=false;
  if(crossingsHere)for(const auto& crossingRun:*crossingsHere){
   const P rel=midpoint-crossingRun.p;
   if(FMath::Abs(rel|crossingRun.u)<crossingRun.half+2.85&&FMath::Abs(rel|crossingRun.v)<.5*crossingRun.width+1.25){
    cut=true;break;
   }
  }
  if(cut)continue;
  auto corner=[&](double x,double y,double dz){
   const P at(x,y);return pos(at,terrain(at)+dz);
  };
  auto band=[&](int materialSlot,double ay,double by,double low,double high,double dz){
   auto& vertices=paintBuilder.parts[materialSlot].ProcVertexBuffer;
   int from=vertices.Num();
   paintBuilder.face(materialSlot,corner(a.x,ay+low,dz),corner(b.x,by+low,dz),
       corner(b.x,by+high,dz),corner(a.x,ay+high,dz),P(a.x,low),P(b.x,high),false,true);
   for(int v=from;v<vertices.Num();++v){
    if(materialSlot==Boulevard){
     // Unmarked inner bitumen using the same world-space asphalt shader.
     vertices[v].UV1=P(8.,1.);vertices[v].UV2=P(0.,0.);vertices[v].UV3=P(0.,0.);
     vertices[v].Color=FColor(0,255,255);
    }else{
     vertices[v].UV0=P(0.,0.);vertices[v].UV1=P(0.,0.);
    }
   }
  };
  band(Boulevard,a.axis,b.axis,-1.69,1.73,.136);
  // The blue separator is an offset estimate. Keep the two B2 median
  // marks at their surveyed coordinates and leave the platform unpainted.
  if(!(midpoint.X>63.&&midpoint.X<94.)&&!(midpoint.X>392.&&midpoint.X<425.)){
   paintBuilder.ink(0x137fe3);band(FieldPaint,a.axis,b.axis,-1.654,-1.516,.15);
  }
  paintBuilder.ink(0xf4ba37);
  band(FieldPaint,a.north,b.north,-.075,.075,.15);
  band(FieldPaint,a.south,b.south,-.075,.075,.15);
 }
 paintBuilder.color=beforeColor;
}

