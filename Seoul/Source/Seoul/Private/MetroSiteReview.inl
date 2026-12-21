bool siteReview=false;
TArray<int> siteList,profileList;
int siteGood=0;
void siteCheck(){
 if(stage==99)return;
 if(!stage){
  FString filter;
  FParse::Value(FCommandLine::Get(),TEXT("FilterSites="),filter);
  if(!filter.IsEmpty())filter=TEXT("+")+filter+TEXT("+");
  for(int i=0;i<monitored.Num();i++){
   if(filter.IsEmpty()||filter.Contains(FString::Printf(TEXT("+%d+"),monitored[i].site)))siteList.Add(i);
  }
  siteList.Sort([&](int a,int b){
   P p=monitored[a].centre,q=monitored[b].centre;
   int x=FMath::FloorToInt(p.Y/800.),y=FMath::FloorToInt(q.Y/800.);
   return x!=y?x<y:(x%2?p.X<q.X:p.X>q.X);
  });
  if(FParse::Param(FCommandLine::Get(),TEXT("ReviewApproaches"))){
   TArray<int> expanded;
   for(int i:siteList)for(int link:monitored[i].speedLinks){
    expanded.Add(i);profileList.Add(link);
   }
   siteList=MoveTemp(expanded);
   pulseHour(3056);
  }
  stage=1;
 }
 if(shot>=siteList.Num()){
  UE_LOG(LogTemp,Display,TEXT("SITE_END visits %d pass %d"),shot,siteGood);
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 const auto& test=monitored[siteList[shot++]];
 const int preference=profileList.IsEmpty()?-1:profileList[shot-1];
 bool ok=fieldStart(test.site,preference);
 P begin=here(),dir(cos(car.heading),sin(car.heading));
 if(preference>=0){
  int linkEdge=network.snap(xy(begin),xy(dir),10.,lastZ).id;
  const int* measured=fieldRoad.Find(linkEdge);
  UE_LOG(LogTemp,Display,TEXT("PROFILE_TEST %d %d %d %d"),shot,test.site,preference,measured?*measured:-1);
 }
 double dist=(begin-test.centre).Size();
 bool clear=free(begin,.98)&&!reserved(begin,1.05,dir);
 Hongdae::Input accelerator;accelerator.drive=1.;
 if(ok)for(int i=0;i<30;i++)drive(.033,accelerator);
 double stride=(here()-begin).Size();
 if(ok&&clear&&dist<96.&&stride>.85&&!car.walking){
  UE_LOG(LogTemp,Display,TEXT("SITE_OK %d %d %.2f %.2f"),shot,test.site,dist,stride);
  ++siteGood;
 }else UE_LOG(LogTemp,Warning,TEXT("SITE_ERR %d site %d ready %d clear %d dist %.2f stride %.2f"),shot,test.site,int(ok),int(clear),dist,stride);
 if(shot%22==0&&GEngine)GEngine->ForceGarbageCollection(false);
}
