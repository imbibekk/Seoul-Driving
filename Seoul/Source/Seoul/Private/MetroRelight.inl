// Field UVs include a shared apron. All positions use the city's metre grid.
 bool baselineLight=false,studyLight=false;
 int litTiles=0,missingLight=0;
 void setSolar(UMaterialInstanceDynamic* mat){
  const double az=dateIndex>=0?archive[dateIndex].azimuth:145.;
  const double angle=FMath::DegreesToRadians(az);
  const double sunUp=dateIndex>=0?FMath::Clamp(archive[dateIndex].altitude*.099,0.,1.):(mood==0?1.:0.);
  const double sunGain=sunUp*(dateIndex>=0?1.-archive[dateIndex].cloud*.009:1.);
  mat->SetVectorParameterValue(TEXT("Solar"),FLinearColor(sin(angle)*sunGain,-cos(angle)*sunGain,sunGain,1.));
  double rad=FMath::DegreesToRadians(dateIndex>=0?double(archive[dateIndex].altitude):mood==0?22.:mood==1?12.:0.);
  mat->SetVectorParameterValue(TEXT("SunDir"),FLinearColor(sin(angle)*cos(rad),-cos(angle)*cos(rad),sin(rad),1.));
  mat->SetScalarParameterValue(TEXT("SunGain"),sunGain);
  mat->SetScalarParameterValue(TEXT("UseTime"),dateIndex>=0?(dateIndex%24)/24.:mood?.84:.57);
  mat->SetScalarParameterValue(TEXT("Demand"),year25?FMath::Clamp(demand.people/42.,0.,1.):.38);
  mat->SetScalarParameterValue(TEXT("LightPass"),baselineLight?0.f:1.f);
  mat->SetScalarParameterValue(TEXT("Rain"),dateIndex>=0?archive[dateIndex].strength():0.);
 }
 void transferLight(Tile& t,FIntPoint key,UMaterialInstanceDynamic* field){
  Bytes f;
  if(!t.mesh||!field||!f.load(FString::Printf(TEXT("Light/%d_%d.bin"),key.X,key.Y),true)||f.b.Num()!=524288){
   ++missingLight;UE_LOG(LogTemp,Warning,TEXT("LIGHT_MISSING %d %d"),key.X,key.Y);return;
  }
  UTexture2D* lobes[2];
  for(int probeIndex=0;probeIndex<2;++probeIndex){
   auto* tex=UTexture2D::CreateTransient(256,256,PF_R8G8B8A8,NAME_None,TConstArrayView64<uint8>(f.b.GetData()+262144*probeIndex,262144));
   if(!tex){++missingLight;return;}
   tex->SRGB=false;tex->NeverStream=true;tex->Filter=TF_Bilinear;
   tex->AddressX=TA_Clamp;tex->AddressY=TA_Clamp;tex->UpdateResource();lobes[probeIndex]=tex;
  }
  auto assign=[&](UMaterialInstanceDynamic* mat){
   mat->SetTextureParameterValue(TEXT("DiffuseField"),lobes[0]);mat->SetTextureParameterValue(TEXT("SunField"),lobes[1]);
   mat->SetVectorParameterValue(TEXT("PlotOrigin"),FLinearColor(key.X*1000.,key.Y*1000.,1.,1.));
  };
  assign(field);t.wetMaterials.Add(field);++litTiles;
  for(int slot=0;slot<t.mesh->GetNumMaterials();++slot){
   auto* parent=t.mesh->GetMaterial(slot);
   if(parent!=owner->Palette[Boulevard].Get()&&parent!=owner->Palette[FieldPaint].Get()&&parent!=owner->Palette[SeoulFront].Get()&&parent!=owner->Palette[CivicStone].Get())continue;
   auto* material=UMaterialInstanceDynamic::Create(parent->GetMaterial(),owner);
   if(parent!=owner->Palette[SeoulFront].Get())t.wetMaterials.Add(material);
   assign(material);shadeGround(material);groundLights.Add(material);
   t.mesh->SetMaterial(slot,material);
  }
 }
 double reflectionTime=-1.;
 void emitters(){
  if(baselineLight||damp()<.02)return;
  double now=owner->GetWorld()->GetTimeSeconds();if(now-reflectionTime<.035&&!checking)return;
  reflectionTime=now;
  FLinearColor from[8]{},hue[8]{};
  for(auto& col:hue)col=FLinearColor::Black;
  int used=0;
  for(auto* lamp:beams){
   if(!lamp->IsVisible())continue;
   V q=lamp->GetComponentLocation()*.01;
   if(lamp->Intensity<4.f||q.Z-lastZ<.18)continue;
   from[used]=FLinearColor(q.X,q.Y,q.Z,1.f);
   hue[used]=lamp->GetLightColor()*float(FMath::Clamp(.85+sqrt(lamp->Intensity)*.13,1.,4.));
   if(++used==2)break;
  }
  used=2;
  for(const auto& source:pools){
   const auto q=source.p;
   from[used]=FLinearColor(q.X,q.Y,q.Z,1.f);
   hue[used]=streetTint(source.kind)*(source.kind?2.6f:1.7f);
   if(++used==8)break;
  }
  static const FName glows[]={"Glow0","Glow1","Glow2","Glow3","Glow4","Glow5","Glow6","Glow7"};
  static const FName hues[]={"Hue0","Hue1","Hue2","Hue3","Hue4","Hue5","Hue6","Hue7"};
  auto apply=[&](UMaterialInstanceDynamic* mat){
   for(int n=0;n<8;n++){mat->SetVectorParameterValue(glows[n],from[n]);mat->SetVectorParameterValue(hues[n],hue[n]);}
  };
  for(auto& pair:tiles){
   if((pair.Value.origin+P(500.,500.)-here()).GetAbsMax()>690.)continue;
   for(auto& ref:pair.Value.wetMaterials)if(auto* mat=ref.Get())apply(mat);
  }
  if(auto* plaza=Cast<UMaterialInstanceDynamic>(owner->Palette[CivicStone].Get()))apply(plaza);
 }
