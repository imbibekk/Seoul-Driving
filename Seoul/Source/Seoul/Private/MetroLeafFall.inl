// Wind advects small cupped surfaces from registered trees. A long resting period
// leaves scattered litter on the ground without storing a city-wide particle list.
UProceduralMeshComponent* litter=nullptr;
TArray<V> leafVerts,leafNormals;
TArray<FColor> leafTones;
double canopyTime=0;
int drifting=0,resting=0;
void leafFall(double dt){
 drifting=resting=0;
 int day=dateIndex/24+1;
 if(dateIndex<0||aerial||map||onTrain||riding||onBoat||passage.slot>=0||blanket>.18||
   !((day>=90&&day<=155)||(day>=282&&day<=335))){
  if(litter)litter->SetVisibility(false);
  return;
 }
 const int budget=1792,per=8;
 V eye=owner->Eye->GetComponentLocation()*.01;
 P leafEye(eye.X,eye.Y);
 V viewDirection=owner->Eye->GetForwardVector();
 canopyTime+=FMath::Clamp(dt,0.,.12);
 auto& r=archive[dateIndex];
 P wind(r.east(),r.south());
 if(!litter){
  litter=NewObject<UProceduralMeshComponent>(owner);
  litter->SetCollisionEnabled(ECollisionEnabled::NoCollision);litter->SetCanEverAffectNavigation(false);
  litter->SetCastShadow(false);litter->SetReceivesDecals(false);litter->SetMaterial(0,owner->Palette[Heritage]);litter->RegisterComponent();
  leafVerts.SetNumZeroed(budget*per);leafTones.SetNumZeroed(budget*per);leafNormals.Init(V::UpVector,budget*per);
  TArray<int32> sides;const TArray<P> uv;const TArray<FProcMeshTangent> tangent;
  for(int i=0;i<budget;i++)for(int e=0;e<7;e++)sides.Append({i*per,i*per+1+(e+1)%7,i*per+1+e});
  litter->CreateMeshSection(0,leafVerts,sides,leafNormals,uv,leafTones,tangent,false);
 }
 const P blade[7]={{-.73,0},{-.14,-.31},{.36,-.47},{.66,-.13},{.54,.07},{.62,.29},{.15,.45}};
 const P petal[7]={{-.51,0},{-.23,-.26},{.22,-.36},{.51,-.21},{.36,0},{.51,.21},{.04,.36}};
 int used=0;
 bool spring=day<160;
 for(auto& item:tiles){
  if((item.Value.origin+P(500,500)-leafEye).GetAbsMax()>546.)continue;
  for(auto& tree:item.Value.boughs){
   P delta=tree.at-leafEye;
   if(delta.SizeSquared()>40.*40.||delta.X*viewDirection.X+delta.Y*viewDirection.Y<-7.)continue;
   auto l=SeoulSeasons::Leaves::at(dateIndex,tree.species);
   double density=spring?l.flower:l.gold*FMath::Min(1.,l.cover*2.);
   if(density<.08)continue;
   int n=int((spring?68:48)*density);
   uint32 salt=SeoulWeather::hash(uint32(int(tree.at.X*100.))^SeoulWeather::hash(uint32(int(tree.at.Y*100.))));
   for(int j=0;j<n&&used<budget;j++){
    uint32 seed=salt+j*21;
    auto sample=[&](uint32 offset){return SeoulWeather::sample(seed+offset);};
    double period=20.+sample(1)*12.;
    double t=SeoulWeather::wrap(canopyTime+sample(0)*period,period);
    double k=sample(2)*2.*PI;
    double h=tree.scale*(3.36+2.58*sample(3));
    double fall=(spring?.71:1.38)*(.77+.62*sample(4));
    double air=FMath::Min(t,h/fall);
    double yaw=k+sin(air*1.93+k)*1.29;
    P p=tree.at+P(cos(k),sin(k))*tree.scale*(.27+sample(5)*2.14)+wind*(air*.34);
    p+=P(.36*sin(3.4*air+k),.58*sin(2.76*air+k*2.));
    auto* tile=tiles.Find(cell(p));if(!tile||tile->type(p)==2)continue;
    double z=FMath::Max(0.,h-fall*t);
    double tumble=FMath::Min(z*4.,1.);
    double length=(spring?.056:.134)*(.79+.43*sample(6))*(1.-FMath::SmoothStep(period-1.3,period,t))*FMath::SmoothStep(.0,.34,t);
    double roll=tumble*(k+air*4.31);
    V axis(cos(yaw),sin(yaw),0),side(-sin(yaw)*cos(roll),cos(yaw)*cos(roll),sin(roll)),normal=axis^side;
    if(baristaId>=0&&z<3.35&&nearCoffee(p))continue;
    V q=pos(p,terrain(p)+raised(p)+.158+z)-eye;
    if(z>0)drifting++;else resting++;
    uint32 col=spring?(tree.species==3?(sample(7)>.5?0xffb2de:0xffdeef):0xf4f3d4):
     (tree.species==9?0xce2b0f:tree.species==0?0xffc415:sample(7)>.5?0xcf5b16:0xe7a423);
    FLinearColor pigment=FLinearColor::FromSRGBColor(FColor(0xff000000u|col))*(.52+.42*sample(8));
    for(int v=0;v<per;v++){
     int ix=used*per+v;
     V shift=V::ZeroVector;
     if(v){auto pt=spring?petal[v-1]:blade[v-1];shift=length*(axis*pt.X+side*pt.Y+normal*FMath::Abs(pt.Y)*.22);}
     leafVerts[ix]=(q+shift)*100.;leafNormals[ix]=normal;
     leafTones[ix]=(pigment*(v?1.:.62)).ToFColor(false);
    }
    used++;
   }
  }
 }
 if(!used){litter->SetVisibility(false);return;}
 for(int i=used*per;i<leafVerts.Num();i++)leafVerts[i]=V::ZeroVector;
 const TArray<P> uv;const TArray<FProcMeshTangent> tangent;
 litter->UpdateMeshSection(0,leafVerts,leafNormals,uv,leafTones,tangent);
 litter->SetWorldLocation(eye*100.);litter->SetVisibility(true);
}
