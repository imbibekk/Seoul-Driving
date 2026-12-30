// The same right-of-way calculation runs in play, with the local agent, and
// when exercising a route without drawing. The order is fixed across frames.
static constexpr int driverSlot=36,coachSlot=37;
SeoulFlow::Intent intents[38];
SeoulFlow::Hold grants[38];
double reservationIn=0.,coachWaiting=0.,driverWaiting=0.;
static SeoulFlow::Body footprint(const Motor& m){
 return {xy(m.point),xy(m.heading)};
}
SeoulFlow::Body personalSpace(P p,P u)const{
 const auto& shape=CityFleet::chassis[personal.model];
 return {xy(p),xy(u),shape.length,shape.width};
}
// At a blocked merge the car with a safe gap behind it can give the other
// space. Do not move actors out of the world or disable their collision.
bool roomBehind(const Motor& m,double distance)const{
 if(distance>m.along)return false;
 auto at=m.path.at(m.along-distance);
 P p=pt(at.p),axis=pt(m.path.heading(m.along-distance));
 if((axis|m.heading)<.78||!motorLaneFree(at,axis)||hitsPerson(p,m.point,axis,at.z))return false;
 if(openForSpawn(m.point)&&!openForSpawn(p))return false;
 auto occupied=footprint(m);
 SeoulFlow::Body next{at.p,xy(axis)};
 auto pinched=[&](const SeoulFlow::Body& obstacle){
  if((obstacle.p-next.p).size2()>13.*13.)return false;
  double separation=next.gap(obstacle);
  // At a pinch allow the cars to move apart along parallel curves.
  // Retain a positive clearance and never cross an occupied rectangle.
  double before=occupied.gap(obstacle);
  return separation<.3&&separation<before+.001&&
         !(separation>=.085&&separation>=before-.008)&&
         !(before>=.045&&before<.085&&separation>=before-1.e-7);
 };
 for(const auto& other:traffic)if(other.live&& &other!=&m&&SeoulFlow::sameSurface(m.z,other.z)&&pinched(footprint(other)))return false;
 if(!riding&&!withBus&&SeoulFlow::sameSurface(m.z,lastZ-.137)){
  if(car.walking){if((p-here()).Size()<3.45||(p-parked).Size()<5.2)return false;}
  else if(pinched(personalSpace(here(),P(cos(car.heading),sin(car.heading)))))return false;
 }
 return !(service>=0&&FMath::Abs(m.z-busZ)<2.7&&pinched({xy(busP),xy(busU),5.38,1.33}));
}
double courtesyGap(const Motor& m,const SeoulFlow::Intent& other)const{
 if(SeoulFlow::canPass(footprint(m),other,.2))return 0.;
 if(m.easeBack>0.||m.stationary<3.8||signalClock-m.lastYield<12.||m.speed>.15)return 0.;
 // Back out only on the occupied approach, never around a blind corner.
 // A full car length can be required opposite a coach at a narrow junction.
 for(int k=1;k<=36;k++){
  double back=.2*k;
  if(!roomBehind(m,back))break;
  if(k<3)continue;
  SeoulFlow::Body slot{m.path.at(m.along-back).p,m.path.heading(m.along-back)};
  if(SeoulFlow::canPass(slot,other,.20))return back;
 }
 return 0.;
}
// When two adjacent lanes converge a queued car behind the yielding one
// can prevent even a short retreat. Ask only a stationary follower with
// verified room to open the gap. Every substep still checks swept clearance.
bool openQueue(int leadId,int depth,double requested=4.6,int head=3){
 if(depth<0||leadId<0||leadId>=driverSlot||leadId>=traffic.Num())return false;
 auto& lead=traffic[leadId];
 if(!lead.live||lead.easeBack>0.||lead.stationary<14.||lead.speed>.06||
    (depth<head&&(signalClock-lead.lastYield<19.||lead.yieldUntil>signalClock)))return false;
 int next=-1;double separation=9.;
 for(int j=0;j<traffic.Num()&&j<driverSlot;j++){
  const auto& follower=traffic[j];
  if(leadId==j||!follower.live||(follower.heading|lead.heading)<.84||
     !SeoulFlow::sameSurface(follower.z,lead.z))continue;
  P d=lead.point-follower.point;
  double along=d|lead.heading;
  if(along>3.5&&along<separation&&FMath::Abs(cross(lead.heading,d))<1.88){separation=along;next=j;}
 }
 if(depth<head){
  // Work back from the pinch. A half-clear follower should not spend
  // its only retreat before the car behind it has made space.
  if(lead.queueReset>0.)return false;
  double safe=0.;
  while(safe+.19<=requested&&roomBehind(lead,safe+.2))safe+=.2;
  if(safe+.45<requested&&next>=0&&depth>0&&
     openQueue(next,depth-1,FMath::Max(1.,requested-safe+.4),head))return true;
  if(safe<.8)return false;
  lead.queueReset=12.;
  lead.easeBack=safe;lead.lastYield=signalClock;lead.yieldUntil=signalClock+17.+5.*(head-depth)+safe/.82;
  return true;
 }
 return next>=0&&openQueue(next,depth-1,requested,head);
}
// Two stationary cars converging into the same exit can block each other
// with their corners. Move only the yielding driver, on the existing path,
// after checking the entire retreat and the other driver's departure.
bool offerMergeRoom(int backing,int going){
 auto& back=traffic[backing];auto& ahead=traffic[going];
 if(back.speed>.025||ahead.speed>.025||back.stationary<24.||ahead.stationary<24.||
    back.easeBack>0.||ahead.easeBack>0.||back.yieldUntil>signalClock||ahead.yieldUntil>signalClock||
    signalClock-back.lastYield<24.||signalClock-ahead.lastYield<9.||
    ahead.along+8.6>=ahead.path.length()||back.along<2.5||
    (back.heading|ahead.heading)<.64||FMath::Abs(cross(ahead.heading,back.point-ahead.point))<1.65||
    (ahead.point-back.point).SizeSquared()>5.8*5.8)return false;
 const auto initialClearance=footprint(ahead).gap(footprint(back));
 if(initialClearance<.04||initialClearance>1.4)return false;
 for(int i=1;i<=24;i++){
  const double distance=.10*i;
  if(!roomBehind(back,distance))break;
  auto pose=back.path.at(back.along-distance);
  if(!openForSpawn(pt(pose.p))&&openForSpawn(back.point))break;
  SeoulFlow::Body slot{pose.p,back.path.heading(back.along-distance)};
  if(distance<.4||slot.gap(footprint(ahead))<.23)continue;
  bool canExit=true;
  for(int r=1;r<=144;r++){
   const double walk=ahead.along+r*.059;
   SeoulFlow::Body sweep{ahead.path.at(walk).p,ahead.path.heading(walk)};
   if(sweep.gap(slot)<.19){canExit=false;break;}
  }
  if(!canExit)continue;
  back.easeBack=distance;back.lastYield=signalClock;
  back.yieldUntil=signalClock+distance/.82+10.;
  ahead.yieldUntil=signalClock+distance/.82+.3;
  ahead.courtesyFrom=backing;ahead.crawlUntil=back.yieldUntil-.3;
  intents[backing].end=intents[going].end=0.;
  if(checking)UE_LOG(LogTemp,Display,TEXT("MERGE_SPACE hold=%d go=%d back=%.2f at=%.1f,%.1f"),backing,going,distance,back.point.X,back.point.Y);
  return true;
 }
 return false;
}
void releaseMerge(int j,int k){
 auto& a=traffic[j];const auto& b=intents[k];
 if(!a.live||!b.active||a.stationary<3.8||b.speed>.15||!SeoulFlow::sameSurface(a.z,b.z,k==coachSlot)||
    (xy(a.point)-b.shape.p).size2()>(k==coachSlot?12.2*12.2:8.2*8.2))return;
 if(k<driverSlot&&(traffic[k].stationary<3.8||traffic[k].waitFor!=j+1))return;
 if(k==driverSlot&&driverWaiting<4.2)return;
 if(k==coachSlot&&coachWaiting<4.2)return;
 if(k<driverSlot&&(traffic[k].yieldUntil>signalClock||a.crawlUntil>signalClock||traffic[k].crawlUntil>signalClock))return;
 double back=courtesyGap(a,b);
 double other=k<driverSlot?courtesyGap(traffic[k],intents[j]):0.;
 if(!back&&!other){
  if(k<driverSlot&&(offerMergeRoom(k,j)||offerMergeRoom(j,k)))return;
  // If the pair is side-by-side, preserve the leading vehicle's lane.
  // Open space behind the trailing vehicle before considering a retreat.
  if(a.stationary>22.&&k<driverSlot&&traffic[k].stationary>22.){
   int trailing=((traffic[k].point-a.point)|a.heading)>0.?j:k;
   if(!openQueue(trailing,3))openQueue(trailing==j?k:j,3);
  }else if(a.stationary>22.&&!SeoulFlow::canPass(footprint(a),b,.2)){
   if(k==driverSlot&&driverWaiting>18.&&(xy(a.heading).dot(b.shape.u)<.94||FMath::Abs(b.shape.u.det(xy(a.point)-b.shape.p))>1.75))openQueue(j,3,5.6);
   if(k==coachSlot&&coachWaiting>22.&&!trip.stopped()&&(a.waitFor==-7||a.waitFor==-4))openQueue(j,3,6.2);
  }
  return;
 }
 bool takeFirst=back>0.&&(!other||back<=other);
 auto& carYield=takeFirst?a:traffic[k];
 carYield.easeBack=takeFirst?back:other;
 carYield.lastYield=signalClock;
 if(k==driverSlot||k==coachSlot)carYield.yieldUntil=signalClock+
    (k==driverSlot&&driverWaiting>15.?20.:4.8)+carYield.easeBack/.82;
}
// A car starting a turn can cover the outer edge of a crossing and
// simultaneously wait for a pedestrian on the approach. Back clear of
// the markings if the entire retreat is free, then wait for the walk phase.
void releaseLanding(Motor& m){
 if(m.waitFor!=-9||m.stationary<3.8||m.speed>.1||m.easeBack>0.||signalClock-m.lastYield<15.)return;
 for(const auto& site:junctions){
  if(!site.lane||!site.actors||site.phase.permit()||!site.legs[0].waiting()||!site.legs[1].waiting())continue;
  const auto& z=*site.lane;
  P d=m.point-z.p;
  if(FMath::Abs(d|z.u)>3.82+z.extra()||FMath::Abs(d|z.v)>z.depth+1.||
     FMath::Abs(m.z-terrain(z.p))>2.65)continue;
  for(int k=1;k<=18;k++){
   double retreat=.2*k;
   if(!roomBehind(m,retreat))break;
   P delta=pt(m.path.at(m.along-retreat).p)-z.p;
   if(FMath::Abs(delta|z.u)<4.28+z.extra()&&FMath::Abs(delta|z.v)<z.depth+1.38)continue;
   m.easeBack=retreat;m.lastYield=signalClock;
   m.yieldUntil=FMath::Max(signalClock+8.,site.nextRequest+5.);
   return;
  }
 }
}
// On Wangsan-ro two cars can sit on diverging curves while each
// appears directly ahead of the other. Check the actual lane at fine
// spacing before assigning a turn, then check again on every step.
bool clearMotorTurn(int slot,int otherSlot)const{
 const auto& motor=traffic[slot];const auto& other=traffic[otherSlot];
 if(motor.speed<0.||motor.easeBack>0.||other.easeBack>0.||FMath::Abs(other.speed)>=.04||
    motor.along+8.4>motor.path.length())return false;
 auto stopped=intents[otherSlot];stopped.end=0.;
 const auto& movingCar=intents[slot];
 if(!SeoulFlow::agreedExit(movingCar,stopped)&&
    !(passingCoach(slot)&&movingCar.active&&stopped.active&&movingCar.speed<=1.1&&
      SeoulFlow::sameSurface(movingCar.z,stopped.z)&&
      movingCar.shape.gap(stopped.shape)>.19&&SeoulFlow::canPass(stopped.shape,movingCar,.19)))return false;
 const auto body=footprint(other);
 for(int i=1;i<=140;++i){
  const double at=motor.along+i*.06;
  SeoulFlow::Body pose{motor.path.at(at).p,motor.path.heading(at)};
  if(pose.gap(body)<.14)return false;
 }
 return true;
}
bool motorHasTurn(int slot,int otherSlot)const{
 const auto& motor=traffic[slot];
 // A coach may already be holding an entire queue to let this
 // turning car clear. A stopped follower in that queue must not
 // continue reserving its future swing while it explicitly yields.
 return ((motor.courtesyFrom==otherSlot&&motor.crawlUntil>signalClock)||
         (passingCoach(slot)&&traffic[otherSlot].speed<.025&&traffic[otherSlot].easeBack<=0.))&&
        traffic[otherSlot].yieldUntil>signalClock&&intents[otherSlot].end<.01&&
        clearMotorTurn(slot,otherSlot);
}
// A grant to clear a longer queue is valid only while the conflicting
// driver actually yields. A stale prediction for its *future* crossing
// can otherwise cancel every grant. Keep the real stop lines, walkers,
// and all occupied vehicles. Re-test at each traffic update.
bool clearedInQueue(int slot,int otherSlot)const{
 const auto& leaving=traffic[slot];const auto& holdingPeer=traffic[otherSlot];
 if(leaving.crawlUntil<=signalClock||leaving.courtesyFrom!=otherSlot||
    leaving.speed<0.||leaving.speed>1.25||holdingPeer.yieldUntil<=signalClock||
    holdingPeer.speed>=.04||holdingPeer.easeBack>0.||intents[otherSlot].end>.001||
    leaving.along+8.4>leaving.path.length()||
    FMath::Abs(leaving.heading|holdingPeer.heading)>.54||
    (leaving.point-holdingPeer.point).SizeSquared()<36.)return false;
 const auto still=footprint(holdingPeer);
 for(int i=0;i<=140;++i){
  const double at=leaving.along+.06*i;
  SeoulFlow::Body pose{leaving.path.at(at).p,leaving.path.heading(at)};
  if(pose.gap(still)<.33)return false;
 }
 return true;
}
// Pairwise priorities can form a cycle at a crowded junction. Once each
// participant has actually stopped, let one cross the free space. Retain
// every waiting vehicle's occupied footprint and enforce all stop lines.
void releaseGridlock(int start,int n){
 int ring[driverSlot],len=0,index=start;
 do{
  if(index<start||index>=n||len>=n)return;
  auto& m=traffic[index];
  if(m.crawlUntil>signalClock)return;
  if(!m.live||m.waitFor<=0||m.stationary<4.8||m.easeBack>0.||m.yieldUntil>signalClock||m.speed>.15)return;
  ring[len++]=index;index=m.waitFor-1;
 }while(index!=start);
 if(len<2)return;
 // Cars alongside each other can oscillate between reversing and
 // resuming their turn. Test the swept path before the generic grant
 // resets both stop timers. The rear vehicle yields if both paths fit.
 {int j=ring[0],k=ring[1];const auto& a=traffic[j];
 if(len==2&&FMath::Min(a.stationary,traffic[k].stationary)>=4.8&&
    (a.heading|traffic[k].heading)>.76&&
    FMath::Abs(cross(a.heading,traffic[k].point-a.point))>1.7){
  const bool one=clearMotorTurn(j,k),two=clearMotorTurn(k,j);
  if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_SWEEP pair=%d,%d clear=%d,%d gap=%.2f"),j,k,int(one),int(two),footprint(a).gap(footprint(traffic[k])));
  if(one||two){
   bool chooseA=one&&(!two||((a.point-traffic[k].point)|a.heading)>=0.);
   int moving=chooseA?j:k,held=chooseA?k:j;
   auto& lead=traffic[moving];
   lead.courtesyFrom=held;lead.crawlUntil=signalClock+8.8;
   traffic[held].yieldUntil=signalClock+9.1;intents[held].end=0.;
   lead.lastYield=signalClock;return;
  }
 }
 }
 // After a failed grant, test whether a short, clear retreat makes
 // room for the crossing car. Do not keep granting a turn whose first
 // few centimetres would sweep a bumper through a stationary vehicle.
 if(len==2){
  for(int r=0;r<len;r++){
   const int back=ring[r],passing=ring[1-r];
   auto& m=traffic[back];auto& lead=traffic[passing];
   if(m.stationary<11.||lead.stationary<11.||signalClock-m.lastYield>10.||
      (m.heading|lead.heading)>.84||footprint(m).gap(footprint(lead))>.6)continue;
   for(int v=1;v<=14;v++){
    const double retreat=.14*v;
    if(!roomBehind(m,retreat))break;
    if(v<3)continue;
    SeoulFlow::Body behind{m.path.at(m.along-retreat).p,m.path.heading(m.along-retreat)};
    if(behind.gap(footprint(lead))<.26||!SeoulFlow::canPass(behind,intents[passing],.20))continue;
    m.easeBack=retreat;m.lastYield=signalClock;
    m.yieldUntil=signalClock+8.+retreat/.82;intents[back].end=0.;
    lead.yieldUntil=signalClock+retreat/.82+.15;
    // Keep the invitation until the passing driver has actually exited.
    // A retreat alone allowed the same two cars to resume together.
    // motorHasTurn rechecks every 6 cm of the leader's departure once
    // the yielding vehicle has stopped, and expires with this grant.
    lead.courtesyFrom=back;lead.crawlUntil=m.yieldUntil-.25;
    if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_CORNER back=%d pass=%d retreat=%.2f"),back,passing,retreat);
    return;
   }
  }
 }
 SeoulFlow::ClearTurn priority;
 for(int r=0;r<len;r++){
  int slot=ring[r];
  if(signalClock-traffic[slot].lastYield<4.)continue;
  auto& m=traffic[slot];
  // A follower cannot use a grant if the car in front is within
  // the normal braking gap. Choose a participant that can actually go.
  auto& blocker=traffic[m.waitFor-1];
  P separation=blocker.point-m.point;
  double ahead=separation|m.heading;
  if(ahead>=1.&&ahead<6.85&&(m.heading|blocker.heading)>.68&&
     FMath::Abs(cross(m.heading,separation))<2.08){
   if(len!=2||m.stationary<=12.||blocker.stationary<=12.||
      footprint(m).gap(footprint(blocker))>=.19||!clearMotorTurn(slot,m.waitFor-1))continue;
  }
  double freeToMove=0.;
  for(int advanceStep=1;advanceStep<=28;advanceStep++){
   double at=m.along+advanceStep*.3;
   SeoulFlow::Body pose{m.path.at(at).p,m.path.heading(at)};
   bool blocked=false;
   for(int k=0;k<38;k++){
    const auto& other=intents[k];if(!other.active||k==slot||!SeoulFlow::sameSurface(m.z,other.z,k==coachSlot))continue;
    if((pose.p-other.shape.p).size2()>11.*11.)continue;
    double gap=pose.gap(other.shape);
    const bool paired=len==2&&k==ring[1-r]&&m.stationary>12.&&traffic[k].stationary>12.;
    if(SeoulFlow::blocksExit(gap,footprint(m).gap(other.shape),paired)){blocked=true;break;}
   }
   if(blocked)break;
   freeToMove=advanceStep*.3;
  }
  if(len>=3&&measureCosts&&driverWaiting>12.)
   UE_LOG(LogTemp,Display,TEXT("PILOT_RING %d blockedBy=%d room=%.2f predicted=%.2f"),slot,m.waitFor-1,freeToMove,intents[slot].end);
  priority.consider(slot,freeToMove,signalClock-m.lastYield);
 }
 // In a long cycle a few metres of open pavement may end inside
 // the same junction. Do not repeatedly grant a blocked exit if the
 // departing car cannot even clear its own length. Try the checked
 // retreat below, while every physical body remains in the scene.
 int firstAcross=len>2&&priority.space<5.1?-1:priority.slot;
 if(measureCosts&&driverWaiting>12.)UE_LOG(LogTemp,Display,TEXT("PILOT_ROTATE %.2f party=%d/%d count=%d first=%d"),signalClock,ring[0],ring[1],len,firstAcross);
 if(firstAcross>=0){
  for(int r=0;r<len;r++)if(ring[r]!=firstAcross){
   int k=ring[r];traffic[k].yieldUntil=signalClock+4.7;intents[k].end=0.;
   if(len==2&&traffic[k].stationary>12.&&traffic[firstAcross].stationary>12.&&
      traffic[firstAcross].easeBack<=0.&&traffic[k].easeBack<=0.&&
      // A projected rear corner can stop a pair before their present
      // footprints touch. Grant one driver the same slow, swept pass.
      intents[firstAcross].shape.gap(intents[k].shape)<.46&&
      clearMotorTurn(firstAcross,k)){
    traffic[firstAcross].courtesyFrom=k;
    traffic[firstAcross].crawlUntil=signalClock+4.2;
   }
  }
  if(len>2&&priority.space>=8.1&&traffic[firstAcross].stationary>10.){
   auto& departing=traffic[firstAcross];
   int held=departing.waitFor-1;
   if(held>=0&&held<n&&traffic[held].yieldUntil>signalClock&&
      FMath::Abs(departing.heading|traffic[held].heading)<.54){
    departing.courtesyFrom=held;departing.crawlUntil=signalClock+4.2;
    if(!clearedInQueue(firstAcross,held)){
     departing.courtesyFrom=-1;departing.crawlUntil=-1.;
    }
   }
  }
  traffic[firstAcross].lastYield=signalClock;
  return;
 }
 // Two vehicles can be trapped nose to corner without a third member
 // of the wait cycle. Give a retreat only after a full failed rotation,
 // with a very small gap and diverging exit headings. The same body,
 // pedestrian and rear-clearance tests apply to every reverse step.
 if(len==2){
  const auto& a=traffic[ring[0]];const auto& b=traffic[ring[1]];
  if(FMath::Min(a.stationary,b.stationary)<16.||
     signalClock-FMath::Max(a.lastYield,b.lastYield)<16.||
     (a.heading|b.heading)>-.28||footprint(a).gap(footprint(b))>.28)return;
 }
 // A third car can prevent a pair from giving way. A single, slow
 // retreat along a clear approach is enough to break most such rings.
 for(int r=0;r<len;r++){
  int slot=ring[r],before=ring[(r+len-1)%len];auto& m=traffic[slot];
  if((m.heading|traffic[before].heading)>.72)continue;
  double back=courtesyGap(m,intents[before]);
  if(!back)continue;
  m.easeBack=back;m.lastYield=signalClock;
  m.yieldUntil=signalClock+back/.82+5.;
  return;
 }
 // Avoid occupying an entire junction when two narrow paths cross.
 // Clear a buffer along one approach, keeping the actual car in view.
 int yieldingSlot=-1;double backSpaceMax=.75;
 for(int r=0;r<len;r++){
  int slot=ring[r],before=ring[(r+len-1)%len];auto& m=traffic[slot];
  if(signalClock-m.lastYield<16.||(m.heading|traffic[before].heading)>.68)continue;
  auto body=footprint(traffic[before]);
  double baseGap=body.gap(footprint(m));
  for(int k=1;k<=18;k++){
   double back=.2*k;
   if(!roomBehind(m,back))break;
   SeoulFlow::Body future{m.path.at(m.along-back).p,m.path.heading(m.along-back)};
   if(back>backSpaceMax&&body.gap(future)>baseGap+back*.5){backSpaceMax=back;yieldingSlot=slot;}
  }
 }
 if(yieldingSlot>=0){
  auto& m=traffic[yieldingSlot];m.easeBack=backSpaceMax;m.lastYield=signalClock;
  m.yieldUntil=signalClock+backSpaceMax/.82+5.;
 }
}
// A stopped coach can be waiting for a car in the junction, while
// another driver is waiting to merge behind that same coach. Recognise
// only a closed wait chain. Yield future reservations to the crossing
// car for one short turn, keeping every occupied body and light active.
void releaseCoachCycle(int count){
 if(service<0||trip.stopped()||coachWaiting<5.||coachBlock<0||coachBlock>=count||trip.velocity>.15)return;
 int slots[driverSlot],length=0,next=coachBlock;
 while(next>=0&&next<count&&length<count){
  auto& m=traffic[next];
  if(!m.live||m.speed>.15||m.stationary<4.8||m.easeBack>0.||m.yieldUntil>signalClock)return;
  for(int r=0;r<length;r++)if(slots[r]==next)return;
  slots[length++]=next;
  if(m.waitFor==-4||m.waitFor==-7){
   if(!SeoulFlow::sameSurface(m.z,busZ,true))return;
   if(length==1){
    // The coach may be stationary beside a car whose lane curves away.
    // In that case the inflated following gap at the swinging tail cannot
    // be released until the coach agrees to hold the same physical pose.
    if(coachPassing<0&&SeoulFlow::carClearsTail(intents[coachSlot],intents[next])){
     coachPassing=next;coachResume=signalClock+11.;coachPassEnd=m.along+9.;
     intents[coachSlot].end=0.;return;
    }
    if(SeoulFlow::coachCrossesFirst(intents[coachSlot],intents[next])){
     m.yieldUntil=signalClock+6.5;m.lastYield=signalClock;
     intents[next].end=0.;
    }else if(m.waitFor==-7&&m.stationary>7.&&coachWaiting>7.&&
             signalClock-m.lastYield>9.&&xy(m.heading).dot(xy(busU))<-.56){
     // Opposing turns can pinch the nose of a coach at a fork. The
     // first car's queue may leave less than the whole required retreat.
     // Hold its lane and free room from the back of the stopped queue.
     // Each reversing substep still checks people and occupied bodies.
     const auto& curve=intents[coachSlot];
     double retreatSpace=0.,needed=0.;bool continuous=true;
     for(int s=1;s<=40&&s*.2<=m.along;s++){
      double distance=s*.2;
      if(continuous&&roomBehind(m,distance))retreatSpace=distance;
      else continuous=false;
      SeoulFlow::Body pose{m.path.at(m.along-distance).p,m.path.heading(m.along-distance)};
      // Look for the clear pose beyond the start of a curved turn.
      // roomBehind still requires the next segment to stay within 39
      // degrees of the current heading. Stop and reassess before taking
      // the second segment, with the vehicles and walkers in their new poses.
      if(xy(m.heading).dot(pose.u)<.30)break;
      if(SeoulFlow::canPass(pose,curve,.25)){needed=distance;break;}
     }
     if(needed>.01){
      if(retreatSpace+.01<needed)openQueue(next,5,needed-retreatSpace+.85,5);
      if(retreatSpace>=.6){
       m.easeBack=retreatSpace;m.lastYield=signalClock;
       m.yieldUntil=signalClock+9.5+retreatSpace/.82;intents[next].end=0.;
       if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_COACH_ROOM motor=%d retreat=%.2f required=%.2f"),next,retreatSpace,needed);
      }
     }
    }
    return;
   }
   auto& crossingMotor=traffic[coachBlock];
   if(signalClock-crossingMotor.lastYield<8.||!SeoulFlow::sameSurface(crossingMotor.z,busZ,true))return;
   // The first vehicle may be at the back of a long queue. Give
   // priority to a member whose full path clears all occupied bodies,
   // with the bus held in place. No stop bar or crossing is released.
   int advancing=coachBlock;
   if(length>=3&&crossingMotor.stationary>12.){
    for(int r=length-1;r>=0;r--){
     int candidate=slots[r];const auto& intent=intents[candidate];
     if(!SeoulFlow::canPass(intents[coachSlot].shape,intent,.22))continue;
     bool open=true;
     for(int other=0;other<driverSlot+1;other++){
      const auto& obstacle=intents[other];
      if(other==candidate||!obstacle.active||!SeoulFlow::sameSurface(intent.z,obstacle.z)||
         (obstacle.shape.p-intent.shape.p).size2()>20.*20.)continue;
      if(!SeoulFlow::canPass(obstacle.shape,intent,.19)){open=false;break;}
     }
     if(!open)continue;
     advancing=candidate;coachPassing=advancing;coachResume=signalClock+9.5;
     coachPassEnd=traffic[advancing].along+8.3;intents[coachSlot].end=0.;
     break;
    }
    if(coachPassing<0){
     // A closed junction may have no car with a clear exit. Open room
     // at the first crossing pair rather than advancing a follower into
     // a stationary queue. Recheck the entire reversing arc at 14 cm.
     for(int r=0;r<length-1;r++){
      const int approach=slots[r],turn=slots[r+1];
      auto& waitingCar=traffic[turn];
      const double dot=waitingCar.heading|traffic[approach].heading;
      if(dot>.78||SeoulFlow::canPass(footprint(waitingCar),intents[approach],.22))continue;
      double back=0.;bool enough=false;
      // The tapered end of a diagonal crossing can require more
      // than one car length. Use the same lane, pedestrian and
      // occupied-body test on every 14 cm of the retreat.
      for(int q=1;q<=56;q++){
       const double rollback=.14*q;
       if(!roomBehind(waitingCar,rollback))break;
       const auto pose=waitingCar.path.at(waitingCar.along-rollback);
       SeoulFlow::Body reversed{pose.p,waitingCar.path.heading(waitingCar.along-rollback)};
       back=rollback;
       if(SeoulFlow::canPass(reversed,intents[approach],.25)){enough=true;break;}
      }
      if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_UNWIND lead=%d tail=%d angle=%.2f retreat=%.2f enough=%d"),approach,turn,dot,back,int(enough));
      if(!enough){
       if(openQueue(turn,4,3.5,4))break;
       continue;
      }
      waitingCar.easeBack=back;waitingCar.lastYield=signalClock;
      waitingCar.yieldUntil=signalClock+8.+back/.82;
      advancing=approach;break;
     }
    }
    if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_COACH_TURN n=%d first=%d last=%d pass=%d hold=%d"),length,coachBlock,next,advancing,coachPassing);
   }
   for(int r=0;r<length;r++){
    int held=slots[r];if(held==advancing)continue;
    traffic[held].yieldUntil=FMath::Max(traffic[held].yieldUntil,signalClock+4.7);
    intents[held].end=0.;
   }
   crossingMotor.lastYield=signalClock;
   return;
  }
  next=m.waitFor-1;
 }
}
// Check a candidate departure against the driver's actual steering
// response. A sharp bend can sweep a different area from the guide line.
int creepSweep(SeoulFlow::Body (&arc)[113]){
 int used=1;arc[0]=intents[driverSlot].shape;
 Hongdae::Motion test=car;
 auto preview=pilotControl;
 SeoulPilot::Sensors clear;clear.ceiling=1.18;
 for(int i=0;i<112;i++){
  constexpr double interval=.075;
  auto input=preview.command(test,gps,clear,interval);
  if(preview.offPath||preview.arrived||input.brake)break;
  CityFleet::tune(personal.model,test,input);
  test.Step(interval,input,[](double,double){return true;});
  arc[used++]=personalSpace(P(test.x,test.y),P(cos(test.heading),sin(test.heading)));
  if(preview.s>gpsS+8.8)break;
 }
 return used;
}
bool roomBeside(const SeoulFlow::Body& occupied){
 if(pilotCrawl.active()||car.speed<-.01)return false;
 SeoulFlow::Body arc[113];
 const int used=creepSweep(arc);
 if(used<39||(arc[used-1].p-arc[0].p).size2()<6.5*6.5)return false;
 for(int t=0;t<used;t++)if(arc[t].gap(occupied)<.25)return false;
 return true;
}
// At a sharp corner the guide line can clear a stationary vehicle even when
// the front bumper sweeps wide. Forecast the controlled car with its actual
// wheelbase, steering slew and body. Ask at most one stopped motor for space
// per attempt. The same clearance checks still run on every reverse tick.
void requestTurningRoom(int count){
 if(driverWaiting<10.||car.speed>.055||!pilotYielding||
    pilotMode!=PilotMode::Route||!routing()||pilotCrawl.active()||
    FMath::Fmod(driverWaiting-10.,1.35)>.155)return;
 const auto& self=intents[driverSlot];
 int slots[driverSlot],n=0;
 for(int j=0;j<count;j++){
  const auto& m=traffic[j];
  if(!m.live||m.speed>.04||m.stationary<6.||m.easeBack>0.||
     m.queueReset>0.||m.waitFor==-9||m.waitFor==-2||m.waitFor==-6||
     !SeoulFlow::sameSurface(m.z,self.z))continue;
  auto d=xy(m.point)-self.shape.p;
  if(d.size2()<9.*9.&&d.dot(self.shape.u)>-2.55)slots[n++]=j;
 }
 if(!n)return;
 SeoulFlow::Body arc[113];
 const int used=creepSweep(arc);
 if(used<39)return;
 auto room=[&](const SeoulFlow::Body& slot){
  double least=10.;
  for(int i=0;i<used;i++)least=FMath::Min(least,arc[i].gap(slot));
  return least;
 };
 for(int slot=0;slot<n;slot++){
  int index=slots[slot];
  auto& m=traffic[index];
  const auto shape=footprint(m);
  const double prior=room(shape);
  if(measureCosts&&m.waitFor==-5&&driverWaiting<30.)
   UE_LOG(LogTemp,Display,TEXT("PILOT_ARC id=%d slot=%d gap=%.3f samples=%d lane=%d cue=%d lead=%d back=%.1f"),
    pilotControl.edge,index,prior,used,laneRoomForCrawl(xy(here()),gpsS),onGuidedTurn(xy(here()),gpsS),int(SeoulFlow::canPass(shape,self,.25)),roomBehind(m,.2)?.2:0.);
  if(prior>=.32)continue;
  double retreat=0.;
  for(int back=1;back<=36;back++){
   const double distance=.2*back;
   if(!roomBehind(m,distance))break;
   auto next=shape;
   next.p=m.path.at(m.along-distance).p;next.u=m.path.heading(m.along-distance);
   // Never reverse into a pinch with the driver. The full turn must fit
   // before committing to a courtesy retreat.
   if(next.gap(arc[0])<FMath::Min(.32,shape.gap(arc[0])-.005))break;
   if(back>=3&&room(next)>.30){retreat=distance;break;}
  }
  if(retreat>0.){
   m.queueReset=9.;m.lastYield=signalClock;
   m.easeBack=retreat;m.yieldUntil=signalClock+14.+retreat/.82;
   intents[index].end=0.;
   if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_CORNER %d motor=%d back=%.2f gap=%.3f"),pilotControl.edge,index,retreat,prior);
   return;
  }
  if(driverWaiting>18.&&m.stationary>18.&&openQueue(index,5,6.2,5))return;
 }
}
// At a busy turn, our car, a turning car and a merging car can each
// wait on the next. Let the first car cross only if its full swept
// path fits between the occupied cars. Release the future lane only.
// All bodies, traffic lights and crossing controls stay in the scene.
void releaseDriverCycle(int count,int leadIndex){
 if(leadIndex<0||leadIndex>=count||driverWaiting<5.||car.speed>.06||
    pilotMode!=PilotMode::Route||!routing()||!pilotYielding||
    pilotCrawl.active()||signalClock-traffic[leadIndex].lastYield<7.)return;
 const auto& self=intents[driverSlot];
 const auto& moving=intents[leadIndex];
 if(!self.active||!moving.active||!SeoulFlow::sameSurface(moving.z,self.z)||
    (moving.shape.p-self.shape.p).size2()>12.*12.||
    !SeoulFlow::canPass(self.shape,moving,.21))return;
 int loopIds[driverSlot],length=0,next=leadIndex;
 while(next>=0&&next<count&&length<count){
  const auto& m=traffic[next];
  if(!m.live||m.speed>.08||m.stationary<4.5||m.easeBack>0.||
     m.yieldUntil>signalClock||!SeoulFlow::sameSurface(m.z,self.z))return;
  for(int i=0;i<length;i++)if(loopIds[i]==next)return;
  if(length&&!SeoulFlow::canPass(footprint(m),moving,.21))return;
  loopIds[length++]=next;
  if(m.waitFor==-5){
   if(length<2)return;
   for(int i=1;i<length;i++){
    traffic[loopIds[i]].yieldUntil=signalClock+4.7;
    intents[loopIds[i]].end=0.;
   }
   traffic[leadIndex].lastYield=signalClock;
   return;
  }
  next=m.waitFor-1;
 }
}
// When a queue circles an entire junction, the last motorist can be
// waiting on a perpendicular vehicle while keeping their own turn
// blocked. Close only their excess gap. This never forces a player to
// move or grants passage through a stripe, signal, person or vehicle.
void compactJunction(int count,int lead){
 if(driverWaiting<11.||car.speed>.025||lead<0||lead>=count||!pilotYielding||
    pilotMode!=PilotMode::Route||!routing()||pilotCrawl.active())return;
 const auto& self=intents[driverSlot];
 int slots[driverSlot],n=0;
 while(lead>=0&&lead<count&&n<count){
  auto& m=traffic[lead];
  if(!m.live||m.speed>.035||m.stationary<6.||m.easeBack>0.||m.yieldUntil>signalClock||
     m.queueUntil>signalClock||!SeoulFlow::sameSurface(m.z,self.z))return;
  for(int i=0;i<n;i++)if(slots[i]==lead)return;
  slots[n++]=lead;
  if(m.waitFor!=-5){lead=m.waitFor-1;continue;}
  if(n<3||signalClock-m.lastYield<6.||
     FMath::Abs(xy(m.heading).dot(self.shape.u))>.59||
     footprint(m).gap(self.shape)<1.63||m.path.length()<m.along+2.6)return;
  // Approach a stationary, crosswise vehicle in 10 cm increments.
  // Leave a metre to the other queue, including the predicted heading.
  double advance=0.;
  for(int i=1;i<=25;i++){
   double d=i*.1;
   auto sample=m.path.at(m.along+d);
   SeoulFlow::Body body{sample.p,m.path.heading(m.along+d)};
   if(body.gap(self.shape)<1.05||!motorLaneFree(sample,pt(body.u))||
      hitsPerson(pt(sample.p),m.point,pt(body.u),m.z))break;
   bool clear=true;
   for(int j=0;j<count;j++)if(j!=lead&&traffic[j].live&&
      SeoulFlow::sameSurface(m.z,traffic[j].z)&&body.gap(footprint(traffic[j]))<.55){clear=false;break;}
   if(!clear)break;
   advance=d;
  }
  if(advance>=.49){
   m.lastYield=signalClock;m.queueTo=m.along+advance;m.queueUntil=signalClock+6.4;
   if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_COMPACT motor=%d count=%d by=%.2f"),lead,n,advance);
  }
  return;
 }
}
// A stopped agent can yield to a car in the next lane without ordering
// its whole queue to reverse. Limit the grant to one side-by-side pair.
// Validate 8.4 m of the actual path and recheck the body on every tick.
bool holdsForMotor(int index)const{
 if(index<0||index>=driverSlot||index>=traffic.Num()||pilotMode!=PilotMode::Route||
    car.walking||riding||withBus||FMath::Abs(car.speed)>.035||pilotCrawl.active())return false;
 const auto& m=traffic[index];
 return m.live&&m.courtesyFrom==driverSlot&&m.crawlUntil>signalClock&&m.easeBack<=0.&&
        SeoulFlow::sameSurface(m.z,lastZ-.137);
}
void permitLaneExit(int vehicles,int by){
 if(driverWaiting<8.||!pilotYielding||FMath::Abs(car.speed)>.025||
    pilotCrawl.active()||!routing()||pilotMode!=PilotMode::Route)return;
 auto& heldDriver=intents[driverSlot];
 for(int j=0;j<vehicles;++j)if(holdsForMotor(j)){
  heldDriver.end=0.;grants[driverSlot].set(0.,j);return;
 }
 if(by<0||by>=vehicles||!heldDriver.active||!intents[by].active)return;
 auto& m=traffic[by];
 if(!m.live||m.waitFor!=-5||m.stationary<8.||m.easeBack>0.||m.yieldUntil>signalClock||
    m.speed>.025||signalClock-m.lastYield<20.||m.crawlUntil>signalClock||
    !SeoulFlow::sameSurface(m.z,heldDriver.z)||m.along+8.5>=m.path.length())return;
 const auto body=footprint(m);
 const auto dir=heldDriver.shape.u,d=body.p-heldDriver.shape.p;
 const double gap=body.gap(heldDriver.shape);
 if(dir.dot(body.u)<.985||FMath::Abs(dir.dot(d))>1.8||FMath::Abs(dir.det(d))<1.8||
    gap<.15||gap>.35)return;
 auto stopped=heldDriver;stopped.end=0.;
 double least=gap;
 for(int i=1;i<=168;i++){
  const double s=m.along+i*.05;
  auto positionAt=m.path.at(s);
  if(positionAt.id<0||!(network.links[positionAt.id].flags&8))return;
  SeoulFlow::Body test{positionAt.p,m.path.heading(s)};
  if(test.u.dot(dir)<.95)return;
  least=FMath::Min(least,test.gap(stopped.shape));
 }
 const bool ok=SeoulFlow::agreedExit(intents[by],stopped)&&least>=FMath::Max(.15,FMath::Min(.18,gap-.019));
 if(measureCosts&&FMath::Fmod(driverWaiting,4.)<.19)UE_LOG(LogTemp,Display,TEXT("PARALLEL_CHECK %d s=%.2f begin=%.4f lowest=%.4f clear=%d"),by,m.along,gap,least,int(ok));
 if(!ok)return;
 heldDriver.end=0.;grants[driverSlot].set(0.,by);
 m.courtesyFrom=driverSlot;m.crawlUntil=signalClock+7.4;m.lastYield=signalClock;
 if(checking)UE_LOG(LogTemp,Display,TEXT("PARALLEL_RELEASE %d min=%.4f at=%.2f,%.2f"),by,least,m.point.X,m.point.Y);
}

