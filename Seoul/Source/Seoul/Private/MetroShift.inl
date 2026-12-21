using Duty=NightShift::Step;
struct CrossingCall {double start,end;P site;};
struct Order {
 Sign venue[2];
 Route path;
 TArray<CrossingCall> calls;
 P at(double s)const{return pt(path.at(s).p);}
 double par()const{return NightShift::Work::par(path.length(),calls.Num());}
};
TArray<Order> offers;
#include "MetroDetour.inl"
NightShift::Work job;
NightShift::Ledger book;
bool dispatch=false,guiding=false,waiting=false,shiftReview=false,shiftFilm=false,parade=false;
bool recordSaved=true;
int browse=12,choice=0;
double walked=0,detour=0,cueAge=5;
int cueType=0;
Local attendant[2];
UProceduralMeshComponent* booth=nullptr;
UProceduralMeshComponent* parcel=nullptr;
FString logbook()const{return FPaths::ProjectSavedDir()/TEXT("SaveGames/SeoulCourier01.dat");}
void readBest(){
 TArray<uint8> raw;
 if(!FFileHelper::LoadFileToArray(raw,*logbook())||raw.Num()!=sizeof(book.best))return;
 FMemory::Memcpy(book.best.data(),raw.GetData(),sizeof(book.best));
 for(auto& value:book.best)if(value<0||value>100000000)value=0;
}
void saveBest(){
 if(checking)return;
 TArray<uint8> raw;raw.Append(reinterpret_cast<const uint8*>(book.best.data()),sizeof(book.best));
 auto path=logbook();IFileManager::Get().MakeDirectory(*FPaths::GetPath(path),true);
 recordSaved=FFileHelper::SaveArrayToFile(raw,*(path+TEXT(".tmp")))&&IFileManager::Get().Move(*path,*(path+TEXT(".tmp")),true);
}
int stampCount()const{int n=0;for(int k=0;k<offers.Num();k++)if(book.best[k]>0&&book.best[k]<=offers[k].par()*100.)n++;return n;}
bool loadShift(){
 owner->LetterSheet=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Seoul/Textures/MetroHangul.MetroHangul"));
 if(!owner->LetterSheet)return false;
 owner->LetterSheet->SetForceMipLevelsToBeResident(36000.f);
 Bytes f;if(!f.load(TEXT("shift.bin"))||f.i()!=0x53514631||f.i()!=NightShift::count)return false;
 for(int i=0;i<NightShift::count;i++){
  auto& order=offers.AddDefaulted_GetRef();
  for(auto& s:order.venue){
   s.p=f.point();s.axis=f.point().GetSafeNormal();s.width=f.f();s.type=f.i();int count=f.i();
   if(s.type<0||s.type>16||count<1||count>14)return false;
   for(int n=0;n<count;n++){int letter=f.i();if(letter<0||letter>=4096)return false;s.ids.Add(letter);}
  }
  int n=f.i(),m=f.i();
  if(n<2||n>300||m<0||m>2)return false;
  TArray<double> arc;
  for(int j=0;j<n;j++){
   P p=f.point();if(!fitShiftCorner(i,j,n,p))return false;
   order.path.add(xy(p),terrain(p)+.137,0);arc.Add(order.path.length());
  }
  for(int j=0;j<m;j++){
   int a=f.i();if(a<=0||a>=n-1)return false;
   P q=f.point();if(!fitShiftCall(i,a,q))return false;
   order.calls.Add({arc[a],arc[a+1],q});
  }
  if(order.path.length()<59.||order.path.length()>361.)return false;
 }
 if(f.n!=f.b.Num())return false;
 for(int k=0;k<2;k++){
  auto& worker=attendant[k];worker=walkers[k?8:2];
  auto* mesh=NewObject<UProceduralMeshComponent>(owner);
  mesh->SetCanEverAffectNavigation(false);mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  for(int j=0;j<2;j++)mesh->SetMaterial(j,worker.mesh->GetMaterial(j));
  mesh->SetVisibility(false);mesh->RegisterComponent();worker.mesh=mesh;worker.blend=0;pose(worker,true);
 }
 planned=offers;
 if(!checking)readBest();
 UE_LOG(LogTemp,Display,TEXT("SHIFT_READY %d orders"),offers.Num());return true;
}
void endJob(){
 for(auto& q:attendant)if(q.mesh)q.mesh->SetVisibility(false);
 if(booth){booth->DestroyComponent();booth=nullptr;}
 if(parcel){parcel->DestroyComponent();parcel=nullptr;}
 job={};guiding=waiting=false;walked=detour=0;
}
void layCounter(){
 auto& order=offers[job.id];Builder b(pos(order.venue[0].p,0.));
 for(int k=0;k<2;k++){
  auto& s=order.venue[k];P u=s.axis,v(u.Y,-u.X);double z=terrain(s.p)+.12;
  auto part=[&](uint32 c,double x,double y,double h,double w,double d,double height,int mat=Heritage){
   b.ink(c);b.beam(mat,s.p+u*x+v*y,u,z+h,w,d,height);
  };
  for(double x:{-.531,.531})for(double y:{1.025,1.38})part(0x2b3236,x,y,-.16,.046,.046,1.023,MetalTint);
  part(0x443724,0,1.212,.186,1.126,.423,.052);
  part(0x97623d,0,1.279,.824,1.246,.778,.057);
  for(double x:{-.409,-.21,.012,.23,.443})part(0x633b24,x,1.279,.881,.004,.773,.001);
  part(0x1b333b,0,1.394,.44,1.133,.059,.38);
  part(k?0x3fc79a:0xff933e,0,1.43,.734,1.125,.03,.036,Acrylic);
  part(0xb9c1bf,-.43,1.12,.886,.17,.128,.043,MetalTint);
  part(0x242b34,-.43,1.12,.92,.091,.058,.139);
  part(0x131a24,-.43,1.14,1.,.216,.062,.164);
  part(0x52dabc,-.43,1.175,1.02,.18,.018,.123,Acrylic);
  // Stack of takeaway cups, printed sleeves and snap lids.
  for(int c=0;c<(k?1:2);c++){
   P centre=s.p+u*(.313+.148*c)+v*(1.28+.09*c);
   auto rim=[&](int n,double r,double h){double a=2.*PI*n/16.;return pos(centre+P(r*cos(a),r*sin(a)),z+.882+h);};
   auto ring=[&](double l,double h,double r1,double r2,uint32 tint){
    b.ink(tint);
    for(int n=0;n<16;n++)b.face(Heritage,rim(n,r1,l),rim(n+1,r1,l),rim(n+1,r2,h),rim(n,r2,h));
   };
   double lift=c*.059;
   ring(0,.165+lift,.037,.056,0xf4eadb);ring(.044,.117,.043,.051,k?0x34735c:0xae5828);
   for(int j=0;j<c*5;j++)ring(.161+.012*j,.165+.012*j,.059,.059,0xd8d1c0);
   ring(.165+lift,.178+lift,.059,.056,0x342f2a);ring(.178+lift,.184+lift,.056,.001,0x282422);
  }
  words(b,s,s.p+v*1.436,u,z+.482,1.04,.199,0xffefd7);
  auto& q=attendant[k];q.p=s.p+u*.26+v*.61;q.yaw=atan2(v.Y,v.X);q.mesh->SetVisibility(true);
  q.mesh->SetWorldLocationAndRotation(pos(q.p,terrain(q.p)+.138)*100.,FRotator(0,FMath::RadiansToDegrees(q.yaw),0));
 }
 booth=b.finish(owner);
 Builder a(V::ZeroVector);
 auto kit=[&](uint32 c,double x,double y,double h,double w,double d,double rise){
  a.ink(c);a.box(Heritage,P(x,y),h,w,d,rise);
 };
 kit(0xc18c57,0,0,0,.254,.165,.289);
 kit(0x8f5732,0,0,.288,.251,.16,.018);
 for(double sign:{-1.,1.}){
  kit(0xf4e6ca,.042,sign*.084,.118,.118,.004,.145);
  for(int i=0;i<5;i++)kit(0x433b37,.043,sign*.087,.154+.019*i,i%2?.083:.063,.003,.005);
  for(double x:{-.062,.062})kit(0x945027,x,sign*.048,.302,.011,.011,.101);
  kit(0x945027,0,sign*.048,.401,.135,.011,.014);
 }
 kit(0xf29934,-.063,0,.276,.051,.176,.036);
 parcel=a.finish(owner);setParcel();
}
void setParcel(){
 if(!parcel)return;
 bool visible=job.parcel();
 parcel->SetVisibility(visible);
 if(!visible)return;
 auto& s=offers[job.id].venue[job.door()];
 P u=s.axis,v(u.Y,-u.X);
 parcel->SetWorldLocationAndRotation(pos(s.p-u*.144+v*1.596,terrain(s.p)+1.002)*100.,FRotator(0,FMath::RadiansToDegrees(atan2(u.Y,u.X)),0));
}
double counterGap()const{
 if(!job.live())return 1.e9;
 auto& s=offers[job.id].venue[job.door()];P v(s.axis.Y,-s.axis.X);
 if(((here()-s.p)|v)<1.16)return 100.;
 return (here()-s.p-v*1.36).Size();
}
void faceShop(){
 auto& s=offers[job.id].venue[job.door()];P q=s.p+P(s.axis.Y,-s.axis.X)*1.29-here();
 car.heading=atan2(q.Y,q.X);
}
void alignOrder(){
 auto& line=offers[job.id];
 P delta=line.at(4.)-here();car.heading=atan2(delta.Y,delta.X);
}
bool beginJob(int index){
 if(!offers.IsValidIndex(index))return false;
 auto& line=offers[index];P origin=line.at(0.);
 if(!jump(origin,-1)||!free(origin,.24))return false;
 job.start(index);parked=P(1.e7,1.e7);sit(origin,P(1,0));faceShop();
 refreshWalk(index);
 dispatch=false;headView=zoomed=false;tilt=.081;orbit=-.57;notice=0;hide=false;
 layCounter();camera(0);
 return true;
}
void openBoard(){
 dispatch=true;browse=job.live()?job.id/3:current>=0?current:12;
 choice=job.live()?job.id%3:0;
 if(job.step==Duty::Done)choice=(choice+1)%3;
}
void boardInput(APlayerController* pc){
 auto press=[pc](FKey key){return pc->WasInputKeyJustPressed(key);};
 if(press(EKeys::P)||press(EKeys::Escape)||press(EKeys::Tab)){dispatch=false;return;}
 browse=(browse+25+int(press(EKeys::Down))-int(press(EKeys::Up)))%25;
 choice=(choice+3+int(press(EKeys::Right))-int(press(EKeys::Left)))%3;
 if(press(EKeys::Enter)&&!beginJob(3*browse+choice)){dispatch=false;flash(TEXT("Choose another shop"));}
}
bool useJob(){
 if(job.step==Duty::Done){openBoard();return true;}
 if(job.step==Duty::Off)return false;
 if(job.use(counterGap(),car.walking&&!aerial)){
  car.speed=0;tilt=-.072;orbit=-.59;faceShop();guiding=false;notice=0;
 }else flash(job.step==Duty::Pickup?TEXT("Move to the orange counter"):TEXT("Reach the green counter"),1.8);
 return true;
}
bool jobStripe(P p)const{
 if(!job.live())return false;
 for(auto& crosswalk:offers[job.id].calls)if((crosswalk.site-p).SizeSquared()<.25)return true;
 return false;
}
bool keepLaneClosed(P p)const{
 if(job.step!=Duty::Moving||detour>1.65)return false;
 for(auto& call:offers[job.id].calls)if((p-call.site).SizeSquared()<.25&&walked>=call.start-.37&&walked<call.end-.12)return true;
 return false;
}
bool crossReady(const CrossingCall& call)const{
 for(auto& j:junctions)if(j.lane&&(j.lane->p-call.site).SizeSquared()<.25)return j.phase.permit();
 return false;
}
void trackOrder(){
 if(!job.live())return;
 auto& order=offers[job.id];
 auto fixpoint=order.path.nearest(xy(here()));walked=fixpoint.s;detour=sqrt(fixpoint.score);
}
void assistStep(double dt,bool run){
 // Stay on the polyline. A curve can have several short edges near a crosswalk.
 auto& order=offers[job.id];auto& path=order.path;
 trackOrder();waiting=false;guiding=true;double s=walked;
 if(detour>2.3){car.speed=0;flash(TEXT("Return to the mint line"),.7);return;}
 double stop=path.length();
 for(auto& call:order.calls){
  if((!parade||inTraffic)&&s<=call.start+.035&&!crossReady(call)){stop=FMath::Min(stop,call.start);break;}
 }
 if(s>=stop-.035&&stop<path.length()){waiting=true;car.speed=0;return;}
 double speed=run?5.2:1.94,remain=FMath::Min(.14,dt)*speed,dist=0;
 for(int j=0;j<9&&remain>1.e-5;j++){
  P dest=order.at(s);
  if((dest-here()).Size()<.01){
   if(s>=stop-.005)break;
   double next=FMath::Min(stop,s+remain);
   for(auto& k:path.track)if(k.s>s+.003){next=FMath::Min(next,k.s);break;}
   s=next;dest=order.at(s);
  }
  P d=dest-here();double portion=FMath::Min(remain,d.Size());
  if(portion<.0001)break;
  car.heading=atan2(d.Y,d.X);
  P old=here();Hongdae::Input key;key.drive=1;key.run=run;
  drive(portion/speed,key);
  double moved=(here()-old).Size();
  remain-=portion;dist+=moved;
  if(moved<portion-.002)break;
 }
 trackOrder();P lead=order.at(FMath::Min(path.length(),walked+1.7))-here();
 if(lead.Size()>.24)car.heading=atan2(lead.Y,lead.X);
 if(dist<.001)car.speed=0;
 if(walked>path.length()-.4){faceShop();car.speed=0;}
}
void tickOrder(double dt){
 if(!job.live())return;
 dt=FMath::Clamp(dt,0.,.15);
 trackOrder();
 if(job.hand()){
  double t=job.action;armReach=FMath::SmoothStep(.08,.55,t)*(1.-FMath::SmoothStep(.63,1.08,t));
 }else armReach=0;
 if(job.tick(dt,book)){
  cueAge=0;cueType=job.step==Duty::Done?2:1;
  armReach=0;
  if(job.step==Duty::Moving){alignOrder();orbit=0;tilt=-.01;}
  if(job.step==Duty::Done&&job.fastest)saveBest();
 }
 setParcel();
 for(auto& person:attendant)if((here()-person.p).SizeSquared()<45.*45.)pose(person,false);
}
void shiftChime(int16* out,int count){
 if(cueAge>=.76)return;
 for(int i=0;i<count;i++){
  double tone=0;
  for(int k=0;k<=cueType;k++){
   double t=cueAge-.112*k;
   if(t>=0)tone+=sin(t*2.*PI*(k==0?587.33:k==1?739.99:880.))*FMath::Min(1.,t*120.)*exp(-t*8.);
  }
  out[i]=int16(FMath::Clamp(double(out[i])+tone*3210.,-32000.,32000.));
  cueAge+=1./SeoulAudio::Interior::Rate;
 }
}
