// Immutable, arc-length sampled street walks. Only spawn sites are spatially indexed.
// Loaded actors retain a path ID across tile unloads. Palace routes use local lines.
struct WalkKnot{P p;double s;};
struct WalkLine{int begin,end;double metres;bool circular;};
struct WalkSeed{int id;double s;P p;};
TArray<WalkLine> walks;
TArray<WalkKnot> knots;
TMap<FIntPoint,TArray<WalkSeed>> walkBins;
static FIntPoint crowdBin(P p){return FIntPoint(FMath::FloorToInt(p.X/80.),FMath::FloorToInt(p.Y/80.));}
P walkAt(int id,double s)const{
 const auto& route=walks[id];int lo=route.begin,hi=route.end;
 if(route.circular){s=std::fmod(s,route.metres);if(s<0.)s+=route.metres;}
 if(s<=0.)return knots[lo].p;
 if(s>=route.metres)return knots[hi].p;
 while(lo+1<hi){
  int m=(lo+hi)/2;
  if(knots[m].s>s)hi=m;else lo=m;
 }
 return FMath::Lerp(knots[lo].p,knots[hi].p,(s-knots[lo].s)/(knots[hi].s-knots[lo].s));
}
bool readWalks(){
 Bytes file;if(!file.load(TEXT("walknet.bin"))||file.i()!=0x534c5731)return false;
 int count=file.i();if(count<1||count>300000)return false;
 walks.Reserve(count);knots.Reserve(file.b.Num()/8);
 for(int i=0;i<count;i++){
  int n=file.i(),start=knots.Num();if(n< -20000||n>20000||FMath::Abs(n)<2)return false;
  double length=0;
  for(int j=0;j<FMath::Abs(n);j++){
   P p=file.point();if(p.ContainsNaN()||p.GetAbsMax()>50000.)return false;
   if(j){double walkStep=(p-knots.Last().p).Size();if(walkStep<.05||walkStep>1100.)return false;length+=walkStep;}
   knots.Add({p,length});
  }
  if(length<7.||(n<0&&knots[start].p!=knots.Last().p))return false;
  walks.Add({start,knots.Num()-1,length,n<0});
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
 w.pathId=id;w.a=a;w.axis=(b-a).GetSafeNormal();w.sign=sign;w.s=along;
 w.length=id>=0?walks[id].metres:(b-a).Size();
 w.p=trackAt(w,along);w.u=facingAt(w,along);
 w.sidestep=P::ZeroVector;w.pause=0;w.stuck=0;w.blend=1.;w.velocity=w.pace;
 w.yaw=atan2(w.u.Y,w.u.X);w.live=true;w.delay=0;w.visible(true);
}
bool walkSpace(P p)const{return !hitsDock(p,.31)&&free(p,.31);}
void stepWalker(Local& w,double dt2,double range){
 // Look ahead around the bend. Pass on the right, and give way when following.
 const P centre=trackAt(w,w.s),side(-w.u.Y,w.u.X);
 bool wait=range<(car.walking&&!riding?.56:6.)&&((here()-w.p)|w.u)>0.;
 for(const auto& motor:traffic)if(motor.live&&(w.p-motor.point).SizeSquared()<5.5){wait=true;break;}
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
 double remaining=w.sign>0?w.length-w.s:w.s;
 bool ring=w.pathId>=0&&walks[w.pathId].circular;
 if(!ring)scale=FMath::Min(scale,.16+.84*FMath::SmoothStep(0.,.84,remaining));
 double desired=w.pause>0?0.:scale*w.pace;
 w.velocity+=FMath::Clamp(desired-w.velocity,-dt2*4.6,dt2*2.4);
 double s=w.s+w.sign*(w.pause>0.?0.:w.velocity*dt2);
 if(ring){if(s<0)s+=w.length;if(s>=w.length)s-=w.length;}else s=FMath::Clamp(s,0.,w.length);
 P next=trackAt(w,s);
 P displacement=side*shift-w.sidestep;
 P offset=w.sidestep+displacement*FMath::Min(1.-exp(-dt2*6.6),dt2*.94/FMath::Max(.0001,displacement.Size()));
 if(offset.SizeSquared()>.001&&!walkSpace(next+offset))offset=w.sidestep*exp(-dt2*6.);
 P proposed=next+offset;
 bool blocked=!walkSpace(proposed);
 for(const auto& q:walkers)if(q.live&& &q!=&w&&(q.p-proposed).SizeSquared()<.68*.68&&(q.p-proposed).SizeSquared()<(q.p-w.p).SizeSquared())blocked=true;
 if(car.walking&&(here()-proposed).SizeSquared()<.59*.59&&(here()-proposed).SizeSquared()<range)blocked=true;
 P travel=P::ZeroVector;
 if(!blocked){
  travel=proposed-w.p;w.s=s;w.p=proposed;w.sidestep=offset;w.u=facingAt(w,s);
  w.phase+=travel.Size()/people.clips[people.people[w.outfit].cycle].stride;
 }else w.velocity=0.;
 if((blocked||wait||scale<.01)&&w.pause<.28)w.stuck+=dt2;else w.stuck=0;
 if((!ring&&(w.sign>0?w.s>=w.length:w.s<=0.))||w.stuck>2.35+.27*(w.outfit%5)){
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
 P uv=(p-t->origin)*.1;
 int x=FMath::Clamp(int(uv.X),0,99),y=FMath::Clamp(int(uv.Y),0,99);
 double fx=uv.X-x,fy=uv.Y-y;
 auto h=[&](int i,int j){
  return riverFloor(t->origin+P((x+i)*10.,(y+j)*10.),t->grid[x+i+101*(y+j)]);
 };
 double level=h(0,0)*(1.-FMath::Max(fx,fy))+h(1,1)*FMath::Min(fx,fy)+FMath::Abs(fx-fy)*(fx>=fy?h(1,0):h(0,1));
 double lift=raised(p);
 return lift>0?terrain(p)+lift+.137:level;
}
