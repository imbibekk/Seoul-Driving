// Crosswalk placement, pedestrian endpoints and yields share the same fitted
// centre. Bind legacy IDs first so a missing survey cannot silently shift a clock.
using CrossingFit=SeoulCrossings::Fit;
bool baselineStripes=false;
bool priorSeatPins=false;
bool seatPins()const{return namsanActive&&!priorSeatPins&&surveyedCrossings();}
static const SeoulSeats::Boundary* otherAsphalt(FIntPoint key,int pin){
 for(const auto& q:SeoulSeats::boundaries)if(q.pin==pin&&key==FIntPoint(q.x,q.y))return &q;
 return nullptr;
}
static const SeoulSeats::Approach* upperMark(FIntPoint key,int pin){
 for(const auto& q:SeoulSeats::approaches)if(q.pin==pin&&key==FIntPoint(q.x,q.y))return &q;
 return nullptr;
}
int adjustedCrossings=0;
TMap<FIntPoint,TArray<const CrossingFit*>> groundMarks;
bool surveyedCrossings()const{
 return !baselineStripes&&!oldPaint&&!priorSurvey&&!originalRoutes&&!noDistricts;
}
static const CrossingFit* crossingFit(int id){
 int lo=0,hi=SeoulCrossings::count;
 while(lo<hi){
  int k=(lo+hi)/2;
  if(SeoulCrossings::rows[k].id<id)lo=k+1;
  else hi=k;
 }
 return lo<SeoulCrossings::count&&SeoulCrossings::rows[lo].id==id?&SeoulCrossings::rows[lo]:nullptr;
}
// Four school crossings in CrossingViews.csv and the June 2026 view
// of Munjeong Elementary in Grounding/Songi.csv. Keep a white crossing
// unless the actual paint on this approach can be seen. A nearby
// school, tactile block, speed hump or another leg is insufficient.
static bool schoolZebra(int id){
 return id==4275||id==5817||id==6557||id==6699||id==7207;
}
static bool yellowCrossing(const TArray<const CrossingFit*>* rows,int pin){
 if(rows)for(auto* r:*rows)if(r->pin==pin)return schoolZebra(r->id);
 return false;
}
bool applyCrossingFit(Stripe& z){
 if(!surveyedCrossings())return true;
 auto* r=crossingFit(z.siteIndex);
 if(!r)return true;
 if(!z.actors||z.registered||z.paired.group>=0||z.signal!=(r->signal==1)||
    (z.p-P(r->oldX,r->oldY)).Size()>.002||(z.u-P(r->oldUx,r->oldUy)).Size()>.0001||
    FMath::Abs(z.half-r->half)>.002||FMath::Abs(z.depth-r->depth)>.002||
    !(r->width>=2.4&&r->width<=8.25&&FMath::Abs(r->ux*r->ux+r->uy*r->uy-1.)<.0001)||
    (z.u|P(r->ux,r->uy))<.9599||FMath::Abs(r->first)>FMath::Abs(z.exits[0])+.002||
    FMath::Abs(r->second)>FMath::Abs(z.exits[1])+.002)return false;
 z.p=P(r->x,r->y);z.u=P(r->ux,r->uy);z.v=P(-r->uy,r->ux);
 z.fittedWay=r->way;
 z.width=r->width;z.exits[0]=r->first;z.exits[1]=r->second;
 groundMarks.FindOrAdd(FIntPoint(r->tx,r->ty)).Add(r);
 ++adjustedCrossings;
 return true;
}
// UV2 controls the white and yellow lane shader. A crosswalk drawn over the
// old shader still shows lines in the gaps between stripes. Cut only the same
// ground-level road fragment, preserving junction and measured paint exclusions.
bool reserveCrossingPaint(FIntPoint key,int road,PaintPlan& design,Tile& tile)const{
 if(seatPins())for(const auto& r:SeoulSeats::surveys)if(road==r.road&&key==FIntPoint(r.x,r.y)){
  if(FMath::Abs(design.total-r.fragment)>.10)return false;
  const double reach=r.width*.5+.46;
  subtractPaint(design,r.station-reach,r.station+reach);
 }
 if(namsanActive&&key==FIntPoint(-12,0)&&road==57){
  if(FMath::Abs(design.total-SeoulReturns::fragment)>.13)return false;
  subtractPaint(design,SeoulReturns::station-4.08,SeoulReturns::station+4.08);
 }
 const auto* entries=groundMarks.Find(key);
 if(!entries)return true;
 for(const auto* e:*entries)if(e->road==road){
  const double s=e->station,reach=e->width*.5+.42;
  if(FMath::Abs(design.total-e->fragment)>.08||s<reach||s>design.total-reach){
   UE_LOG(LogTemp,Error,TEXT("CROSSING_LANE_MISMATCH %d %.2f %.2f %.2f"),e->id,design.total,e->fragment,s);
   return false;
  }
  const double cutBegin=s-reach,cutEnd=s+reach;
  const bool changed=subtractPaint(design,cutBegin,cutEnd);
  for(const P& bounds:design.runs)if(bounds.Y>cutBegin&&bounds.X<cutEnd)return false;
  if(checking)tile.crossingCuts.Add(changed?e->id+1:-(e->id+1));
 }
 return true;
}
bool applyCrossingMarks(FIntPoint key,DistrictTile& layer,int n)const{
 if(namsanActive)for(const auto& row:SeoulReturns::changes)if(key==FIntPoint(row.tx,row.ty)){
  auto* old=layer.marks.Find(row.pin);
  // Two district-only pins were painted procedurally on the nearest
  // ground road. Reserve their slots so they cannot snap to another lane.
  const bool generated=(key==FIntPoint(-9,7)&&row.pin==45)||(key==FIntPoint(-4,-1)&&row.pin==52);
  if(generated&&row.pin<n&&!old&&row.span==0.){
   layer.marks.Add(row.pin,DistrictTile::Mark{P(row.x,row.y),P(1.,0.),0.,0.});
   continue;
  }
  if(row.pin>=n||!old||(old->p-P(row.x,row.y)).Size()>.014||FMath::Abs(old->length-row.prior)>.012){
   UE_LOG(LogTemp,Error,TEXT("ACCESS_PAINT_FAIL key=%d_%d slot=%d len=%.2f"),key.X,key.Y,row.pin,old?old->length:-1.);return false;
  }
  old->length=row.span;
 }
 if(namsanActive&&key==FIntPoint(-12,0)){
  if(n<=59||layer.marks.Contains(59))return false;
  const P u(-SeoulReturns::uy,SeoulReturns::ux);
  const P centre(SeoulReturns::gx,SeoulReturns::gy);
  auto* existing=layer.marks.Find(2);
  if(!existing||(existing->p-centre).Size()>.005||(existing->u-u).Size()>.001||
     FMath::Abs(existing->length-20.2)>.002||FMath::Abs(existing->width-3.12)>.002)return false;
  existing->width=SeoulReturns::width;
  layer.marks.Add(59,DistrictTile::Mark{centre,u,0.,0.});
 }
 const auto* edits=groundMarks.Find(key);
 if(!edits)return true;
 for(const auto* r:*edits){
  if(r->pin<0||r->pin>=n||layer.marks.Contains(r->pin))return false;
  layer.marks.Add(r->pin,DistrictTile::Mark{P(r->x,r->y),P(-r->uy,r->ux),2.*r->half,r->width});
 }
 return true;
}
bool currentPin(const TArray<const CrossingFit*>* edits,int id,P p,int kind)const{
 if(edits)for(const auto* r:*edits)if(r->pin==id)
  return kind==r->signal+1&&(p-P(r->pinX,r->pinY)).Size()<.002;
 return true;
}
// Order 11 crosses Seooreung-ro 13-gil. Move its two actual kerb vertices,
// incoming bend and signal request together. Keep delivery endpoints unchanged.
bool fitShiftCorner(int order,int index,int count,P& point)const{
 if(order!=11||!surveyedCrossings()||index<3||index>5)return true;
 const auto* r=crossingFit(3033);
 if(!r)return true;
 if(count!=19)return false;
 P centre(r->x,r->y),side(-r->uy,r->ux);
 if(index==3){
  if((point-P(-5553.5,-4339.5)).Size()>.01)return false;
  point=(P(-5549.5,-4343.5)+centre+side*3.96)*.5;
 }else{
  const double reach=index==4?3.96:-3.96;
  if((point-P(r->oldX,r->oldY)-P(-r->oldUy,r->oldUx)*reach).Size()>.01)return false;
  point=centre+side*reach;
 }
 return true;
}
bool fitShiftCall(int order,int vertex,P& at)const{
 if(order!=11||!surveyedCrossings())return true;
 const auto* r=crossingFit(3033);
 if(!r)return true;
 if(vertex==11)return (at-P(-5700.43310546875,-4406.10595703125)).Size()<.01;
 if(vertex!=4||(at-P(r->oldX,r->oldY)).Size()>.01)return false;
 at=P(r->x,r->y);
 return true;
}
// Rebuild the actual tiles, including neighbours near a seam. Exercise both
// sides of the walking line and both waiting areas against the runtime masks.
bool crossingFitReview(){
 if(!surveyedCrossings()||adjustedCrossings!=SeoulCrossings::count)return false;
 int accepted=0,flagged=0,bankChecks=0,laneCuts=0,verifiedYellow=0;
 for(const auto& row:SeoulCrossings::rows){
  P p(row.x,row.y),u(row.ux,row.uy),v(-row.uy,row.ux);
  FIntPoint home(row.tx,row.ty);TSet<FIntPoint> need;need.Add(home);
  for(double x : {-34.,34.})for(double y : {-34.,34.}){
   const auto key=cell(p+P(x,y));
   if(available.Contains(key))need.Add(key);
  }
  for(auto it=tiles.CreateIterator();it;++it)if(!need.Contains(it.Key())){
   it.Value().clear();it.RemoveCurrent();
  }
  for(auto key:need)if(!tiles.Contains(key)&&!build(key)){
   UE_LOG(LogTemp,Error,TEXT("CROSSING_GROUND_TILE %d %d %d"),row.id,key.X,key.Y);
   return false;
  }
  int issues=0,painted=0,boundaries=0;
  for(int cut:tiles.FindChecked(home).crossingCuts)if(FMath::Abs(cut)==row.id+1){
   if(cut>0)++laneCuts;
   ++boundaries;
  }
  if(boundaries!=1)issues|=128;
  for(const auto& m:tiles.FindChecked(home).cityMarks)if(m.pin==row.pin){
   if((m.p-p).Size()>.002||(m.u-v).Size()>.0001||FMath::Abs(m.length-row.half*2.)>.002||
      FMath::Abs(m.width-row.width)>.002)issues|=1;
   if(m.yellow!=schoolZebra(row.id))issues|=256;
   if(m.yellow)++verifiedYellow;
   ++painted;
  }
  if(painted!=1)issues|=1;
  const Stripe* z=nullptr;
  if(auto* entries=stripes.Find(cell(p)))for(const auto& stripe:*entries)
   if(stripe.siteIndex==row.id)z=&stripe;
  if(!z||!z->actors||(z->p-p).Size()>.002||(z->u-u).Size()>.0001||
     z->signal!=(row.signal==1)||FMath::Abs(z->width-row.width)>.002||
     FMath::Abs(z->depth-row.depth)>.002||FMath::Abs(z->half-row.half)>.002)return false;
  bool road=false;
  const auto& tile=tiles.FindChecked(home);
  for(int idx=0;idx<tile.roads.Num();++idx){
   const auto& edge=tile.roads[idx];
   if(edge.foot||edge.grade||FMath::Abs(row.half-edge.w)>.08)continue;
   if(edge.bridge){
    const auto* source=tile.landingRoads.Find(idx);
    if(!source||*source!=row.road)continue;
    bool seated=true;
    for(int strip=-1;strip<=1;strip++)for(int sample=-32;sample<=32;sample++){
     const P foot=p+u*(strip*.72)+v*(sample*z->half/32.);
     const double h=stripeSeat(*z,foot);
     const double slab=deckProfile(terrain(foot),edge.a,edge.b,edge.za,edge.zb,
       project(foot,edge.a,edge.b-edge.a),foot);
     if(FMath::Abs(h-slab)>.002||FMath::Abs(h-terrain(foot))>.15)seated=false;
    }
    if(!seated)continue;
    UE_LOG(LogTemp,Display,TEXT("CROSSING_AT_LANDING id=%d mesh=%d samples=195"),row.id,*source);
   }
   P d=edge.b-edge.a;
   if((p-edge.a-d*project(p,edge.a,d)).Size()<.12&&FMath::Abs(d.GetSafeNormal()|u)>.995){road=true;break;}
  }
  if(!road)issues|=2;
  for(int side=0;side<2;side++){
   auto end=p+v*((2*side-1)*z->depth);
   double left=FMath::Min(-.72,z->exits[side]),right=FMath::Max(.72,z->exits[side]);
   int n=FMath::CeilToInt((right-left)*5.);
   for(int k=0;k<=n;k++){
    auto foot=end+u*FMath::Lerp(left,right,double(k)/n);
    if(!clearOfTraffic(foot,.67))issues|=4;
    if(inReservation(foot))issues|=8;
    if(!free(foot,.41))issues|=16;
   }
   const int count=FMath::CeilToInt(z->depth*10.);
   for(int k=0;k<=count;k++){
    P foot=p+u*(side?.72:-.72)+v*((2.*k/count-1.)*z->depth);
    if(!free(foot,.41))issues|=32;
    ++bankChecks;
   }
  }
  if(row.id==3033){
   if(!offers.IsValidIndex(11)||offers[11].calls.Num()!=2||
      (offers[11].calls[1].site-P(-5700.43310546875,-4406.10595703125)).Size()>.01||
      (offers[11].calls[0].site-p).Size()>.001)return false;
   auto& order=offers[11];auto& call=order.calls[0];
   if((order.at(call.start)-p-v*3.96).Size()>.005||
      (order.at(call.end)-p+v*3.96).Size()>.005)return false;
   for(double s=call.start-1.6;s<call.end+4.25;s+=.09)
    if(!free(order.at(s),.35))issues|=64;
  }
  if(issues){
   ++flagged;
   UE_LOG(LogTemp,Display,TEXT("CROSSING_GROUND_HOLD id=%d issues=%d"),row.id,issues);
  }else ++accepted;
 }
 UE_LOG(LogTemp,Display,TEXT("CROSSING_GROUND_EVALUATED accepted=%d held=%d steps=%d shader_cuts=%d"),accepted,flagged,bankChecks,laneCuts);
 UE_LOG(LogTemp,Display,TEXT("SCHOOL_CROSSINGS yellow=%d"),verifiedYellow);
 return accepted==SeoulCrossings::count&&verifiedYellow==5;
}
// Identical geometry, time, lighting and camera for the two review passes.
// Only the crosswalk override changes. This mode never runs in normal play.
int32 crossingFrame=-1,reviewTicks=0;
const CrossingFit* frameRow=nullptr;
bool startCrossingView(int index,bool capture){
 const auto* row=crossingFit(index);
 if(!row)return false;
 const P p(row->x,row->y),u(row->ux,row->uy);
 if(!jump(p-u*17.,-1))return false;
 if(capture){
  frameRow=row;
  hide=true;
  pulseHour(3056);
  resetPeople();resetZebras();
  details(p);showKerb(p);cycleStands(p,true);
  for(auto& actor:traffic)actor.retire();
 }else{
  const P to=p-here();
  // Keep the lawful direction selected by jump on one-way streets.
  flash(FString::Printf(TEXT("Crossing %d    %.0f m"),row->id,to.Size()),3.);
 }
 return true;
}
void crossingCapture(){
 if(!frameRow){FPlatformMisc::RequestExit(false);return;}
 const auto& row=*frameRow;
 P centre=(P(row.x,row.y)+P(row.oldX,row.oldY))*.5;
 P along(row.ux,row.uy),across(-row.uy,row.ux);
 const bool street=FParse::Param(FCommandLine::Get(),TEXT("EyeLevel"));
 const double range=FMath::Max(16.,row.half*2.6);
 const double height=terrain(centre);
 P station=centre-along*(street?16.:range*.61)+across*(street?1.1:range*.11);
 V eye=pos(station,height+(street?3.8:range*.91));
 V look=pos(centre,height+(street?1.:.08));
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(look-eye).Rotation());
 owner->Eye->SetFieldOfView(street?69.f:71.f);
 // Wait for the material and exposure to settle without varying the simulation clock.
 if(++reviewTicks==54){
  FString name=FString::Printf(TEXT("Site-%d-%s.png"),row.id,baselineStripes?TEXT("old"):TEXT("fit"));
  UE_LOG(LogTemp,Display,TEXT("CROSSING_CAMERA id=%d eye=%.3f,%.3f,%.3f look=%.3f,%.3f,%.3f output=%s"),
    row.id,eye.X,eye.Y,eye.Z,look.X,look.Y,look.Z,*(review/name));
  FScreenshotRequest::RequestScreenshot(review/name,false,false);
 }else if(reviewTicks>56&&!FScreenshotRequest::IsScreenshotRequested())FPlatformMisc::RequestExit(false);
}



