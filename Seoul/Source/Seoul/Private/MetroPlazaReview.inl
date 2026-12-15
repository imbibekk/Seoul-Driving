bool plazaStart(){
 if(!jump(stops[25].point,25))return false;
 P foot(-15.5,161.);
 if(!free(foot,.28))return false;
 car.walking=true;car.x=foot.X;car.y=foot.Y;car.speed=0;car.heading=-1.385;
 orbit=0.;tilt=.058;first=false;headView=false;aerial=false;hide=false;
 bool deck=false;lastZ=surface(foot,deck,true);locate();camera(0);
 return true;
}
void surveyTest(double dt){
 if(stage==9)return;
 struct View{V eye,aim;double angle;};
 const View shots[]={
  {{-3.,368.,115.},{-16.,86.,0.},64.},
  {{-16.,162.,2.4},{-9.,116.,5.4},73.},
  {{-20.,137.,3.3},{-42.,94.,3.4},63.},
  {{-15.,152.,2.1},{-7.7,131.,4.9},62.},
  {{-17.,118.,3.3},{62.,205.,25.},68.},
  {{-29.,312.,4.8},{63.,218.,24.},72.},
  {{30.,213.,2.35},{17.,-86.,5.4},74.},
  {{20.,47.,3.8},{12.,-153.,5.},66.},
  {{-15.,181.,58.},{-26.,309.,0.},67.},
  {{-28.,60.,63.},{-20.,-74.,0.},62.},
  {{-3.,369.,2.25},{-5.,338.,6.4},72.},
  {{-26.,157.,3.8},{-99.,164.,13.},76.},
  {{6.,43.,5.},{60.,9.,14.},66.},
  {{635.,282.,134.},{635.,239.,24.},50.},
  {{-16.,-136.,4.2},{-16.,-209.,10.},70.},
  {{-54.,-33.,69.},{15.,-61.,.2},69.}
 };
 auto fail=[&](const TCHAR* reason){UE_LOG(LogTemp,Error,TEXT("SURVEY_FAIL %s %d"),reason,shot);stage=9;FPlatformMisc::RequestExit(false);};
 if(stage==0&&shot==0){
  illuminate(0);
  if(!plazaStart()){fail(TEXT("spawn"));return;}
  const Tile* n=tiles.Find(FIntPoint(0,-1));const Tile* c=tiles.Find(FIntPoint(0,0));
  if(!n||!c){fail(TEXT("tile"));return;}
  for(double y:{-78.,-8.,8.,120.}){
   int lanes=0,fragments=0;
   for(auto& road:(y<0?n:c)->roads){
    if(road.foot||!road.one||road.a.X<1.||road.a.X>32.||FMath::Abs(road.b.X-road.a.X)>5.||
      y<FMath::Min(road.a.Y,road.b.Y)||y>=FMath::Max(road.a.Y,road.b.Y))continue;
    lanes+=road.count;fragments++;
   }
   UE_LOG(LogTemp,Display,TEXT("SURVEY_SECTION y %.1f roads %d lanes %d"),y,fragments,lanes);
   if(!priorSurvey&&(fragments!=2||lanes!=(y< -52.81?9:7))){fail(TEXT("cross section"));return;}
  }
  int found=0;
  for(auto& block:c->blocks)if((block.lo-P(58.21,160.35)).GetAbsMax()<.04){
   UE_LOG(LogTemp,Display,TEXT("SURVEY_WEST height %.2f floors %d"),block.top-block.datum,block.reported);
   if(!priorSurvey&&(FMath::Abs(block.top-block.datum-69.3)>.02||block.reported!=15)){fail(TEXT("tower"));return;}
   found++;
  }
  if(!found){fail(TEXT("missing"));return;}
  if(!priorSurvey){
   if(!plazaBlocked(P(-40.38,91.51),.26)||plazaBlocked(here(),.26)){fail(TEXT("seat"));return;}
   if(!plazaBlocked(here(),1.)||FMath::Abs(lastZ-.191)>.015){fail(TEXT("floor"));return;}
   car.heading=-PI/2.;
   Hongdae::Input walk;walk.drive=1;
   for(int j=0;j<360;j++)drive(1./30.,walk);
   if(161.-car.y<12.){fail(TEXT("walking"));return;}
   UE_LOG(LogTemp,Display,TEXT("SURVEY_WALK %.2f z %.3f"),161.-car.y,lastZ);
  }
  if(!jump(P(20.,8.),-1)){fail(TEXT("seam"));return;}
  Hongdae::Input k;k.drive=1;
  for(int i=0;i<47;i++){drive(.05,k);stream(here());}
  if(cell(here()).Y!=-1||car.speed<2.){fail(TEXT("travel"));return;}
  UE_LOG(LogTemp,Display,TEXT("SURVEY_DRIVE %.3f %.3f"),car.x,car.y);
  if(!jump(stops[25].point,25)){fail(TEXT("road"));return;}
  for(int j=0;j<55;j++){bustle(1./30.);footfall(1./30.);}
  hide=true;owner->CarBody->SetVisibility(false,true);hideHero();
 }
 if(shot>=int(UE_ARRAY_COUNT(shots))){
  UE_LOG(LogTemp,Display,TEXT("SURVEY_OK %d old %d %s"),shot,int(priorSurvey),*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 auto view=shots[shot];clock+=dt;
 FString file=review/FString::Printf(TEXT("Square_%02d.png"),shot);
 if(stage==0){
  illuminate(shot==5?2:0);
  owner->Eye->SetWorldLocationAndRotation(view.eye*100.,(view.aim-view.eye).Rotation());
  owner->Eye->SetFieldOfView(view.angle);
  stage=1;clock=0.;
 }else if(stage==1){
  if(clock>(shot==0?1.9:.72)){
   FScreenshotRequest::RequestScreenshot(file,false,false);
   stage=2;clock=0.;
  }
 }else if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>2000){
  UE_LOG(LogTemp,Display,TEXT("SURVEY_SHOT %d"),shot);stage=0;clock=0.;shot++;
 }else if(clock>15)fail(TEXT("capture"));
}
