// Reproducible, paired road-level cameras and wheel-height probes for
// the two intersecting ways. Does not move vehicles between the levels.
bool gyoActive=false,gyoReview=false,previousGyo=false;
struct GyoFace{V a,c,d;P u,v;double det;int material;};
TArray<GyoFace> gyoFaces;
int gyoMaskCount=0,gyoMaskFailures=0,gyoTiles=0;
void gyoPavement(Builder& b,FIntPoint key){
 // Ray test the faces that actually reach the renderer. A surface
 // lookup alone cannot detect an old mesh protruding into the lane.
 // The link shared at y=6000 has asphalt from both adjacent tiles.
 // Keep the same mesh coordinates and evaluate the assembled pavement.
 if(!gyoReview||key.X!=-6||(key.Y!=5&&key.Y!=6))return;
 int sectionBit=key.Y==5?1:2;
 if(gyoTiles&sectionBit)return;
 gyoTiles|=sectionBit;
 for(int id:{int(GroundField),int(Boulevard),int(Cement),int(Ground),int(Concrete),int(Road),int(Park)}){
  const auto& part=b.parts[id];
  const auto& indices=part.ProcIndexBuffer;
  auto point=[&](int k){return b.base+part.ProcVertexBuffer[indices[k]].Position*.01;};
  for(int i=0;i<indices.Num();i+=3){
   const V a=point(i);
   if(a.X< -5532.||a.X> -5400.||a.Y<5860.||a.Y>6060.)continue;
   const V c=point(i+1),d=point(i+2);
   const P u(c.X-a.X,c.Y-a.Y),v(d.X-a.X,d.Y-a.Y);
   const double det=cross(u,v);
   if(FMath::Abs(det)<1.e-8)continue;
   gyoFaces.Add({a,c,d,u,v,det,id});
  }
 }
 if(gyoTiles!=3)return;
 double worst=0.;
 int blocked=0,unsupported=0;
 for(int k:{224034,224035,224036}){
  const auto& l=network.links[k];P dir=pt(network.dir(k)),side(-dir.Y,dir.X);
  for(double t=.3;t<l.len;t+=.6)for(int slot=0;slot<l.lanes;++slot)for(double track:{-.74,0.,.74}){
   P p=pt(network.nodes[l.a].p)+dir*t+side*((slot+.5)*l.width/l.lanes-.5*l.width+track);
   const double ref=terrain(p)+.137;
   int mat=-1;double maximum=-1.e6;V tip(0.,0.,0.);
   for(const auto& tri:gyoFaces){
    P r(p.X-tri.a.X,p.Y-tri.a.Y);
    double f=cross(r,tri.v)/tri.det;
    if(f<-.00001||f>1.00001)continue;
    double g=cross(tri.u,r)/tri.det;
    if(g<-.00001||f+g>1.00001)continue;
    double z=tri.a.Z*(1.-f-g)+tri.c.Z*f+tri.d.Z*g;
    if(z<ref+3.55&&z>maximum){maximum=z;mat=tri.material;tip=tri.a;}
   }
   gyoMaskCount++;
   double diff=maximum-ref;
   if(diff<=.074&&diff>=-.087)continue;
   if(gyoMaskFailures++<12||diff>0.){
    P q=underGyo(p);
    UE_LOG(LogTemp,Display,TEXT("GYO_MASK sample=%d %.2f %.2f local=%.2f %.2f dz=%.3f mat=%d triangle=%.2f %.2f %.2f"),k,p.X,p.Y,q.X,q.Y,diff,mat,tip.X,tip.Y,tip.Z);
   }
   if(diff>0.)blocked++;else unsupported++;
   if(mat>=0)worst=FMath::Max(worst,FMath::Abs(diff));
  }
 }
 gyoFaces.Empty();
 UE_LOG(LogTemp,Display,TEXT("GYO_MESH samples=%d protrusions=%d depressions=%d worst=%.3f"),gyoMaskCount,blocked,unsupported,worst);
}
bool gyoBanks(){
 const P crossing(-5458.558,5981.549);
 int samples=0,failures=0;
 double least=1.e6,largest=0.;
 auto pass=[&](P p,P dir,double z,bool upper){
  car.x=p.X;car.y=p.Y;car.heading=atan2(dir.Y,dir.X);lastZ=z+.137;
  bool top=false;
  double hit=surface(p,top);
  double error=FMath::Abs(hit-lastZ);
  bool open=roadClear(p,.92,hit,top);
  if(upper)least=FMath::Min(least,hit-.137-terrain(p));
  largest=FMath::Max(largest,error);
  // The joining ramp owns the common pavement at its end station.
  // Verify the actual support, direction and datum at that shared node.
  bool rampJoin=false;
  if(!upper&&top&&error<.02&&(p-pt(network.nodes[109901].p)).Size()<.28){
   const auto joint=layerAt(p,lastZ);
   rampJoin=joint.road&&joint.road->way==931082549ULL&&network.links[688438].b==109901&&
            network.links[224035].a==109901&&dir.X>.48&&dir.Y>.86;
  }
  if(!open||(top!=upper&&!rampJoin)||error>.19){
   if(failures<8)UE_LOG(LogTemp,Display,TEXT("GYO_SAMPLE %.3f %.3f upper=%d onDeck=%d hit=%.3f z=%.3f open=%d"),p.X,p.Y,int(upper),int(top),hit,lastZ,int(open));
   ++failures;
  }
  samples++;
 };
 for(int k=223779;k<=223783;k++){
  const auto& l=network.links[k];const auto& a=network.nodes[l.a];const auto& e=network.nodes[l.b];
  P dir=pt(network.dir(k)),side(-dir.Y,dir.X);
  for(double t=.1;t<l.len;t+=.2)for(double offset:{-4.8,-1.6,1.6,4.8}){
   P p=pt(a.p)+dir*t+side*offset;
   if(FMath::Abs((p-crossing)|P(-.871578,.490257))>8.)continue;
   pass(p,dir,FMath::Lerp(a.z,e.z,t/l.len),true);
  }
 }
 for(int k:{224339,224962,223732,223733}){
  const auto& l=network.links[k];const auto& a=network.nodes[l.a];const auto& e=network.nodes[l.b];
  P dir=pt(network.dir(k)),side(-dir.Y,dir.X);
  for(double t=.1;t<l.len;t+=.2)for(int slot=0;slot<l.lanes;++slot){
   P p=pt(a.p)+dir*t+side*((slot+.5)*l.width/l.lanes-.5*l.width);
   if(FMath::Abs((p-crossing)|P(-.871578,.490257))>6.4)continue;
   pass(p,dir,FMath::Lerp(a.z,e.z,t/l.len),true);
  }
 }
 for(int k:{224035,224036}){
  const auto& l=network.links[k];P dir=pt(network.dir(k)),side(-dir.Y,dir.X);
  for(double t=.1;t<l.len;t+=.2)for(int slot=0;slot<l.lanes;++slot){
   P p=pt(network.nodes[l.a].p)+dir*t+side*((slot+.5)*l.width/l.lanes-.5*l.width);
   pass(p,dir,terrain(p),false);
  }
 }
 if(gyoActive){
  const int before=failures;
  int forkPoses=0;double peakSlip=0.;
  for(int i=0;i<8;i++){
   const auto& a=SeoulGyo::entry[i];
   const auto& e=SeoulGyo::entry[i+1];
   const P origin(a.x,a.y),delta(e.x-a.x,e.y-a.y),dir=delta.GetSafeNormal();
   for(double s=.05;s<delta.Size();s+=.10){
    P p=origin+dir*s;
    double z=FMath::Lerp(a.z,e.z,s/delta.Size())+.137;
    car.x=p.X;car.y=p.Y;car.heading=atan2(dir.Y,dir.X);lastZ=z;
    bool onDeck=false;
    double wheelZ=surface(p,onDeck);
    double error=FMath::Abs(wheelZ-z);
    const bool open=roadClear(p,.92,wheelZ,onDeck);
    if(!open||error>.19){
     if(failures-before<7)UE_LOG(LogTemp,Display,TEXT("GYO_FORK_SAMPLE link=%d s=%.2f xy=%.2f,%.2f dz=%.3f open=%d"),i,s,p.X,p.Y,wheelZ-z,int(open));
     ++failures;
    }
    ++forkPoses;peakSlip=FMath::Max(peakSlip,error);
   }
  }
  UE_LOG(LogTemp,Display,TEXT("GYO_FORK samples=%d failed=%d maxError=%.3f"),forkPoses,failures-before,peakSlip);
  samples+=forkPoses;largest=FMath::Max(largest,peakSlip);
 }
 UE_LOG(LogTemp,Display,TEXT("GYO_RESULT samples=%d failed=%d separation=%.3f maxError=%.3f"),samples,failures,least,largest);
 return previousGyo||(gyoActive&&samples>1800&&failures==0&&least>=5.75);
}
void gyoTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 const P centre(-5458.558,5981.549),lower(.49025696,.87157795),across(-.78574561,.61854979);
 const auto portal=centre-lower*46.;
 const auto bridge=centre-across*32.;
 if(!stage){
  if(!jump(portal,0)){UE_LOG(LogTemp,Error,TEXT("GYO_UNAVAILABLE"));stage=9;FPlatformMisc::RequestExit(false);return;}
  hide=true;first=false;aerial=false;car.walking=false;
  illuminate(0);
  bool clear=gyoBanks();
  car.x=portal.X;car.y=portal.Y;car.heading=atan2(lower.Y,lower.X);lastZ=terrain(portal)+.137;
  camera(0);owner->CarBody->SetVisibility(false,true);
  stage=1;shot=0;clock=0.;
  if(!clear)UE_LOG(LogTemp,Error,TEXT("GYO_FAIL"));
 }
 if(shot>=9){
  UE_LOG(LogTemp,Display,TEXT("GYO_COMPLETE %d"),shot);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const P eyes[]={portal,centre-lower*16.,centre+lower*3.,bridge,centre-across*6.,centre+P(-64.,-64.),
                 P(-5457.62,6046.78),P(-5462.06,6028.27),P(-5513.,6048.)};
 const P place=eyes[shot];
 double z=terrain(place)+(shot==5?48.:shot>=3?8.13:2.14);
 V eye=pos(place,z),aim=pos(place+(shot>=3?across:lower)*42.,z-(shot==4?2.3:.47));
 if(shot==5)aim=pos(centre,-30.);
 if(shot>=6){
  // South approach, driver's view of the join and a view across the
  // bridge landing. Fixed world heights also show a missing ramp.
  static const double eyeZ[]={-27.46,-25.85,16.};
  eye=pos(place,eyeZ[shot-6]);
  const P destinations[]={P(-5461.87,6026.),P(-5439.12,5995.),P(-5453.23,6006.5)};
  aim=pos(destinations[shot-6],shot==8?-27.:shot==7?-24.6:-26.17);
 }
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());
 owner->Eye->SetFieldOfView(shot==5?65.f:81.f);
 clock+=dt;
 if(clock<(shot==0?.8:.45))return;
 shutter(review/FString::Printf(TEXT("Bridge-%d.png"),shot));++shot;clock=0.;
}
