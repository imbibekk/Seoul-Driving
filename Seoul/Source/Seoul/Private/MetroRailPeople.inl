// The lead coaches carry a group of locals. Two of them use the open doors at each intermediate dwell.
TArray<Local> passengers;
UProceduralMeshComponent* trainSign=nullptr;
int destinationKey=-1;
double lastRailPose=0;
void idleRail(){
 for(auto& actor:passengers)actor.mesh->SetVisibility(false);
 if(trainSign){trainSign->DestroyComponent();trainSign=nullptr;destinationKey=-1;}
}
void travellers(const Track& r,UProceduralMeshComponent* lead,double dt){
 if(passengers.IsEmpty()){
  for(int j=0;j<22;j++){
   Local& actor=passengers.Add_GetRef(walkers[(5+7*j)%30]);
   auto* m=NewObject<UProceduralMeshComponent>(owner);m->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   m->SetCanEverAffectNavigation(false);
   for(int i=0;i<2;i++)m->SetMaterial(i,actor.mesh->GetMaterial(i));
   actor.mesh=m;m->RegisterComponent();actor.blend=0;pose(actor,true);
  }
 }
 auto& q=riderInfo;int way=q.heading;
 int key=stockLine*2+(way==1?0:1);
 if(key!=destinationKey){
  idleRail();destinationKey=key;
  Builder b(V::ZeroVector);
  const Sign& sign=r.stations[way>0?r.last():0].name;
  words(b,sign,P(9.791,0),P(0,1),3.48,2.17,.335,0xffb644);
  words(b,sign,P(-7.419,0),P(0,1),3.344,1.25,.245,0xffbd58);
  for(int side:{-1,1})words(b,sign,P(4.32,side*1.573),P(-side,0),3.397,1.35,.199,0xf4bb51);
  trainSign=b.finish(owner,false);
 }
 trainSign->SetWorldTransform(lead->GetComponentTransform());
 double nearest=1.e9,platform=0;
 int stopIndex=0;
 for(int i=0;i<r.stations.Num();i++){
  double d=FMath::Abs(q.s-r.stations[i].s);
  if(d<nearest){nearest=d;platform=r.stations[i].s;stopIndex=i;}
 }
 animationTime+=dt;lastRailPose+=dt;
 bool refresh=lastRailPose>.076;
 if(refresh)lastRailPose=0;
 for(int i=0;i<passengers.Num();i++){
  Local& actor=passengers[i];
  if(i>=8&&nearest>145.){actor.mesh->SetVisibility(false);continue;}
  bool exchange=i==6||i==7;
  V foot;double angle=0,walk=0;
  if(i<8){
   const double x[]={2.96,-1.23,-3.06,-5.51,1.19,-4.67,2.14,-2.14};
   const double y[]={-.645,.59,-.614,.61,-.625,.52,.43,.36};
   const double yaw[]={117.,-57.,11.,-92.,68.,-107.,90.,-90.};
   auto tr=lead->GetComponentTransform();
   V pt(x[i],y[i],1.475);angle=yaw[i];
   if(exchange){
    // The departing passenger changes places with a waiting one at successive platforms.
    bool board=((stopIndex+i)%2==1);
    double when=way*(q.s-platform)<-.01?-1.:8.;
    if(q.stopAge>=0)when=q.stopAge;
    double u=FMath::Clamp((when-(board?1.89:1.35))/2.55,0.,1.);
    double amount=board?1.-u:u;
    if(amount>.99&&nearest>.1){
     if(nearest>122.){actor.mesh->SetVisibility(false);continue;}
     double s=ElevatedRail::centre(platform,way,0)+x[i]*way;
     foot=r.point(s,way*5.93,1.502);angle=(r.dir(s)*way).Rotation().Yaw+(board?-90.:90.);
    }else{
     pt.Y+=amount*3.19;
     foot=tr.TransformPosition(pt*100.)*.01;
     angle=tr.Rotator().Yaw+(board?-90.:90.);
     walk=FMath::Min(1.,FMath::Min(u,1.-u)*11.);
    }
   }else{foot=tr.TransformPosition(pt*100.)*.01;angle+=tr.Rotator().Yaw;}
  }else{
   int k=i-8;double side=k<9?way:-way;
   double distance=60.-(k%9)*12.7+3.4*sin(k*15.2+stopIndex*7.);
   double at=platform+way*distance;
   foot=r.point(at,side*(6.28+.31*((k+stopIndex)%4)),1.503);
   angle=(r.dir(at)*side).Rotation().Yaw-90.+sin(i*21.)*27.;
  }
  actor.p=P(foot.X,foot.Y);actor.yaw=FMath::DegreesToRadians(angle);
  if(refresh||!actor.mesh->IsVisible()||walk>0||actor.blend>0){
   actor.blend=walk;actor.phase=FMath::Fmod(actor.phase+dt*.972*walk,1.);pose(actor,false);
  }
  actor.mesh->SetWorldLocationAndRotation(foot*100.,FRotator(0,angle,0));actor.mesh->SetVisibility(true);
 }
}
