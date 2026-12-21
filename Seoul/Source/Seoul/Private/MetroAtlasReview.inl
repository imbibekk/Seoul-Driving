struct DistrictVisit{
 FIntPoint key;
 int index;
 P eye,target,u;
 double width,h;
 P pitch,dir;
 double length;
 P crossPoint,axis;
};
DistrictVisit tours[25];
bool readDistrictVisits(){
 Bytes f;if(!f.load(TEXT("Atlas/Visits.bin"))||f.i()!=0x41544731||f.i()!=25)return false;
 for(int town=0;town<25;town++){
  auto& v=tours[town];
  int x=f.i(),y=f.i();v.key=FIntPoint(x,y);v.index=f.i();
  v.eye=f.point();v.target=f.point();v.u=f.point();v.width=f.f();v.h=f.f();
  v.pitch=f.point();v.dir=f.point();v.length=f.f();
  v.crossPoint=f.point();v.axis=f.point();
  if(!oldPaint&&!priorSurvey){
   const auto& mark=SeoulCivic::crossings[town];
   v.crossPoint=P(mark.x,mark.y);v.axis=P(mark.ux,mark.uy);
  }
  if(v.width<7||v.h<4||v.index<0||FMath::Abs(v.u.Size()-1.)>.002||v.length<7.)return false;
 }
 return f.n==f.b.Num();
}
bool districtStart(int town){
 if(town<0||town>=25)return false;
 auto& v=tours[town];
 if(!jump(v.eye,town)||!stream(v.eye,true))return false;
 P found=v.eye;bool usable=false;
 for(double shift:{0.,1.,-1.,2.,-2.,3.,-3.,4.,-4.,6.,-6.}){
  P a=v.eye+v.u*shift;P u=(v.target-a).GetSafeNormal();
  if(!free(a,.31)||hitsDock(a,.32)||!free(a+u,.29)||!free(a+u*2.,.29))continue;
  bool road=false;
  for(auto& pair:tiles)for(auto& r:pair.Value.roads){
   if(r.bridge||r.foot)continue;
   P delta=r.b-r.a;
   if((a-r.a-delta*project(a,r.a,delta)).SizeSquared()<FMath::Square(r.w+.2)){road=true;break;}
  }
  if(!road){found=a;usable=true;break;}
 }
 if(!usable)return false;
 P axis=v.target-found;
 car.walking=true;car.x=found.X;car.y=found.Y;car.heading=atan2(axis.Y,axis.X);car.speed=0.;
 orbit=0.;tilt=.043;first=false;headView=false;aerial=false;hide=false;
 bool deck=false;lastZ=surface(found,deck,true);locate();bustle(0);footfall(0);camera(0);
 return true;
}
// The player and the review use the same lens and sight lines.
double districtPose(int town,bool high,V& eye,V& aim)const{
 const auto& v=tours[town];
  if(!high){
   P normal=(v.eye-v.target).GetSafeNormal();
   double range=FMath::Min((v.eye-v.target).Size(),FMath::Clamp(v.width*.62,10.,19.));
   if(town==0||town==5||town==6||town==9||town==14||town==24)range=town==5?6.35:town==14?10.5:town==24?8.7:9.7;
   double shift=town==4?-3.1:town==18?3.:town==5?1.:town%2?1.92:-1.67;
   // Closer street-level views on planted and wired blocks. Keep the real map objects in place.
   switch(town){
    case 0:range=4.26;shift=-.11;break;
    case 2:range=11.4;shift=0.;break;
    case 4:range=8.12;shift=.31;break;
    case 5:range=6.05;shift=-.22;break;
    case 6:range=5.32;shift=.28;break;
    case 9:range=4.94;shift=.14;break;
    case 11:range=12.;shift=.31;break;
    case 12:range=13.;shift=.42;break;
    case 15:range=10.8;shift=-1.46;break;
    case 18:range=8.5;shift=.16;break;
    case 19:range=6.65;shift=.24;break;
    default:break;
   }
   P view=v.target+normal*range+v.u*shift;
   double z=terrain(v.target);
   eye=pos(view,FMath::Max(terrain(view)+1.78,z+FMath::Clamp(range*.147,1.72,3.2)));
   aim=pos(v.target,z+FMath::Clamp(range*.325,3.03,6.8));
  }else{
   double span=FMath::Clamp(FMath::Max(v.width,v.h*1.16),30.,65.);
   P normal=(v.eye-v.target).GetSafeNormal();
   P view=v.target+normal*(span*(town==18?.41:.83))+v.u*(span*(town==18?-.12:.29));
   eye=pos(view,FMath::Max(terrain(view),terrain(v.target))+v.h+span*(town==18?.96:.71));
   const auto& r=SeoulCivic::sites[town];
   P centre(r.x,r.y);
   aim=pos(FMath::Lerp(v.target,centre,.72),terrain(v.target)+v.h*.71);
  }
  return high?71.:(town==0||town==4||town==5||town==6||town==9||town==18||town==19?99.:79.);
}
void districtTest(double dt){
 if(stage==9)return;
 auto fail=[&](const TCHAR* fault){
  UE_LOG(LogTemp,Error,TEXT("DISTRICT_FAIL %d %s"),shot,fault);stage=9;FPlatformMisc::RequestExit(false);
 };
 if(shot>=100){
  UE_LOG(LogTemp,Display,TEXT("DISTRICT_OK 100 prior %d %s"),int(noDistricts),*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int town=shot%25,what=shot/25;bool front=what==0||what==3;
 const auto& v=tours[town];
 const FString file=review/FString::Printf(TEXT("District_%02d.png"),shot);
 if(!stage){
  P a=front?v.eye:what==1?v.pitch:v.crossPoint;
  if(front){
   if(!districtStart(town)){fail(TEXT("walk"));return;}
  }else if(!jump(a,town)||!stream(a,true)){fail(TEXT("load"));return;}
  pulseHour(3324);
  int terrainFaces=0,props=0;bool seen=false;
  for(auto& pair:tiles){
   auto& tile=pair.Value;terrainFaces+=tile.publicFaces;props+=tile.publicFixtures.Num();
   if(what==1)for(P pt:tile.markedCourts)if((pt-a).Size()<.06)seen=true;
   if(what==2){
    const auto& ref=SeoulCivic::crossings[town];
    if(pair.Key!=FIntPoint(ref.tx,ref.ty))continue;
    for(const auto& pt:tile.cityMarks)if(pt.pin==ref.id&&(pt.p-a).Size()<.01&&
       (pt.u-v.axis).Size()<.001&&FMath::Abs(pt.length-ref.length)<.01&&FMath::Abs(pt.width-ref.width)<.01)seen=true;
   }
  }
  double advance=0.;
  if(front){
   auto* t=tiles.Find(v.key);
   if(!t||!t->blocks.IsValidIndex(v.index)){fail(TEXT("block"));return;}
   const auto& site=t->blocks[v.index];
   if(FMath::Abs(site.top-site.datum-v.h)>.08){fail(TEXT("height"));return;}
   seen=t->featuredBlock==v.index;
   auto start=here();Hongdae::Input in;in.drive=1;
   for(int k=0;k<13;k++)drive(1./30.,in);
   advance=(here()-start).Size();
   if(advance<.38||!car.walking){fail(TEXT("movement"));return;}
  }
  const bool withheld=noDistricts&&(what!=2||oldPaint||priorSurvey||!SeoulCivic::crossings[town].overrideShape);
  if(seen==withheld){fail(TEXT("feature"));return;}
  camera(0);lightStreet();hide=true;owner->CarBody->SetVisibility(false,true);hideHero();
  V eye,aim;
  double fov=71.;
  if(front){
   fov=districtPose(town,what==3,eye,aim);
  }else if(what==1){
   P side(-v.dir.Y,v.dir.X);double extent=FMath::Max(21.,v.length);
   eye=pos(a+side*(extent*.55)-v.dir*(extent*.21),terrain(a)+extent*.738+5.);
   aim=pos(a,terrain(a));
  }else{
   P side(-v.axis.Y,v.axis.X);
   eye=pos(a+side*14.+v.axis*3.2,terrain(a)+19.5);
   aim=pos(a,terrain(a));
  }
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());owner->Eye->SetFieldOfView(fov);
  UE_LOG(LogTemp,Display,TEXT("DISTRICT_FRAME %d seen %d faces %d props %d moved %.3f"),shot,int(seen),terrainFaces,props,advance);
  stage=1;clock=0;
 }else if(stage==1){
  clock+=dt;
  if(clock>(shot?.52:1.6)){FScreenshotRequest::RequestScreenshot(file,false,false);stage=2;clock=0;}
 }else if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>2000){
  shot++;stage=0;clock=0;
 }else if((clock+=dt)>16.)fail(TEXT("capture"));
}