// A car waiting behind a stopped driver can leave its rear across a
// junction. Predict an extra short roll into the existing following gap.
// Keep at least a metre in front, all stop bars, and all live-body tests.
bool closeQueueGap(int index,int vehicles,const SeoulFlow::Intent& player){
 auto& m=traffic[index];
 if(m.speed>.025||m.along+2.6>m.path.length()||footprint(m).gap(player.shape)<1.72)return false;
 for(int k=0;k<vehicles;k++){
  const auto& blocked=traffic[k];
  if(!blocked.live||blocked.waitFor!=index+1||blocked.stationary<8.||
     FMath::Abs(blocked.heading|m.heading)>.76||!SeoulFlow::sameSurface(blocked.z,m.z)||
     (m.point-blocked.point).SizeSquared()>11.*11.||SeoulFlow::canPass(footprint(m),intents[k],.21))continue;
  for(int j=1;j<=25;j++){
   double d=.1*j;
   auto sample=m.path.at(m.along+d);
   SeoulFlow::Body body{sample.p,m.path.heading(m.along+d)};
   if(body.gap(player.shape)<1.||body.gap(footprint(blocked))<.19||
      !motorLaneFree(sample,pt(body.u))||hitsPerson(pt(sample.p),m.point,pt(body.u),m.z))break;
   if(!SeoulFlow::canPass(body,intents[k],.24))continue;
   m.lastYield=signalClock;m.queueTo=m.along+d;m.queueUntil=signalClock+5.6;
   if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_ADVANCE motor=%d by=%d d=%.2f space=%.2f"),index,k,d,body.gap(player.shape));
   return true;
  }
 }
 return false;
}
double queueCourtesyUntil=-1.;
void assignCrossings(double dt){
 coachWaiting=service>=0&&trip.velocity<.15?coachWaiting+dt:0.;
 driverWaiting=car.speed<.15?driverWaiting+dt:0.;
 reservationIn-=dt;if(reservationIn>0)return;
 reservationIn=.145;
 const int preceding=grants[driverSlot].by;
 if(pilotMode!=PilotMode::Route||!routing()||car.speed>2.6||signalClock+10.<queueCourtesyUntil)
  queueCourtesyUntil=-1.;
 else if(driverWaiting>=9.&&pilotYielding)queueCourtesyUntil=signalClock+6.;
 for(int j=0;j<38;j++){grants[j]={};intents[j].active=false;}
 int vehicles=FMath::Min(traffic.Num(),driverSlot);
 for(int j=0;j<vehicles;j++){
  const auto& m=traffic[j];if(!m.live)continue;
  intents[j].set(footprint(m),m.z,m.speed,&m.path,m.along);
  // Keep predicting the waiting approach at vehicle conflicts. Erasing
  // it as soon as a driver stopped dropped the reservation, making both
  // vehicles inch into a gap that no longer fit either turning circle.
  bool vehicleWait=m.waitFor>0||m.waitFor==-5||m.waitFor==-7||m.waitFor==-4;
  if(m.easeBack>0.||m.yieldUntil>signalClock||(m.stationary>1.4&&!vehicleWait))intents[j].end=0.;
 }
 if(!car.walking&&!riding&&!withBus){
  auto& player=intents[driverSlot];
  bool controlled=routing()&&pilotMode==PilotMode::Route;
  player.set(personalSpace(here(),P(cos(car.heading),sin(car.heading))),lastZ-.137,car.speed,controlled?&gps:nullptr,gpsS);
  if(driverWaiting>1.4&&(!controlled||!pilotYielding))player.end=0.;
  if(controlled&&driverWaiting>4.2&&pilotYielding){
   for(int j=0;j<vehicles;j++){
    if(traffic[j].stationary<3.||traffic[j].waitFor<=0||!SeoulFlow::stackedBehind(player,intents[j]))continue;
    // Let the actual lead car and the cross traffic resolve their
    // priority. Recheck the queue every time reservations are rebuilt.
    player.end=0.;queueCourtesyUntil=-1.;break;
   }
  }
  // At a blocked merge the occupied vehicle and its future lane
  // compete for two different spaces. Give the waiting turn a short
  // window only if the complete turning car fits past the stopped one.
  // Keep the stopped car in the collision scene and reserve its full body.
  if(controlled){
   // Read the outgoing tangent on the travelled route. At an acute
   // turn it differs appreciably from today's heading and from the
   // unsmoothed intersection node. Reserve only the oncoming lane.
   if(player.end>.01){
    auto cue=std::lower_bound(gps.cues.begin(),gps.cues.end(),gpsS-6.,
     [](const auto& c,double s){return c.s<s;});
    for(;cue!=gps.cues.end()&&cue->s<=gpsS+23.;++cue){
     if(cue->angle<1.85||cue->angle>2.2||cue->s+9.>=gps.length())continue;
     const auto gate=gps.at(cue->s),exitPose=gps.at(cue->s+7.5);
     if(exitPose.id<0)continue;
     const auto& lane=network.links[exitPose.id];
     if(lane.flags&(8|SeoulRoads::Network::gradedFlag|SeoulRoads::Network::coveredFlag|SeoulRoads::Network::busOnlyFlag))continue;
     auto tangent=gps.heading(cue->s+7.5);
     for(int j=0;j<vehicles;j++){
      auto& forecast=intents[j];double space=0.;
      if(!SeoulFlow::sweptExit(forecast,gate.p,tangent,gate.z,lane.width,
         cue->angle,cue->s-gpsS,player.shape.length,space))continue;
      const auto& motor=traffic[j];
      auto pose=motor.path.at(motor.along+space);
      if(pose.id<0||network.links[pose.id].way!=lane.way)continue;
      grants[j].set(space,driverSlot);
      forecast.end=FMath::Min(forecast.end,space);
      if(measureCosts&&forecast.speed>.28&&space<2.)
       UE_LOG(LogTemp,Display,TEXT("PILOT_EXIT edge=%d slot=%d approach=%.2f room=%.3f"),exitPose.id,j,cue->s-gpsS,space);
     }
    }
   }
   compactJunction(vehicles,preceding);
   permitLaneExit(vehicles,preceding);
   if(player.end>.01){releaseDriverCycle(vehicles,preceding);requestTurningRoom(vehicles);}
  }
  if(player.speed<=.23)for(int j=0;j<vehicles;j++){
   auto& forecast=intents[j];double stop=0.;
   if(!SeoulFlow::waitOutsideBend(forecast,player,traffic[j].path,traffic[j].along,stop))continue;
   grants[j].set(stop,driverSlot);
   // Claim the waiting position, never the full crossing a vehicle
   // just agreed to leave clear. Its actual body always stays present.
   forecast.end=FMath::Min(forecast.end,stop);
  }
  if(controlled&&driverWaiting>5.&&pilotYielding){
   for(int j=0;j<vehicles;j++){
    auto& m=traffic[j];
    if(!m.live||m.waitFor!=-5||m.stationary<4.5||m.easeBack>0.||m.speed>.05||
        signalClock-m.lastYield<10.||!SeoulFlow::sameSurface(m.z,player.z))continue;
    auto occupied=footprint(m);
    if((occupied.p-player.shape.p).size2()>9.4*9.4)continue;
    // A rolling car needs no courtesy pause. If the same two stopped
    // cars hold each other's future path, let one go first while the
    // other stays put. Physical, crossing and light checks remain active.
    // At a skew crossing both drivers can have a physically clear
    // exit but each claims the same future space. A safely held car
    // then gives the other the first turn, even when not parallel.
    const bool paired=preceding==j&&(SeoulFlow::parallelWait(player,intents[j],driverWaiting,m.stationary)||
     (driverWaiting>9.&&m.stationary>8.&&occupied.gap(player.shape)>.28&&roomBeside(occupied)));
    // A lane-centre forecast alone cannot relax clearance. Check the
    // actual steering sweep if the nominal path lacks 25 cm of space.
    if(!SeoulFlow::canPass(occupied,player,.25)&&!(paired&&roomBeside(occupied)))continue;
    if(!paired&&SeoulFlow::canPass(player.shape,intents[j],.27))continue;
    if(!paired&&driverWaiting>12.&&closeQueueGap(j,vehicles,player))continue;
    m.lastYield=signalClock;m.yieldUntil=signalClock+8.;
    intents[j].end=0.;
   }
  }
 }
 if(service>=0){
  auto& bus=intents[coachSlot];
  bus.set({xy(busP),xy(busU),5.38,1.33},busZ,trip.velocity,nullptr,0.);
  auto& currentLine=lines[service];
  bus.end=FMath::Min(bus.end,currentLine.path.length()-trip.along);
  for(int i=1;i<bus.N;i++)bus.future[i]=xy(currentLine.at(trip.along+i*bus.step));
  bus.orient();
  // At a stop or a red light reserve only the occupied bus. Keep
  // predicting its turn when a crossing vehicle prevents departure,
  // so neither driver rolls into the space needed by the other's tail.
  const bool waitingForTraffic=coachBlock>=0||coachBlock==-5||coachBlock==-3;
  if(passingCoach(coachPassing)||(coachWaiting>1.4&&(trip.stopped()||!waitingForTraffic)))bus.end=0.;
 }
 releaseCoachCycle(vehicles);
 for(int j=0;j<vehicles;j++)if(traffic[j].waitFor>j+1&&traffic[j].stationary>=4.8)releaseGridlock(j,vehicles);
 for(int j=0;j<vehicles;j++){
  const auto& m=traffic[j];if(!m.live||m.stationary<3.8||m.yieldUntil>signalClock)continue;
  if(m.waitFor==-9)releaseLanding(traffic[j]);
  else if(m.waitFor>j+1&&m.waitFor<=vehicles)releaseMerge(j,m.waitFor-1);
  else if(m.waitFor==-5&&pilotMode==PilotMode::Route)releaseMerge(j,driverSlot);
  else if(m.waitFor==-4||m.waitFor==-7)releaseMerge(j,coachSlot);
 }
 // A split junction has several road nodes carrying the same signal
 // group. Keep new traffic behind its own bar until the earlier phase
 // clears. Never reserve the future path through an arriving car.
 SeoulFlow::JunctionWindow openings[38];
 for(int j=0;j<vehicles;++j)if(intents[j].active)
  openings[j].observe(network,traffic[j].path,traffic[j].along,intents[j],false,SeoulRoads::MotorStop);
 if(intents[driverSlot].active&&routing()&&pilotMode==PilotMode::Route)
  openings[driverSlot].observe(network,gps,gpsS,intents[driverSlot],false,SeoulRoads::DriverStop);
 if(intents[coachSlot].active&&service>=0)
  openings[coachSlot].observe(network,lines[service].path,trip.along,intents[coachSlot],true);
 if(service>=0&&intents[coachSlot].active&&openings[coachSlot].entry.group<0&&
    !trip.stopped()&&(coachWaiting<3.||coachBlock>=0)&&coachPassing<0){
  for(int j=0;j<vehicles;j++){
   if(openings[j].entry.group>=0||openings[j].occupied.group>=0||traffic[j].easeBack>0.)continue;
   double stop=SeoulFlow::oncomingCoach(intents[coachSlot],intents[j],coachWaiting>=3.);
   if(stop>=intents[j].end)continue;
   grants[j].set(stop,coachSlot);
   intents[j].end=stop;
  }
 }
 for(int j=0;j<38;++j){
  auto& arriving=intents[j];const auto& entry=openings[j].entry;
  if(!arriving.active||entry.group<0)continue;
  for(int k=0;k<38;++k){
   // An occupied exit crossing can outlast the ordinary hold.
   // For other queues keep using the physical collision guards.
   const double stoppedFor=k<vehicles?traffic[k].stationary:k==driverSlot?driverWaiting:coachWaiting;
   if(j==k||!intents[k].active)continue;
   if(j<vehicles&&k<vehicles&&clearedInQueue(j,k))continue;
   auto seenPassage=openings[k].occupied;
   if(k==driverSlot&&pilotMode!=PilotMode::Route)
    seenPassage=SeoulFlow::insideByPosition(network,entry.group,intents[k]);
   if(!SeoulFlow::holdForCrossTraffic(arriving,entry,intents[k],seenPassage))continue;
   if(!SeoulFlow::preservePassage(network,seenPassage,intents[k],k<vehicles?traffic[k].waitFor:0,stoppedFor)){
    // A queue may still be occupying the actual lane after its light
    // changes. Do not send another motor into this occupied part of
    // the junction. Ignore queues on parallel or diverging approaches.
    if(j>=vehicles||k>=vehicles||traffic[k].waitFor<=0||traffic[k].waitFor==j+1||
       !seenPassage.inside||entry.toLine>15.)continue;
    auto& route=traffic[j].path;
    double from=traffic[j].along+entry.toLine;
    auto near=route.nearest(intents[k].shape.p,from,from+19.);
    if(near.id<0||near.score>2.8*2.8)continue;
   }
   if(k<vehicles&&j==driverSlot&&routing()&&pilotMode==PilotMode::Route&&
      SeoulFlow::rearBeyondRoute(arriving,gps,gpsS,intents[k],traffic[k].waitFor,stoppedFor))continue;
   grants[j].set(entry.toLine,k);
   arriving.end=FMath::Min(arriving.end,entry.toLine);
   break;
  }
 }
 for(int j=0;j<38;j++){
  auto& earlier=intents[j];if(!earlier.active)continue;
  for(int k=j+1;k<38;k++){
   auto& second=intents[k];if(!second.active)continue;
   if(k==driverSlot&&holdsForMotor(j))continue;
   if(k<driverSlot&&(motorHasTurn(j,k)||motorHasTurn(k,j)||
      clearedInQueue(j,k)||clearedInQueue(k,j)))continue;
   // An unsignalised side street can face a continuous queue on the
   // main road. Let a stopped driver in at walking pace when a follower
   // still has room to brake. Do not stop anyone already crossing.
   if(k<driverSlot&&openings[j].entry.group<0&&openings[k].entry.group<0&&
      openings[j].occupied.group<0&&openings[k].occupied.group<0){
    auto waitingToMerge=[&](int prioritySlot,int secondSlot){
     auto& motor=traffic[prioritySlot];
     if(motor.stationary<12.||motor.waitFor!=secondSlot+1||
        traffic[secondSlot].stationary>=motor.stationary)return false;
     double delay=0.;
     if(!SeoulFlow::leaveGap(intents[prioritySlot],intents[secondSlot],delay))return false;
     grants[secondSlot].set(delay,prioritySlot);
     intents[secondSlot].end=FMath::Min(intents[secondSlot].end,delay);
     return true;
    };
    // Keep both real bodies in the pairwise swing and reservation tests.
    if(!waitingToMerge(j,k))waitingToMerge(k,j);
   }
   if(k==driverSlot&&queueCourtesyUntil>signalClock&&pilotMode==PilotMode::Route&&
       openings[driverSlot].entry.group<0&&openings[driverSlot].occupied.group<0&&
       openings[j].occupied.group<0){
    double extraGap=0.;
    if(SeoulFlow::leaveGap(second,earlier,extraGap)){
     grants[j].set(extraGap,k);
     earlier.end=FMath::Min(earlier.end,extraGap);
    }
   }
   if(k<driverSlot||(k==driverSlot&&pilotMode==PilotMode::Route)){
    double space=0.;
    if(SeoulFlow::adjacentSwing(earlier,second,space)){
     grants[k].set(space,j);continue;
    }
    if(SeoulFlow::adjacentSwing(second,earlier,space)){
     grants[j].set(space,k);continue;
    }
   }
   // A double turn can pinch the two commuter streams even when the
   // player is still waiting several places back in the queue.
   if(k<driverSlot||(k==driverSlot&&pilotMode==PilotMode::Route)){
    double space=0.;
    if((k==driverSlot&&SeoulFlow::narrowTurn(second,earlier,space))||SeoulFlow::staggerTurn(second,earlier,space)){
     grants[j].set(space,k);
     continue;
    }
    if((k==driverSlot&&SeoulFlow::narrowTurn(earlier,second,space))||SeoulFlow::staggerTurn(earlier,second,space)){
     grants[k].set(space,j);
     continue;
    }
   }
   SeoulFlow::reserve(j,earlier,grants[j],k,second,grants[k]);
  }
 }
}
// Time per phase is sampled only when -PilotCosts is requested.
bool measureCosts=false;
double timings[12]{};
double timingStart()const{return measureCosts?FPlatformTime::Seconds():0.;}
void timingMark(int index,double& t){
 if(!measureCosts)return;
 double now=FPlatformTime::Seconds();timings[index]+=now-t;t=now;
}
void showCosts(){
 if(!measureCosts)return;
 UE_LOG(LogTemp,Display,TEXT("PILOT_COST steer=%.3f drive=%.3f load=%.3f traffic=%.3f walk=%.3f setup=%.3f transit=%.3f spawn=%.3f yield=%.3f motors=%.3f"),
  timings[0],timings[1],timings[2],timings[3],timings[4],timings[5],timings[6],timings[7],timings[8],timings[9]);
 for(auto& value:timings)value=0.;
}
