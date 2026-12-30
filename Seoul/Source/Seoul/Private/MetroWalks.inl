// Source-linked surface routes. The legacy bilateral-offset candidates are never spawned.
// Loaded actors retain a path ID across tile unloads. Palace routes use local lines.
struct WalkKnot{P p;double s;float clearance=.88f;};
struct WalkLine{int begin,end;double metres;bool circular;int source=0;int64 link=0;};
struct WalkSeed{int id;double s;P p;};
TArray<WalkLine> walks;
TArray<WalkKnot> knots;
TMap<FIntPoint,TArray<WalkSeed>> walkBins;
static FIntPoint crowdBin(P p){return FIntPoint(FMath::FloorToInt(p.X/80.),FMath::FloorToInt(p.Y/80.));}
P walkAt(int id,double s,double* allowance=nullptr)const{
 const auto& route=walks[id];int lo=route.begin,hi=route.end;
 if(route.circular){s=std::fmod(s,route.metres);if(s<0.)s+=route.metres;}
 if(s<=0.){if(allowance)*allowance=knots[lo].clearance;return knots[lo].p;}
 if(s>=route.metres){if(allowance)*allowance=knots[hi].clearance;return knots[hi].p;}
 while(lo+1<hi){
  int m=(lo+hi)/2;
  if(knots[m].s>s)hi=m;else lo=m;
 }
 if(allowance)*allowance=FMath::Min(knots[lo].clearance,knots[hi].clearance);
 return FMath::Lerp(knots[lo].p,knots[hi].p,(s-knots[lo].s)/(knots[hi].s-knots[lo].s));
}
bool readWalks(){
 Bytes file;if(!file.load(TEXT("Footways/Routes.bin"))||file.i()!=0x46575032)return false;
 int count=file.i();if(count<1||count>300000)return false;
 walks.Reserve(count);knots.Reserve(file.b.Num()/12);
 for(int i=0;i<count;i++){
  int n=file.i(),start=knots.Num();if(n< -20000||n>20000||FMath::Abs(n)<2)return false;
  int source=file.i();int64 link=file.get<int64>();
  if(source<1||source>5||link<=0||file.n>file.b.Num()-12*FMath::Abs(n))return false;
  double length=0;
  for(int j=0;j<FMath::Abs(n);j++){
   P p=file.point();if(p.ContainsNaN()||p.GetAbsMax()>50000.)return false;
   if(j){double walkStep=(p-knots.Last().p).Size();if(walkStep<.05||walkStep>1100.)return false;length+=walkStep;}
   float clearance=file.f();
   if(!FMath::IsFinite(clearance)||clearance<0||clearance>.881f)return false;
   knots.Add({p,length,clearance});
  }
  if(length<7.||(n<0&&knots[start].p!=knots.Last().p))return false;
  walks.Add({start,knots.Num()-1,length,n<0,source,link});
  int samples=FMath::Max(1,int(length/8.2));
  for(int j=0;j<samples;j++){
   double s=(j+.47)*length/samples;P p=walkAt(i,s);
   walkBins.FindOrAdd(crowdBin(p)).Add({i,s,p});
  }
 }
 if(checking)UE_LOG(LogTemp,Display,TEXT("CROWD_NET %d %d"),walks.Num(),knots.Num());
 return file.n==file.b.Num();
}
P trackAt(const Local& w,double s)const{return w.pathId>=0?walkAt(w.pathId,s):w.a+w.axis*s;}
P facingAt(const Local& w,double s)const{
 return (trackAt(w,s+.39)-trackAt(w,s-.39)).GetSafeNormal()*w.sign;
}
void placeWalker(Local& w,int id,P a,P b,double along,double sign){
 w.step={};w.glance={};w.nextGlance=0.;
 w.pathId=id;w.a=a;w.axis=(b-a).GetSafeNormal();w.sign=sign;w.s=along;
 w.length=id>=0?walks[id].metres:(b-a).Size();
 w.walkFirst=0.;w.walkLast=w.length;
 // Leave a waiting area at the kerb where a measured walkway ends against
 // a carriageway. A walker who turns back here does not have a crosswalk
 // reservation. Keep the original line, arc length and source reference.
 if(id>=0&&!walks[id].circular){
  auto setback=[&](double entry,double sense){
   P at=trackAt(w,entry);
   if(!tiles.Contains(cell(at))||clearOfTraffic(at,1.18))return 0.;
   for(double s=.92;s<2.4;s+=.29)if(clearOfTraffic(trackAt(w,entry+s*sense),1.32))return s;
   return 2.4;
  };
  // The file reader requires >=7 m. Keep a positive interval even for
  // a shorter test path. Spawn inside it before the first visible frame.
  double cap=FMath::Max(0.,.5*(w.length-.6));
  w.walkFirst=FMath::Min(cap,setback(0.,1.));
  w.walkLast=w.length-FMath::Min(cap,setback(w.length,-1.));
  along=FMath::Clamp(along,w.walkFirst,w.walkLast);w.s=along;
 }
 w.p=trackAt(w,along);w.u=facingAt(w,along);
 w.sidestep=P::ZeroVector;w.pause=0;w.stuck=0;w.blend=1.;w.velocity=w.pace;
 w.yaw=atan2(w.u.Y,w.u.X);w.live=true;w.delay=0;w.visible(true);
}
// The shallow tunnels have no independent contour in the terrain raster.
// Only a bound path, or the recorded elevated parking site, can put the
// player on the upper surface. Normal driving under it still uses layerAt.
double upperPath(P p,double raw,bool vehicle=false)const{
 if(upperParking(p))return kerbLevel(p);
 const Tile* tile=tiles.Find(cell(p));
 if(!tile)return raw;
 const auto* ids=vehicle?tile->vehicleBins.Find(tile->bin(p)):tile->pathBins.Find(tile->bin(p));
 if(!ids)return raw;
 double level=raw;
 for(int index:*ids){
  const auto& segment=tile->roads[index];
  if(!segment.crest)continue;
  P d=segment.b-segment.a;
  if((p-segment.a-d*project(p,segment.a,d)).SizeSquared()>FMath::Square(segment.w+.08))continue;
  level=FMath::Max(level,levels.roofAt(segment.crest,{p.X,p.Y},raw).level);
 }
 return level;
}
bool clearOfTraffic(P p,double radius=.28,double lastFoot=-1.e6)const{
 // An open cutting removes the previous ground, but a covered road
 // leaves the walking surface above it. This also protects the portals.
 if(!levels.bins.empty()){
  // A tag for a covered road can begin before the bore has descended.
  // Compare the actual road plane to the pavement at the portal. A path
  // over the roof remains usable once the two surfaces are separated.
  double raw=terrain(p),walkZ=upperPath(p,raw);
  if(lastFoot> -1.e5&&walkZ>raw+.001&&!RoadLevels::Map::linkedUpper(lastFoot,walkZ+.108))return false;
  auto grade=levels.find({p.X,p.Y},walkZ,radius+.12,2.85);
  if(grade.road&&grade.distance<=grade.half+radius)return false;
  if(levels.aboveCut({p.X,p.Y},walkZ,radius))return false;
 }
 // Check the actual playable footprint, including neighbouring tile seams.
 for(const auto& entry:tiles){
  auto& t=entry.Value;
  if((p-t.origin-P(500.,500.)).GetAbsMax()>534.)continue;
  // Some mapped bridges start with a long approach at pavement height.
  // An osm bridge tag alone does not put a car above the footpath.
  if(const auto* bridgesAt=t.bridgeBins.Find(t.bin(p)))for(int id:*bridgesAt){
   const auto& segment=t.roads[id];if(segment.foot)continue;
   P d=segment.b-segment.a;double portion=project(p,segment.a,d);
   if((p-segment.a-d*portion).SizeSquared()<FMath::Square(segment.w+radius)){
     double ground=terrain(p);
     if(deckProfile(ground,segment.a,segment.b,segment.za,segment.zb,portion,p)-ground<2.85)return false;
    }
  }
  if(const auto* group=t.vehicleBins.Find(t.bin(p)))for(int id:*group){
   const auto& s=t.roads[id];
   P d=s.b-s.a;
   if((p-s.a-d*project(p,s.a,d)).SizeSquared()<FMath::Square(s.w+radius))return false;
  }
 }
 return true;
}
bool inReservation(P p)const{
 const Tile* t=tiles.Find(cell(p));if(!t||t->noWaiting.IsEmpty())return false;
 int x=FMath::FloorToInt(p.X-t->origin.X)+12,y=FMath::FloorToInt(p.Y-t->origin.Y)+12;
 int bit=y*1024+x;
 return t->noWaiting.IsValidIndex(bit/8)&&(t->noWaiting[bit/8]&(1u<<(bit%8)));
}
bool walkSpace(P p,double lastFoot=-1.e6)const{return !inReservation(p)&&clearOfTraffic(p,.28,lastFoot)&&!hitsDock(p,.31)&&!approachBlocked(p,.31)&&free(p,.31);}
void stepWalker(Local& w,double dt2,double range){
 // Look ahead around the bend. Pass on the right, and give way when following.
 const P centre=trackAt(w,w.s),side(-w.u.Y,w.u.X);
 bool wait=range<(car.walking&&!riding?.56:6.)&&((here()-w.p)|w.u)>0.;
 for(const auto& motor:traffic)if(motor.live&&(w.p-motor.point).SizeSquared()<5.5&&
   FMath::Abs(motor.z-terrain(w.p))<2.65&&(motor.speed>.12||((motor.point-w.p)|w.u)>.04)){wait=true;break;}
 if(nearCommuter(w.p+w.u*.64,.69))wait=true;
 double shift=0,scale=1.;
 for(const auto& q:walkers)if(q.live&& &q!=&w){
  P d=q.p-w.p;double dist=d.SizeSquared();if(dist>30.)continue;
  double along=d|w.u,lateral=d|side;
  if((w.u|q.u)<-.38&&along> -1.16&&FMath::Abs((q.p-centre)|side)<1.34){
   double gap=sharingRain?.71:.511;
   shift=FMath::Max(shift,gap*(1.-FMath::SmoothStep(1.28,5.26,sqrt(dist))));
  }else if(along>0.&&along<2.7&&FMath::Abs(lateral)<.78){
   if((q.u|w.u)>.38)scale=FMath::Min(scale,FMath::SmoothStep(.94,2.34,along));
   else if(w.outfit>q.outfit)scale=FMath::Min(scale,FMath::SmoothStep(.97,2.02,along));
  }
 }
 if(car.walking&&!riding&&range<24.){
  P to=centre-here();double lateral=to|side;
  double amount=FMath::Clamp(.93-FMath::Abs(lateral),0.,.88)*(1.-FMath::SmoothStep(1.18,4.75,to.Size()));
  if(amount>shift)shift=amount*(FMath::Abs(lateral)>.07?FMath::Sign(lateral):1.);
 }
 if(wait)w.pause=FMath::Max(w.pause,.24);
 w.pause-=dt2;
 double remaining=w.sign>0?w.walkLast-w.s:w.s-w.walkFirst;
 bool ring=w.pathId>=0&&walks[w.pathId].circular;
 if(!ring)scale=FMath::Min(scale,.16+.84*FMath::SmoothStep(0.,.84,remaining));
 if(w.pathId>=0){
  w.nextGlance-=dt2;
  if(w.nextGlance<=0.){
   const double nextS=w.s+w.sign*FMath::Min(1.86,ring?1.86:remaining);
   const P sight=trackAt(w,nextS);
   const P heading=facingAt(w,nextS);
   const double angle=atan2(cross(w.u,heading),w.u|heading);
   const auto weather=pavement(false);
   w.step.sense(pavementLevel(sight)-pavementLevel(centre),(sight-centre).Size(),angle,weather.wet,weather.snow);
   w.nextGlance=.24+.021*(w.outfit%6);
  }
  const double walkWeight=w.pause>0.?0.:w.blend;
  w.glance.advance(dt2,w.step.turn*.49*walkWeight,w.step.grade*.51-.027,w.step.bank*walkWeight);
  scale*=w.step.factor;
 }
 double desired=w.pause>0?0.:scale*w.pace;
 w.velocity+=FMath::Clamp(desired-w.velocity,-dt2*4.6,dt2*2.4);
 double s=w.s+w.sign*(w.pause>0.?0.:w.velocity*dt2);
 if(ring){if(s<0)s+=w.length;if(s>=w.length)s-=w.length;}else s=FMath::Clamp(s,w.walkFirst,w.walkLast);
 double allowance=.88;
 P next=w.pathId<0?trackAt(w,s):walkAt(w.pathId,s,&allowance);
 P displacement=side*shift-w.sidestep;
 P offset=w.sidestep+displacement*FMath::Min(1.-exp(-dt2*6.6),dt2*.94/FMath::Max(.0001,displacement.Size()));
 // The precomputed radius accounts for road edges on either side of a bend,
 // safety-zone outlines, buildings, parked cars, trees and access barriers.
 if(offset.SizeSquared()>allowance*allowance)offset=offset.GetSafeNormal()*allowance;
 const double lastFoot=w.pathId<0?terrain(w.p)+.111:pavementLevel(w.p);
 if(offset.SizeSquared()>.001&&!walkSpace(next+offset,lastFoot)){
  offset=w.sidestep*exp(-dt2*6.);
  if(offset.SizeSquared()>allowance*allowance)offset=offset.GetSafeNormal()*allowance;
 }
 P proposed=next+offset;
 // Keep the last half-step into a turnaround free. If two people turn
 // shoulder to shoulder, forcing both to swap sides can pin them together.
 // Preserve their original lateral positions while walking out of the pinch.
 auto roomForStep=[&](P point){
  if(!walkSpace(point,lastFoot))return false;
  for(const auto& q:walkers)if(q.live&& &q!=&w&&(q.p-point).SizeSquared()<.68*.68&&
       (q.p-point).SizeSquared()<(q.p-w.p).SizeSquared())return false;
  for(auto& q:awaiting)if(q.live&&(q.p-point).SizeSquared()<.47&&
       (q.p-point).SizeSquared()<(q.p-w.p).SizeSquared())return false;
  if(car.walking&&(here()-point).SizeSquared()<.59*.59&&(here()-point).SizeSquared()<range)return false;
  return true;
 };
 bool blocked=!roomForStep(proposed);
 if(blocked&&w.pathId>=0&&s!=w.s){
  // Only propose motion along this verified path. Never step out into
  // traffic, even when the oncoming walker is also about to reverse.
  for(double change:{0.,.19,-.19,.51,-.51}){
   P follow=w.sidestep+side*(change*dt2);
   if(follow.SizeSquared()>allowance*allowance)continue;
   if(roomForStep(next+follow)){offset=follow;proposed=next+offset;blocked=false;break;}
  }
 }
 P travel=P::ZeroVector;
 if(!blocked){
  travel=proposed-w.p;w.s=s;w.p=proposed;w.sidestep=offset;w.u=facingAt(w,s);
  w.phase+=travel.Size()/people.clips[people.people[w.outfit].cycle].stride;
 }else w.velocity=0.;
 if((blocked||wait||scale<.01)&&w.pause<.28)w.stuck+=dt2;else w.stuck=0;
 if((!ring&&(w.sign>0?w.s>=w.walkLast:w.s<=w.walkFirst))||w.stuck>2.35+.27*(w.outfit%5)){
  w.sign=-w.sign;w.u=-w.u;w.pause=.78;w.velocity=0;w.stuck=0;
 }
 double weight=dt2>0?FMath::Min(1.,travel.Size()/(w.pace*dt2)):1.;
 w.blend+=(weight-w.blend)*(1.-exp(-dt2*13.));
 P heading=w.u;
 if(travel.SizeSquared()>.00001&&(travel|w.u)>0.)heading+=travel.GetSafeNormal()*.5;
 w.yaw+=FMath::Clamp(std::remainder(atan2(heading.Y,heading.X)-w.yaw,2.*PI),-dt2*4.63,dt2*4.63);
}
// GroundField uses triangles ABC and ACD with the diagonal from NW to SE.
// Interpolate the rendered surface, including shoreline corrections.
double pavementLevel(P p)const{
 auto* t=tiles.Find(cell(p));if(!t)return terrain(p);
 double deckHeight=0.;
 if(waterSupport(p,-1.e6,0.,deckHeight))return deckHeight;
 P uv=(p-t->origin)*.1;
 int x=FMath::Clamp(int(uv.X),0,99),y=FMath::Clamp(int(uv.Y),0,99);
 double fx=uv.X-x,fy=uv.Y-y;
 auto h=[&](int i,int j){
  return riverFloor(t->origin+P((x+i)*10.,(y+j)*10.),t->grid[x+i+101*(y+j)]);
 };
 double level=h(0,0)*(1.-FMath::Max(fx,fy))+h(1,1)*FMath::Min(fx,fy)+FMath::Abs(fx-fy)*(fx>=fy?h(1,0):h(0,1));
 // The ground triangles sit below raised OSM footways and timber boards.
 double lift=raised(p);
 if(lift>0.)return terrain(p)+lift+.137;
 if(const auto* bucket=t->pathBins.Find(t->bin(p)))for(int index:*bucket){
  const auto& foot=t->roads[index];
  P delta=foot.b-foot.a;
  P off=p-foot.a-delta*project(p,foot.a,delta);
  if(off.SizeSquared()<=foot.w*foot.w){
   double raw=terrain(p);
   double floor=foot.crest?levels.roofAt(foot.crest,{p.X,p.Y},raw).level:raw;
   level=FMath::Max(level,floor+foot.walkHeight);
  }
 }
 if(upperParking(p))level=FMath::Max(level,kerbLevel(p)+.10);
 return timberHeight(p,level);
}
