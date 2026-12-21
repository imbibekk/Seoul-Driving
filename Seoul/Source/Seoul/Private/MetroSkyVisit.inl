// Dedicated walk volume for a reconstruction of the 2026 public visitor levels.
// Floor offsets, room geometry and cab motion are estimates within the measured height.
bool touring63=false,skyTest=false;
int stop63=0,dest63=0;
double ride63=0.,elapsed63=0.,height63=0.,carriageDoor=1.,entranceDoor=0.,visitorPitch=0.;
static double floor63(int floorID){return floorID==1?241.9:floorID==2?249.65:0.;}
static const TCHAR* sign63(int floorID){return floorID==1?TEXT("60F    OBSERVATORY"):floorID==2?TEXT("63F    SKY GARDEN"):TEXT("G    RIVER LOBBY");}
bool nearPortal(P p)const{
 P uv=local63(p);
 return FMath::Abs(uv.X)<1.54&&uv.Y>43.45&&uv.Y<47.5;
}
bool inside63(P p)const{
 double x=FMath::Abs(p.X),y=p.Y;
 if(!stop63){
  if(y>43.64)return x<1.25&&y<46.1;
  if(x>12.22||y<30.64||(y<34.3&&x<2.4))return false;
  if(x>4.8&&x<11.46&&FMath::Abs(y-36.96)<1.05)return false;
 }else{
  if(y< -29.24||y>29.31||x>16.89)return false;
  if(x<7.53&&y<1.56&&y> -15.52)return false;
  if(FMath::Abs(x-12.)<1.27&&y>1.76&&y<21.41)return false;
  if(stop63==1&&FMath::Abs(x-8.7)<.68&&FMath::Abs(y-8.)<.76)return false;
 }
 return true;
}
bool atLift()const{
 P a=local63(here());
 return FMath::Abs(a.X)<2.42&&(stop63?a.Y>26.15:a.Y<37.6);
}
void placeVisitor(double x,double y,double facing){
 P p=landing63(x,y);car.x=p.X;car.y=p.Y;car.heading=facing;
 lastZ=base63+floor63(stop63)+.028;car.speed=0.;visitorPitch=-.08;
}
double facing63(double direction=1.)const{return atan2(river63().Y,river63().X)+(direction<0.?PI:0.);}
void enter63(){
 touring63=true;hideHero();headView=false;first=cabRequested=false;hideCab();
 hide=false;orbit=tilt=0.;car.walking=true;clearRoute();
 entranceDoor=1.;ride63=elapsed63=height63=0.;stop63=dest63=0;carriageDoor=1.;
 placeVisitor(0,43.39,facing63(-1.));
 if(owner->Eye)owner->Eye->PostProcessSettings.AutoExposureBias=roadEV;
}
void leave63(){
 touring63=false;ride63=0.;carriageDoor=1.;height63=0.;stop63=dest63=0;
 placeVisitor(0.,46.36,facing63());
 bool elevated=false;lastZ=surface(here(),elevated);headView=true;camera(0.);
}
P from63=P::ZeroVector;
double approachYaw=0.;
void call63(int targetFloor){
 if(ride63>0.||targetFloor<0||targetFloor>2||targetFloor==stop63||!atLift())return;
 from63=local63(here());approachYaw=car.heading;
 dest63=targetFloor;elapsed63=0.;
 ride63=FMath::Max(3.1,FMath::Abs(floor63(dest63)-floor63(stop63))/6.2+3.6);
}
void advance63(double dt){
 elapsed63+=dt;
 double t=elapsed63-2.25;
 double a=FMath::SmoothStep(0.,1.,t/ride63);
 height63=FMath::Lerp(floor63(stop63),floor63(dest63),a);
 carriageDoor=1.-FMath::SmoothStep(-.69,0.,t)+FMath::SmoothStep(ride63,ride63+.69,t);
 P liftCentre(0.,32.),arrival(0.,dest63?28.42:35.41);
 double board=FMath::SmoothStep(0.,1.55,elapsed63),depart=FMath::SmoothStep(ride63+.70,ride63+2.24,t);
 P uv=FMath::Lerp(FMath::Lerp(from63,liftCentre,board),arrival,depart);
 P world=landing63(uv.X,uv.Y);
 car.x=world.X;car.y=world.Y;lastZ=base63+height63+.028;visitorPitch=-.09;
 car.heading=approachYaw+FMath::UnwindRadians(facing63()-approachYaw)*board+PI*depart*(dest63?1.:0.);
 if(t>=ride63+2.24){
  stop63=dest63;ride63=0.;carriageDoor=1.;
  placeVisitor(arrival.X,arrival.Y,facing63(stop63? -1.:1.));
 }
}
void move63(double dt,double forward,double yaw){
 if(ride63>0.){advance63(dt);return;}
 car.heading+=yaw;double stride=forward*dt*2.58;
 P delta=P(cos(car.heading),sin(car.heading))*stride;
 int samples=FMath::Max(1,FMath::CeilToInt(FMath::Abs(stride)/.11));
 for(int i=0;i<samples;i++){
  P p=here()+delta/samples,a=local63(p);
  if(stop63==0&&a.Y>=45.75&&FMath::Abs(a.X)<1.25){leave63();return;}
  if(!inside63(a))break;
  car.x=p.X;car.y=p.Y;
 }
}
void visitorCamera(){
 owner->SetActorLocation(pos(here(),lastZ)*100.);
 owner->Eye->SetWorldLocationAndRotation(pos(here(),lastZ+1.65)*100.,FRotator(visitorPitch*180./PI,car.heading*180./PI,0.));
 owner->Eye->SetFieldOfView(77.);
}
void doorTick(double dt){
 if(!liftCab)return;
 P uv=local63(here());
 if(!touring63&&uv.SizeSquared()>95.*95.&&entranceDoor==0.)return;
 double openValue=car.walking&&FMath::Abs(uv.X)<2.6&&FMath::Abs(uv.Y-44.)<3.9&&!stop63?1.:0.;
 entranceDoor=FMath::Clamp(entranceDoor+dt*(openValue?2.75:-1.9),0.,1.);
 for(int k=0;k<2;k++){
  double s=k?1.:-1.;
  entryGlass[k]->SetWorldLocation(pos(landing63(s*(.75+1.48*entranceDoor),44.),base63)*100.);
  liftGlass[k]->SetWorldLocation(pos(landing63(s*(.48+carriageDoor*1.02),30.07),base63+height63)*100.);
 }
 liftCab->SetWorldLocation(pos(landing63(0.,32.),base63+height63)*100.);
}
void visitKeys(APlayerController* pc,double dt){
 auto press=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto held=[pc](FKey k){return pc->IsInputKeyDown(k);};
 if(press(EKeys::Escape)){leave63();return;}
 if(press(EKeys::B))hide=!hide;
 if(press(EKeys::E)||press(EKeys::Enter))call63((stop63+1)%3);
 if(press(EKeys::G))call63(0);
 if(press(EKeys::One))call63(1);
 if(press(EKeys::Two))call63(2);
 float mx=0,my=0;pc->GetInputMouseDelta(mx,my);
 double delta=FMath::Clamp(dt,0.,.12);
 visitorPitch=FMath::Clamp(visitorPitch-my*.0031,-1.31,1.24);
 move63(delta,held(EKeys::W)-held(EKeys::S),(held(EKeys::D)-held(EKeys::A))*1.87*delta+mx*.0031);
 if(!touring63)return;
 bustle(delta);footfall(delta);visitorCamera();audio(0.,false);
}
bool startBridge(){
 if(!jump(P(-2131.,4798.),-1))return false;
 auto entry=network.snap(XY{-2131.,4798.},XY{-.836,.55});
 auto goal=network.snap(XY{-3210.,5978.});
 if(entry.id<0||goal.id<0)return false;
 auto arc=network.connect(entry,goal);
 auto through=network.trace(arc,entry.s,goal.s);
 if(through.length()<1700.||through.length()>3800.)return false;
 P start=pt(through.at(0.).p),direction=pt(through.at(8.).p)-start;
 if((pt(through.at(720.).p)-P(-2729.,5198.)).Size()>54.)return false;
 car.x=start.X;car.y=start.Y;car.heading=atan2(direction.Y,direction.X);
 lastZ=through.at(0.).z+.137;
 aerial=false;gps=MoveTemp(through);destination=TEXT("63    /    Yeouido");
 camera(0);return true;
}
bool startLobby(){
 if(!jump(P(-3200.,5976.),-1))return false;
 aerial=false;camera(0);car.walking=true;placeVisitor(0.,46.44,facing63(-1.));
 lastZ=FMath::Lerp(base63,terrain(here())+.117,.488);headView=true;camera(0);return true;
}
