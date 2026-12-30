// One KST hour selected from the archived ERA5 grid cell at Seoul.
using SkySample=SeoulWeather::Reading;
struct StormDate{int at;const TCHAR* title;};
const StormDate highlights[8]={
 #include "MetroDays.inl"
};
TArray<SkySample> archive;
int dateIndex=-1,beforeDate=-1,beforeLight=1;
bool almanac=false,weatherPlay=false,weatherReview=false,weatherFilm=false;
double stormTime=0,advanceHour=0;
SeoulWeather::Sound rainfall;
UProceduralMeshComponent* veil=nullptr;
UMaterialInstanceDynamic* vapour=nullptr;
TArray<V> particles;
TArray<FColor> drops;
TArray<P> mistUV;
TArray<int32> weatherFaces;
int streaks=0,rings=0;
bool weatherData(){
 Bytes input;
 if(!input.load(TEXT("weather.bin"))||input.i()!=0x534b5931||input.i()!=SeoulWeather::count||input.b.Num()!=8+36*SeoulWeather::count)return false;
 for(int i=0;i<SeoulWeather::count;i++){
  auto r=input.get<SkySample>();if(!r.valid())return false;archive.Add(r);
 }
 auto* baseMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Showers.M_Showers"));
 if(!baseMaterial||!rainGait())return false;
 veil=NewObject<UProceduralMeshComponent>(owner);
 veil->SetCanEverAffectNavigation(false);veil->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 veil->SetCastShadow(false);veil->SetReceivesDecals(false);veil->SetVisibility(false);
 vapour=UMaterialInstanceDynamic::Create(baseMaterial,owner);
 veil->SetMaterial(0,vapour);veil->RegisterComponent();
 if(checking){UE_LOG(LogTemp,Display,TEXT("WEATHER_ARCHIVE %d"),archive.Num());}
 return true;
}
FString stamp(int index)const{
 auto civil=FDateTime(2024,1,1)+FTimespan::FromHours(index);
 return civil.ToString(TEXT("%Y-%m-%d    %H:00"))+TEXT("   KST");
}
const TCHAR* description(const SkySample& r)const{
 if(r.flurries())return TEXT("Snow");
 if(r.wet())return r.total>10?TEXT("Downpour"):TEXT("Rain");
 if(r.altitude<-5)return TEXT("Night");
 return r.cloud>=79?TEXT("Overcast"):r.cloud>=31?TEXT("Partly cloudy"):TEXT("Clear");
}
double damp()const{
 if(dateIndex<0)return mood?1.:0.;
 double wetness=0;
 for(int i=0;i<4;i++)wetness=FMath::Max(wetness,FMath::Min(1.,archive[SeoulWeather::hour(dateIndex-i)].total*2.1)*exp(-i*.64));
 return wetness;
}
void setHour(int index){
 index=SeoulWeather::hour(index);
 const auto& r=archive[index];
 int preset=r.altitude<4?2:r.wet()||r.cloud>=72||r.altitude<13?1:0;
 dateIndex=-1;
 illuminate(preset);
 dateIndex=index;cycleYear(true);
 const double cloudiness=r.cloud*.01,shade=r.dusk(),precip=r.strength();
 double sky=FMath::Max(0.,sin(FMath::DegreesToRadians(double(r.altitude))));
 double dusk=FMath::Max(shade,precip*.73);
 // Clear low-angle sun. Ease the direct/sky balance through sunset, leaving cloud cover in control.
 const double copper=baselineLight?0.:(1.-cloudiness)*(1.-precip)*FMath::SmoothStep(-2.,3.,double(r.altitude))*(1.-FMath::SmoothStep(6.,19.,double(r.altitude)));
 for(auto* material:dimmers){
  setSolar(material);
  material->SetScalarParameterValue(TEXT("Dusk"),dusk);
  material->SetScalarParameterValue(TEXT("Wet"),damp());
 }
 for(auto& q:groundLights)if(auto* m=q.Get())shadeGround(m);
 for(TActorIterator<ADirectionalLight> it(owner->GetWorld());it;++it){
  auto* lamp=it->FindComponentByClass<UDirectionalLightComponent>();if(!lamp)continue;
  // Azimuth points toward the sun clockwise from north. Rays travel away.
  lamp->SetWorldRotation(FRotator(-FMath::Max(2.f,r.altitude),r.azimuth+90.,0));
  lamp->SetIntensity(float((.62+sky*8.13+copper*6.35)*(1.-cloudiness*.81)*(1.-shade*.47)));
  FLinearColor direct=FLinearColor::LerpUsingHSV(FLinearColor(1.f,.65f,.42f),FLinearColor(.95,.985,1.),FMath::Min(1.,sky*2.5+cloudiness*.77));
  lamp->SetLightColor(FMath::Lerp(direct,FLinearColor(1.f,.49f,.20f),float(copper)));
 }
 for(TActorIterator<ASkyLight> it(owner->GetWorld());it;++it){
  auto* lamp=it->FindComponentByClass<USkyLightComponent>();if(!lamp)continue;
  lamp->SetIntensity(2.86f+.26f*precip);
  float blue=(shade*.91+precip*.14)*(1.-.89*copper);
  lamp->SetLightColor(FLinearColor(1.f-.53f*blue+.46f*copper,.99f-.39f*blue,1.f-.43f*copper));
 }
 for(TActorIterator<AExponentialHeightFog> it(owner->GetWorld());it;++it){
  auto* fog=it->FindComponentByClass<UExponentialHeightFogComponent>();if(!fog)continue;
  fog->SetVolumetricFog(!baselineLight);
  fog->SetVolumetricFogDistance(64000.);
  fog->SetVolumetricFogStartDistance(180.);
  fog->SetVolumetricFogNearFadeInDistance(1150.);
  fog->SetVolumetricFogScatteringDistribution(float(.41-.24*cloudiness));
  fog->SetVolumetricFogExtinctionScale(float(.23+.17*cloudiness+.28*precip));
  fog->SetFogDensity(.0115f+cloudiness*.008+precip*(r.flurries()?.085:.060));
  FLinearColor fogTone=r.flurries()?FLinearColor(.38,.437,.502):FLinearColor(.172,.242,.331);
  fogTone=FMath::Lerp(fogTone,FLinearColor(.57f,.29f,.129f),float(copper));
  fog->SetFogInscatteringColor(fogTone*float(1.-shade*.87));
 }
 auto& grade=owner->Eye->PostProcessSettings;
 roadEV=grade.AutoExposureBias=.10f-.83*shade+.12*precip+.34*copper+(baselineLight?0.:.37*shade*shade*(1.-precip));
 grade.bOverride_ColorGain=true;
 grade.ColorGain=FVector4(1.+.185*copper,.999,1.-.24*copper,1.);
 vapour->SetScalarParameterValue(TEXT("Dusk"),shade);
 covers(r.wet()&&!r.flurries());
 lightStreet();
}
bool returnToPulse=false;
void calendarInput(APlayerController* pc,double dt){
 auto key=[&](FKey k){return pc->WasInputKeyJustPressed(k);};
 if(!almanac){
  returnToPulse=year25&&dateIndex>=0;
  if(year25){autoHour=false;switchYear(false);demand=PulseDemand{};}
  seasonMenu=false;beforeLight=mood;beforeDate=dateIndex;almanac=true;weatherPlay=false;advanceHour=0;
  if(dateIndex<0)setHour(highlights[0].at);
  return;
 }
 if(key(EKeys::Q)){
  seasonMenu=!seasonMenu;weatherPlay=false;
  for(int i=0;i<8;i++)if(outings[i].at==dateIndex)seasonPick=i;
  return;
 }
 if(seasonMenu&&key(EKeys::G)){
  if(takeTrip(seasonPick)){almanac=false;weatherPlay=false;flash(outings[seasonPick].road);}
  else{almanac=false;weatherPlay=false;flash(TEXT("Finish the current trip before travelling"));}
  return;
 }
 if(key(EKeys::Enter)){almanac=false;weatherPlay=false;flash(stamp(dateIndex));return;}
 if(key(EKeys::Escape)||key(EKeys::BackSpace)){
  almanac=false;weatherPlay=false;
  if(key(EKeys::Escape)&&returnToPulse){pulseHour(moment);return;}
  if(key(EKeys::Escape)&&beforeDate>=0)setHour(beforeDate);
  else{illuminate(key(EKeys::BackSpace)?1:beforeLight);lightStreet();}
  return;
 }
 if(key(EKeys::SpaceBar)){weatherPlay=!weatherPlay;advanceHour=0;}
 int hop=key(EKeys::Right)-key(EKeys::Left)+24*(key(EKeys::Up)-key(EKeys::Down));
 if(pc->IsInputKeyDown(EKeys::LeftShift)||pc->IsInputKeyDown(EKeys::RightShift))hop*=7;
 if(hop){weatherPlay=false;setHour(dateIndex+hop);}
 const FKey keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
 for(int i=0;i<8;i++)if(key(keys[i])){weatherPlay=false;seasonPick=i;setHour(seasonMenu?outings[i].at:highlights[i].at);}
 if(weatherPlay&&(advanceHour+=FMath::Min(.14,dt))>=.89){advanceHour-=.89;setHour(dateIndex+1);}
}
void rainField(double dt){
 streaks=0;rings=0;
 if(!veil)return;
 if(dateIndex<0||!archive[dateIndex].wet()||aerial||map||onTrain||riding||passage.slot>=0){veil->SetVisibility(false);return;}
 const auto& r=archive[dateIndex];
 V eye=owner->Eye->GetComponentLocation()*.01;
 const auto* canopy=nearCoffee(P(eye.X,eye.Y),24.);
 const P entryEye(eye.X,eye.Y);
 if(namsanActive&&!priorWater&&Techno::contains(entryEye,0.)&&eye.Z<cubeLevel(entryEye)+3.54){veil->SetVisibility(false);return;}
 auto indoor=SejongWalk::local(eye.X,eye.Y);
 if(indoor.u>0&&indoor.u<SejongWalk::width&&indoor.d>.14&&indoor.d<14.3&&eye.Z<terrain(P(eye.X,eye.Y))+5.){veil->SetVisibility(false);return;}
 const bool ice=r.flurries();
 const double energy=r.strength();
 stormTime+=FMath::Clamp(dt,0.,.13);
 V forward=owner->Eye->GetForwardVector(),right=owner->Eye->GetRightVector(),vertical=owner->Eye->GetUpVector();
 // A world anchored periodic field. All coordinates below are in metres.
 particles.Reset();drops.Reset();
 auto draw=[&](V centre,V across,V along,double opacity,int type){
  const FColor tint(uint8(FMath::Clamp(255.*opacity,1.,255.)),type==1?255:0,type==2?255:0);
  centre=(centre-eye)*100.;across*=100.;along*=100.;
  particles.Append({centre-across-along,centre+across-along,centre+across+along,centre-across+along});
  drops.Append({tint,tint,tint,tint});
 };
 int density=int((ice?14100:18700)*(.26+.74*energy));
 V driftAxis(-r.east()*.56,-r.south()*.56,0.);
 // Check the upwind path against nearby umbrella crowns before drawing a drop.
 TArray<V,TInlineAllocator<48>> shelters;
 if(sharingRain)for(auto* group:{&walkers,&commuters})for(auto& p:*group)if(p.live&&p.umbrella&&p.umbrella->IsVisible()){
  V centre=p.umbrella->GetComponentTransform().TransformPosition(V(0.,0.,87.))*.01;
  if((centre-eye).SizeSquared()<27.*27.)shelters.Add(centre);
 }
 for(int i=0;i<density;i++){
  auto d=SeoulWeather::Drop::at(i,r,stormTime,eye.X,eye.Y,eye.Z);
  V c(d.x,d.y,d.z),delta=c-eye;
  if(canopy&&c.Z<coffeeLevel(*canopy)+3.14&&nearCoffee(P(d.x,d.y)))continue;
  double dist=delta|forward;
  if(dist<.68||dist>23.||FMath::Abs(delta|right)>dist*1.18||FMath::Abs(delta|vertical)>dist*.99)continue;
  if(c.Z<terrain(P(d.x,d.y))+.165)continue;
  bool sheltered=false;
  for(const auto& cover:shelters){
   double height=cover.Z-c.Z;if(height<0.||height>2.5)continue;
   double dx=c.X-cover.X+driftAxis.X*height/d.fall,dy=c.Y-cover.Y+driftAxis.Y*height/d.fall;
   if(dx*dx+dy*dy<.241){sheltered=true;break;}
  }
  if(sheltered)continue;
  double opacity=(1.-FMath::SmoothStep(12.,23.,dist))*FMath::SmoothStep(.69,1.8,dist);
  double variation=SeoulWeather::sample(i*31+859);
  if(ice){
   double size=(.0085+.014*variation)*(.79+.047*dist);
   draw(c,right*size,vertical*size,opacity*(.45+.48*variation),1);
  }else{
   driftAxis.Z=d.fall;
   V axis=(forward^driftAxis).GetSafeNormal(1.e-7,right);
   draw(c,axis*(.0038+.00086*dist),driftAxis*(.007+.008*variation),opacity*(.46+.38*variation),0);
  }
  streaks++;
 }
 if(!ice&&!onBoat){
  // Short ground splashes use the terrain and the current road surface lift.
  int splashes=int(520*energy);
  for(int i=0;i<splashes;i++){
   double age=stormTime*2.65+SeoulWeather::sample(27831+i);int generationId=int(age);age-=generationId;
   uint32 seed=i+generationId*713u;
   double x=eye.X+SeoulWeather::wrap(SeoulWeather::sample(seed*3)*26.-eye.X+13.,26.)-13.;
   double y=eye.Y+SeoulWeather::wrap(SeoulWeather::sample(seed*3+1)*26.-eye.Y+13.,26.)-13.;
   P p(x,y);if(canopy&&nearCoffee(p))continue;auto* tile=tiles.Find(cell(p));if(!tile||tile->type(p)==2)continue;
   V c=pos(p,terrain(p)+.159+raised(p));V delta=c-eye;
   if((delta|forward)<.3||FMath::Abs(delta|right)>(delta|forward))continue;
   double a=.021+.11*age;
   draw(c,V(a,0,0),V(0,a,0),.67*(1.-age),2);rings++;
  }
 }
 if(!particles.Num()){veil->SetVisibility(false);return;}
 // Fixed capacity per section. Zero-area quads avoid reallocating the render proxy as the camera turns.
 const int capacity=FMath::RoundUpToPowerOfTwo(uint32(FMath::Max(512,particles.Num()/4)));
 if(mistUV.Num()<capacity*4){
  for(int n=mistUV.Num()/4;n<capacity;n++){
   int a=n*4;
   weatherFaces.Append({a,a+2,a+1,a,a+3,a+2});
   mistUV.Append({P(0,0),P(1,0),P(1,1),P(0,1)});
  }
  veil->ClearAllMeshSections();
 }
 particles.SetNumZeroed(mistUV.Num(),EAllowShrinking::No);drops.SetNumZeroed(mistUV.Num(),EAllowShrinking::No);
 const TArray<V> none;const TArray<FProcMeshTangent> noTangent;
 if(!veil->GetNumSections())veil->CreateMeshSection(0,particles,weatherFaces,none,mistUV,drops,noTangent,false);
 else veil->UpdateMeshSection(0,particles,none,mistUV,drops,noTangent);
 veil->SetWorldLocation(eye*100.);veil->SetVisibility(true);
}
