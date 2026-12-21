// Platform activity follows boarding demand. A passenger is never a recorded person.
Local awaiting[16];
int waitingSite[16]{},waitingSlot[16]{};
int waitingCount=0;
P queueEye=P(1.e8,1.e8);
double queueClock=0.;
int queueHour=-1;
void clearLine(){
 for(auto& q:awaiting)if(q.mesh){q.live=false;q.visible(false);}
 waitingCount=0;queueClock=0;queueHour=-1;
}
void platformLife(double dt){
 if(!year25||map||aerial||onTrain||onBoat||atVenue()){
  if(waitingCount)clearLine();
  return;
 }
 queueClock-=dt;
 if(queueClock<=0||moment!=queueHour||(here()-queueEye).SizeSquared()>36.){
  queueClock=.68;queueHour=moment;queueEye=here();
  bool taken[16]{};
  for(auto& marker:localStops){
   if((marker.centre-here()).SizeSquared()>83.*83.)continue;
   int boarding=stopFlow(marker.code,moment,0);
   // 3.5 minutes of the average hour, with a finite foreground actor budget.
   int wanted=FMath::Clamp(FMath::RoundToInt(boarding*3.5/60.),0,marker.roof?6:3);
   int accepted=0;
   for(int place=0;place<9&&accepted<wanted;place++){
    double along[]={-.71,.18,1.04,-2.62,2.71,-3.54,3.67,-4.53,4.49};
    double x=along[place];
    if(!marker.roof&&place<3)continue;
    P p=marker.centre+marker.axis*x+marker.normal*(.765+.063*((place+marker.code)%3));
    auto* tile=tiles.Find(cell(p));
    if(marker.island?!withinRefuge(p,marker,-.31):(inReservation(p)||!clearOfTraffic(p)))continue;
    if(!tile||(!marker.island&&!pulseClear(*tile,p,.185))||!free(p,.301)||hitsDock(p,.31)||busBlock(p,.35)||
       (p-here()).SizeSquared()<.81||FMath::Abs(terrain(p)+(marker.island?.29:.12)-marker.level)>.34)continue;
    if(service>=0&&((p-lines[service].landing(lines[service].a)).Size()<(extraBoarder?1.74:1.12)||
       (rider.mesh->IsVisible()&&(p-rider.p).Size()<.69)))continue;
    bool near=false;
    for(int j=0;j<16;j++)if(taken[j]&&(awaiting[j].p-p).Size()<.74)near=true;
    if(near)continue;
    int chosen=-1;
    for(int j=0;j<16;j++)if(!taken[j]&&awaiting[j].live&&waitingSite[j]==marker.code&&waitingSlot[j]==place){chosen=j;break;}
    for(int pass=0;pass<2&&chosen<0;pass++)for(int k=0;k<16;k++){
     int j=(k+marker.code+place*5)%16;
     if(service>=0&&(awaiting[j].outfit==rider.outfit||awaiting[j].outfit==companion.outfit))continue;
     if(pass==0){
      int model=personModel(awaiting[j]);
      if(service>=0&&(model==personModel(rider)||(extraBoarder&&model==personModel(companion))))continue;
      bool repeat=false;
      for(int z=0;z<16;z++)if(taken[z]&&waitingSite[z]==marker.code&&model==personModel(awaiting[z]))repeat=true;
      if(repeat)continue;
     }
     if(!taken[j]&&!awaiting[j].live){chosen=j;break;}
    }
    if(chosen<0)break;
    auto& person=awaiting[chosen];
    if(!person.live)person.delay=0.;
    person.p=p;person.live=true;person.visible(true);
    person.axis=marker.normal;person.yaw=atan2(marker.normal.Y,marker.normal.X)+.105*(2-(place*7+marker.code)%5);
    waitingSite[chosen]=marker.code;waitingSlot[chosen]=place;taken[chosen]=true;
    ++accepted;
   }
  }
  waitingCount=0;
  for(int i=0;i<16;i++)if(!taken[i]){
   if(awaiting[i].live){awaiting[i].visible(false);awaiting[i].live=false;}
  }else ++waitingCount;
 }
 if(fastDuty||pilotFleet)return;
 for(int i=0;i<16;i++){
  auto& q=awaiting[i];if(!q.live)continue;
  q.delay-=dt;
  if(q.delay>0)continue;
  double d=(q.p-here()).Size();
  q.delay=d<16.?.058:d<35.?.139:.33;
  double turn=.12*sin(animationTime*.91+i);
  if(service>=0&&!riding&&(q.p-busP).Size()<28.){
   P ray=busP-q.p;
   turn=FMath::Clamp(FMath::UnwindRadians(atan2(ray.Y,ray.X)-q.yaw),-.48,.48);
  }
  q.phase=animationTime*.54+i*.27;
  pose(q,false);
  double level=platformFloor(q.p,pavementLevel(q.p)+.007);
  q.mesh->SetWorldLocationAndRotation(pos(q.p,level)*100.,FRotator(0.,FMath::RadiansToDegrees(q.yaw+turn),0.));
 }
}
int nearestBoard(double distance)const{
 int id=-1;
 for(const auto& m:localStops){
  double d=(m.centre-here()).Size();
  if(d<distance){id=m.code;distance=d;}
 }
 return id;
}

bool commute(int district){
 if(district<0||district>=25)return false;
 if(!year25)pulseHour(3056);
 int chosen=-1,peak=-1;
 for(int i=0;i<lines.Num();i++){
  const auto& item=lines[i];if(!item.passenger()||item.origin!=district)continue;
  const int* index=statsByNode.Find(item.from);
  if(!index||stopStats[*index].gu!=district)continue;
  int flowNow=stopFlow(*index,moment,0);
  int trafficLevel=routeCount(item.from,item.line,moment);
  if(trafficLevel<0)continue;
  int merit=flowNow*2+trafficLevel+(item.next>=0?12:0)+(trafficLevel>0?10000:0);
  if(merit>peak){peak=merit;chosen=i;}
 }
 if(chosen<0||!waitBus(chosen))return false;

 const auto& bus=lines[chosen];
 P u=bus.axis(bus.a),v(-u.Y,u.X);
 P entry=bus.landing(bus.a);
 // Give the player a view down the curb with room to approach the front doors.
 for(double offset:{3.73,3.11,2.48,1.87}){
  P eye=entry+u*offset+v*.48;
  if(!free(eye,.29)||hitsDock(eye,.32)||!free((entry+eye)*.5,.29))continue;
  sit(eye,-u*.985-v*.183);break;
 }
 headView=true;tilt=-.082;
 camera(0);clearLine();platformLife(.05);
 return true;
}
