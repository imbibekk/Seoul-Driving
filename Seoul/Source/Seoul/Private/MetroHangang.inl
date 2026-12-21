// Schedule replay is independent of the historical rail clock and the live data feed.
// The 3D launch is the player's own boat. The map uses simulated course geometry.
struct Landing {
 int route=-1,ordinal=-1,bus=-1,stop=-1;
 P point=P::ZeroVector;
 double along=0.;
 TArray<P> segment;
};
Landing ferryPiers[HangangSchedule::count];
HangangSchedule::Journey ferry;
bool ferryMap=false,ferryMoving=false,ferryArrived=false;
double ferryMinute=0.;
const TCHAR* pierName(int i)const{
 static const TCHAR* labels[]={TEXT("Magok"),TEXT("Mangwon"),TEXT("Yeouido"),TEXT("Apgujeong"),TEXT("Oksu"),TEXT("Seoul Forest"),TEXT("Ttukseom"),TEXT("Jamsil")};
 return labels[i];
}
int pierFor(int node)const{
 for(int i=0;i<HangangSchedule::count;i++)if(HangangSchedule::nodes[i]==node)return i;
 return -1;
}
bool readHangang(){
 for(int i=0;i<busSheets.Num();i++){
  const auto& card=busSheets[i];
  for(int j=0;j<card.calls.Num();j++){
   const auto& stop=card.calls[j];if(!stop.terminal())continue;
   int k=pierFor(stop.node);if(k<0)return false;
   auto& pier=ferryPiers[k];
   if(pier.route>=0&&(pier.point-stop.point).Size()>1.)return false;
   pier.route=i;pier.ordinal=j;pier.point=stop.point;
  }
 }
 for(int k=0;k<HangangSchedule::count;k++){
  auto& pier=ferryPiers[k];
  if(pier.route<0)return false;
  pier.along=nearestHan(pier.point);
  if((k&&pier.along<=ferryPiers[k-1].along)||!channelGap(atHan(pier.along)))return false;
  if(k){
   auto& previous=ferryPiers[k-1];
   previous.segment.Add(previous.point);
   for(double d=previous.along;d<pier.along;d+=110.)previous.segment.Add(atHan(d));
   previous.segment.Add(atHan(pier.along));previous.segment.Add(pier.point);
  }
  // This is a straight-line proximity lookup, not a surveyed pedestrian route.
  double best=700.;
  for(int i=0;i<busSheets.Num();i++){
   const auto& calls=busSheets[i].calls;
   for(int j=0;j<calls.Num();j++){
    const auto& candidate=calls[j];
    if(!candidate.street())continue;
    double d=(pier.point-candidate.point).Size();
    if(d<best||(d==best&&pier.bus>=0&&candidate.leg>=0&&busSheets[pier.bus].calls[pier.stop].leg<0)){
     best=d;pier.bus=i;pier.stop=j;
    }
   }
  }
  if(pier.bus<0)return false;
 }
 return true;
}
const BusCall& pierBus(int k)const{return busSheets[ferryPiers[k].bus].calls[ferryPiers[k].stop];}
int focusPier()const{return ferryArrived?ferry.to:ferry.from;}
void restartFerry(){
 ferryMoving=ferryArrived=false;ferryMinute=ferry.depart();transitError=0.;
}
void openFerry(int node=0){
 leaveSignals();coachMap=areaMap=false;ferryMap=true;mapFactor=1.74;
 metroCentre=P(-1120.,2370.);
 ferry={};
 int pick=pierFor(node);
 if(pick>=0){ferry.from=pick;ferry.to=pick<4?7:0;}
 restartFerry();
}
void setPier(int i,bool departing){
 if(i<0||i>=HangangSchedule::count)return;
 if(departing){
  if(i==ferry.to)ferry.to=ferry.from;
  ferry.from=i;
 }else{
  if(i==ferry.from)ferry.from=ferry.to;
  ferry.to=i;
 }
 restartFerry();
}
void ferryTick(double dt,bool activate){
 if(ferryMoving){
  double minutes=ferry.finish()-ferry.depart();
  ferryMinute+=dt*minutes/FMath::Clamp(minutes*.12,3.,20.);
  if(activate||ferryMinute>=ferry.finish()){
   ferryArrived=true;ferryMoving=false;ferryMinute=ferry.finish();
  }
 }else if(activate){
  if(ferryArrived){Swap(ferry.from,ferry.to);restartFerry();}
  else ferryMoving=true;
 }
}
P ferryMarker()const{
 int k=ferry.position(ferryMinute);
 auto& foot=ferryPiers[k];
 double v=ferry.fraction(ferryMinute,k);
 if(v<=0.)return foot.point;
 auto& other=ferryPiers[k+ferry.direction()];
 if(v<.09)return FMath::Lerp(foot.point,atHan(foot.along),v/.09);
 if(v>.91)return FMath::Lerp(atHan(other.along),other.point,(v-.91)/.09);
 return atHan(FMath::Lerp(foot.along,other.along,(v-.09)/.82));
}
bool launchAtPier(int k,int way){
 if(k<0||k>=HangangSchedule::count)return false;
 int near=0;
 double d=ferryPiers[k].along;
 for(int i=1;i<15;i++)if(FMath::Abs(marks[i]-d)<FMath::Abs(marks[near]-d))near=i;
 reachIndex=near;courseWay=way;
 if(!castOff(d))return false;
 return true;
}
