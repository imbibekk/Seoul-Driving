// The effect is attached to an event hour in the archived year. Particle choreography is original.
UProceduralMeshComponent* festivalMesh=nullptr;
UProceduralMeshComponent* ferryPair[2]{};
USpotLightComponent* showLight=nullptr;
double skyTime=0.,nextWater=0.,shipOrigin=-1.,eventAge=0.;
P waterCheck{1.e7,1.e7};
int lastShow=0,showDots=0;
V displayCentre=V::ZeroVector;
FLinearColor displayGlow=FLinearColor::Black;
int riverShow()const{
 if(!year25||dateIndex<0)return 0;
 return moment==6476?1:moment==5996?2:0;
}
P showCentre(int code)const{return code==1?P(-3510,5050):P(7771,5150);}
void floatLights(double dt){
 int kind=riverShow();
 bool changed=lastShow!=kind;
 if(changed){eventAge=0.;lastShow=kind;nextWater=0.;}
 eventAge+=dt;
 if(!kind||(here()-showCentre(kind)).SizeSquared()>4900.*4900.){
  if(festivalMesh)festivalMesh->SetVisibility(false);
  if(showLight)showLight->SetVisibility(false);
  displayGlow=FLinearColor::Black;showDots=0;return;
 }
 P origin=showCentre(kind);double riverZ=Han::surface(origin.X);
 V base=pos(origin,riverZ);
 Builder b(base);
 const FColor tones[]={FColor(255,152,43),FColor(255,55,24),FColor(92,177,255),FColor(255,147,212),FColor(185,245,176)};
 V cameraAt=owner->Eye->GetComponentLocation()*.01;
 V axis=owner->Eye->GetRightVector(),upAxis=owner->Eye->GetUpVector();
 showDots=0;
 auto point=[&](V q,V tail,FColor c,double size){
  b.color=c;
  V w=axis*size,h=upAxis*size;
  b.face(FestivalPoint,q-w+h,q+w+h,tail+w-h,tail-w-h);
  ++showDots;
 };
 displayCentre=base+V(0,0,148);
 displayGlow=FLinearColor::Black;
 if(kind==2){
  // A thousand individually indexed lights interpolate between a blossom and a river wave.
  V right=V(-.94,-.342,0.),deep=V(.342,-.94,0.);
  double blend=.5-.5*cos(eventAge*.54);
  for(int i=0;i<1000;i++){
   double a=2.*PI*(i%200)/200.,r=44.+10.*(i/200)+23.*cos(5.*a+.46*eventAge);
   double x=(i%50-24.5)*5.32,y=4.42*(i/50-9.5)+29.*cos(.034*x+eventAge);
   V target=displayCentre+right*FMath::Lerp(r*cos(a),x,blend)+V::UpVector*FMath::Lerp(r*sin(a),y,blend)+deep*(i%5*2.32+7.*sin(a+eventAge));
   point(target,target,tones[(i/200+2)%5],.76);
  }
  displayGlow=FLinearColor(.27,.48,.81);
 }else{
  double peak=0.;
  for(int j=0;j<7;j++){
   double age=fmod(eventAge+.614*j,4.31),cycle=floor((eventAge+.614*j)/4.31);
   double id=j+7.*cycle;
   V centre=base+V(198.*sin(id*2.15),87.*cos(id*2.15),129.+43.*cos(id*2.7));
   int mode=int(id)%4;FColor color=tones[int(id)%5];double factor=FMath::Clamp(1.-age/3.2,0.,1.);
   if(factor<=0.)continue;
   if(factor>peak){peak=factor;displayCentre=centre;displayGlow=FLinearColor(color)*float(1.32*factor);}
   for(int k=0;k<144;k++){
    double az=2.399963*k+id,az2=PI*2.*k/144.,z=(k+.5)/72.-1.,r=sqrt(1.-z*z);
    V u=mode==2?V(cos(az2),.36*sin(az2),sin(az2)):V(cos(az)*r,sin(az)*r,z);
    auto arc=[&](double v){return centre+u*(79.*(1.-exp(-v*1.33))*(mode==3?.71+.34*sin(az*6.):1.))-V::UpVector*(v*v*(mode==1?10.:5.1));};
    FColor tint=FLinearColor(color).CopyWithNewOpacity(1.).ToFColor(false);
    tint.R*=factor;tint.G*=factor;tint.B*=factor;
    point(arc(age),arc(FMath::Max(0.,age-(mode==1?.265:.083))),tint,.38+.45*factor);
   }
  }
 }
 if(!festivalMesh)festivalMesh=b.finish(owner,false);
 else{festivalMesh->SetWorldLocation(base*100.);festivalMesh->SetProcMeshSection(0,b.parts[FestivalPoint]);festivalMesh->SetVisibility(true);}
 if(!showLight){
  showLight=NewObject<USpotLightComponent>(owner);showLight->SetMobility(EComponentMobility::Movable);
  showLight->SetCastShadows(false);showLight->SetAttenuationRadius(58000.);showLight->SetOuterConeAngle(78.f);showLight->SetIntensityUnits(ELightUnits::Candelas);showLight->RegisterComponent();
 }
 showLight->SetLightColor(displayGlow);showLight->SetWorldLocationAndRotation(displayCentre*100.,FRotator(-84.,90.,0.));
 showLight->SetIntensity(kind==1?74000.f:9700.f);
 showLight->SetVisibility((cameraAt-displayCentre).Size()<2900.);
}
void buildCruiser(int id){
 Builder b(V::ZeroVector);
 auto trim=[&](int mat,int color,double x,double y,double z,double w,double d,double h){
  b.ink(color);b.box(mat,P(x,y),z,w,d,h);
 };
 trim(Heritage,0x264058,0.,0.,-.65,25.,6.2,1.83);
 trim(Heritage,0xebebe0,0.,0.,1.18,25.1,6.26,.37);
 trim(Heritage,0xf0ebe5,-1.5,0.,1.55,18.,5.63,2.24);
 trim(Heritage,0xe0e3ef,-1.,0.,3.78,20.,5.98,.24);
 trim(Heritage,0xb0c2c5,3.,0.,4.02,5.8,4.24,1.94);
 trim(PanelGlass,0x264567,5.91,0.,5.,.05,4.13,.74);
 trim(MetalTint,0x505665,-4.,0.,4.,.22,.22,4.9);
 trim(Light,0xeef8ff,-4.,0.,8.91,.23,.23,.23);
 for(int side:{-1,1}){
  trim(MetalTint,0x554433,0.,3.08*side,2.41,24.9,.076,.076);
  trim(Heritage,0x253852,3.,2.13*side,5.,5.49,.05,.73);
  for(int j=-10;j<11;j++){
   trim(MetalTint,0x818477,j*1.22,3.08*side,1.54,.05,.057,.87);
   if(j>=-8&&j<6)trim(j%4?Light:PanelGlass,0xffcc89,j*1.21,side*2.831,2.37,1.02,.045,.94);
  }
  for(int j=0;j<46;j++){
   double a=j*.84;
   trim(Wake,0x698888,-12.7-a,side*(2.9+.2*a+.37*sin(a)),.117,.77,.34+.13*sin(a),.037);
  }
 }
 ferryPair[id]=b.finish(owner);
}
FLinearColor locationColor(V p)const{return FLinearColor(p.X,p.Y,p.Z,1.);}
void waterTick(double dt){
 skyTime+=dt;floatLights(dt);
 if(nextWater>skyTime&&!checking&&(here()-waterCheck).Size()<60.)return;
 nextWater=skyTime+.055;
 waterCheck=here();
 if(shipOrigin<0.)shipOrigin=nearestHan(P(-3080.,5310.));
 FLinearColor ships[2]={FLinearColor(0,0,-1000),FLinearColor(0,0,-1000)};
 for(int i=0;i<2;++i){
  // Analytic phase along the surveyed navigation line, no respawn when a tile changes.
  double s=shipOrigin+(i?920.:-218.)+(i?-1.:1.)*3500.*sin(.00178*skyTime);
  P mid=atHan(s),lane=(atHan(s+8.)-atHan(s-8.)).GetSafeNormal()*(i?-1.:1.);
  P p=mid+P(-lane.Y,lane.X)*19.,u=lane*(cos(.00178*skyTime)<0.?-1.:1.);
  bool visible=(p-here()).Size()<3500.&&channelGap(p)>0&&(!onBoat||(here()-p).Size()>50.);
  if(!visible){if(ferryPair[i])ferryPair[i]->SetVisibility(false);continue;}
  if(!ferryPair[i])buildCruiser(i);
  V loc=pos(p,Han::surface(p.X)+.081*sin(skyTime*1.7+i));
  ferryPair[i]->SetVisibility(true);
  ferryPair[i]->SetWorldLocationAndRotation(loc*100.,FRotator(.31*sin(skyTime),FMath::RadiansToDegrees(atan2(u.Y,u.X)),.64*sin(skyTime*1.63)));
  ships[i]=locationColor(loc+V(0,0,3.3));
 }
 FLinearColor railPos(0,0,-1000);
 if(stockLine>=0&&stock[0][0].shell&&stock[0][0].shell->IsVisible())railPos=locationColor(stock[0][0].shell->GetComponentLocation()*.01+V(0,0,2.));
 auto set=[&](UMaterialInstanceDynamic* m){
  m->SetVectorParameterValue(TEXT("ShowPos"),locationColor(displayCentre));
  m->SetVectorParameterValue(TEXT("ShowTint"),displayGlow);
  m->SetScalarParameterValue(TEXT("Demand"),year25?FMath::Clamp(demand.people/42.,0.,1.):.38);
  m->SetVectorParameterValue(TEXT("FerryPos"),ships[0]);m->SetVectorParameterValue(TEXT("OtherPos"),ships[1]);m->SetVectorParameterValue(TEXT("RailPos"),railPos);
 };
 for(auto& ref:groundLights)if(auto* m=ref.Get())set(m);
 for(int k:{int(TowerGlass),int(SeoulFront)})if(auto* m=Cast<UMaterialInstanceDynamic>(owner->Palette[k].Get()))set(m);
}
