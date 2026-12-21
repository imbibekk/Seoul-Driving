// Searchable access to the C-ITS inventory. Previewing a pin never makes an API request.
bool signalMap=false,siteMissing=false;
int chosenSite=0,siteSpeed=0,siteHour=0,siteFilter=0;
double junctionTimer=0.;
FString junctionDigits;
bool allowedPin(int i)const{
 const auto& x=monitored[i];
 return siteFilter==3?tourPins[x.district]==i:siteFilter==1?x.walkLinks>0:siteFilter==2?!x.speedLinks.IsEmpty():true;
}
void pickPin(int i){
 chosenSite=i;siteSpeed=siteFilter==3?tourSpeed[monitored[i].district]:0;transitError=0.;siteMissing=false;
}
void openSignals(int id=0){
 signalMap=true;areaMap=coachMap=false;
 siteFilter=0;siteHour=year25?moment:3056;loadFieldHours(siteHour);junctionDigits.Reset();
 int i=0;double cost=1.e20;
 for(int j=0;j<monitored.Num();j++){
  double sq=(monitored[j].centre-here()).SizeSquared();
  if(sq<cost){cost=sq;i=j;}
 }
 if(auto* preferred=bySite.Find(id))i=*preferred;
 pickPin(i);
 int atEdge=network.snap(xy(here()),{cos(car.heading),sin(car.heading)},10.,lastZ).id;
 if(auto* link=fieldRoad.Find(atEdge)){
  int local=monitored[i].speedLinks.Find(*link);
  if(local>=0)siteSpeed=local;
 }
 mapFactor=1.;metroCentre=P(0.,1000.);
}
void tourPick(int town){
 siteFilter=3;junctionDigits.Reset();pickPin(tourPins[town]);
 mapFactor=1.;metroCentre=P(0.,1000.);
}
void leaveSignals(){
 if(signalMap&&year25)loadFieldHours(moment);
 signalMap=false;
}
void browseSites(APlayerController* pc,int stepBy,int across,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 const FKey keys[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
 junctionTimer-=dt;
 if(junctionTimer<0.){junctionDigits.Reset();siteMissing=false;}
 bool typed=false;
 if(hit(EKeys::BackSpace)&&!junctionDigits.IsEmpty()){junctionDigits.LeftChopInline(1);typed=true;}
 for(int k=0;k<10;k++)if(hit(keys[k])){
  if(junctionDigits.Len()>=5)junctionDigits.Reset();
  junctionDigits+=FString::FromInt(k);typed=true;
 }
 if(typed){
  junctionTimer=5.;siteFilter=0;siteMissing=false;
  if(!junctionDigits.IsEmpty()){
   int pick=-1;double best=1.e20;
   for(int i=0;i<monitored.Num();i++){
    FString number=FString::FromInt(monitored[i].site);
    if(!number.StartsWith(junctionDigits))continue;
    double cost=(number==junctionDigits?0.:1.e6)+(here()-monitored[i].centre).Size();
    if(cost<best){best=cost;pick=i;}
   }
   if(pick>=0)pickPin(pick);
   else siteMissing=true;
  }
 }
 if(hit(EKeys::T)){
  if(siteFilter==3)siteFilter=0;
  else tourPick(monitored[chosenSite].district);
  return;
 }
 if(siteFilter==3&&stepBy&&!across){across=stepBy;stepBy=0;}
 bool filter=hit(EKeys::F);
 if(filter)siteFilter=siteFilter==3?0:(siteFilter+1)%3;
 if(across||stepBy||filter){
  junctionDigits.Reset();
  int town=(monitored[chosenSite].district+25+across)%25;
  int picked=-1;double best=1.e20;
  int n=monitored.Num();
  for(int j=0;j<n;j++){
   int k=stepBy?(chosenSite+stepBy*(j+1)+n)%n:j;
   if(monitored[k].district!=town||!allowedPin(k))continue;
   if(stepBy){picked=k;break;}
   double cost=(monitored[k].centre-(across?stops[town].point:monitored[chosenSite].centre)).SizeSquared();
   if(cost<best){best=cost;picked=k;}
  }
  if(picked>=0)pickPin(picked);
 }
 if(hit(EKeys::R)){
  int n=monitored[chosenSite].speedLinks.Num();
  if(n)siteSpeed=(siteSpeed+1)%n;
 }
 int turn=int(hit(EKeys::RightBracket))-int(hit(EKeys::LeftBracket));
 if(turn){
  int amount=(pc->IsInputKeyDown(EKeys::LeftShift)||pc->IsInputKeyDown(EKeys::RightShift))?24:1;
  siteHour=(siteHour+amount*turn+8760)%8760;loadFieldHours(siteHour);
 }
}
bool driveToPin(){
 if(siteMissing)return false;
 int id=monitored[chosenSite].site;
 auto& links=monitored[chosenSite].speedLinks;
 int preferred=links.IsValidIndex(siteSpeed)?links[siteSpeed]:-1;
 if(!fieldStart(id,preferred))return false;
 if(!year25||moment!=siteHour)pulseHour(siteHour);
 else loadFieldHours(moment);
 fieldInfo=true;hide=false;showKeys=false;
 if(preferred>=0){
  auto* currentSpeed=fieldRoad.Find(network.snap(xy(here()),{cos(car.heading),sin(car.heading)},10.,lastZ).id);
  if(!currentSpeed||*currentSpeed!=preferred)flash(TEXT("Starting on a nearby approach"));
 }
 return true;
}
