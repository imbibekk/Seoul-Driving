// Seoul BIS, ordered by line and stop sequence. Empty traces stay empty.
struct BusCall {
 int seq=0,node=0,ars=0,town=-1,leg=-1,metres=0,flags=0,section=0;
 P point=P::ZeroVector;
 Sign name;
 TArray<P> trace;
 bool waypoint()const{return (flags&8)!=0;}
 bool terminal()const{return (flags&16)!=0;}
 bool street()const{return !(flags&24);}
 bool fitted()const{return (flags&1)!=0;}
 bool central()const{return (flags&2)!=0;}
 FString code()const{return ars>=0?FString::Printf(TEXT("%05d"),ars):FString::FromInt(node);}
};
struct BusSheet{
 int number=0;
 FString digits;
 Sign name;
 TArray<BusCall> calls;
 int verified=0;
};
TArray<BusSheet> busSheets;
bool coachMap=false;
int selectedSheet=0,selectedCall=0;
FString sheetSearch;
double sheetTimeout=0.;
bool readBusMap(){
 Bytes f;
 if(!f.load(TEXT("Field/Bus.bin"),true)||f.i()!=0x42555333)return false;
 int n=f.i(),total=0,shapes=0,fits=0,running=0;
 TSet<int> nonStreet;
 if(n<1||n>1500)return false;
 for(int i=0;i<n;i++){
  auto& sheet=busSheets.AddDefaulted_GetRef();
  sheet.number=f.i();int count=f.i();
  if(count<1||count>500||!fieldString(f,sheet.digits,f.i())||!fieldWords(f,sheet.name,f.get<uint8>()))return false;
  total+=count;
  for(int j=0;j<count;j++){
   auto& call=sheet.calls.AddDefaulted_GetRef();
   call.seq=f.i();call.node=f.i();call.ars=f.i();call.town=f.i();call.point=f.point();
   call.leg=f.i();call.metres=f.i();call.flags=f.i();call.section=f.i();int points=f.i();
   if(call.town<0||call.town>=25||points<0||points>=2000||points==1||call.flags<0||call.flags>23||
     (points==0)!=(call.metres==0)||!fieldWords(f,call.name,f.get<uint8>()))return false;
   if(!call.street()){
    if(call.leg>=0)return false;
    nonStreet.Add(call.node);
   }
   if(points){++sheet.verified;++shapes;}
   for(int k=0;k<points;k++)call.trace.Add(f.point());
   int limits=f.i();if(limits<0||limits>128)return false;
   if(call.leg<0){if(limits||call.fitted())return false;continue;}
   if(!lines.IsValidIndex(call.leg))return false;
   auto& leg=lines[call.leg];
   if(leg.route!=sheet.number||leg.seq!=call.seq||leg.from!=call.node||leg.cityRoute!=-1)return false;
   leg.cityRoute=i;leg.cityCall=j;
   if(call.fitted())++fits;
   if(limits)++running;
   for(int k=0;k<limits;k++){
    BusPace seg{f.f(),f.f(),f.i()};
    if(seg.start<0||seg.end>1.00001||seg.end<=seg.start||seg.index<0||seg.index>=fieldProfiles)return false;
    leg.profiles.Add(seg);
   }
  }
 }
 // Keep original geometry IDs stable for fixtures and regression tests.
 // Block through-rides too if the next segment ends at a virtual node.
 int disabled=0;
 for(auto& leg:lines){
  bool skip=nonStreet.Contains(leg.from)||nonStreet.Contains(leg.to);
  if(leg.passenger()==skip)return false;
  if(skip)++disabled;
  if(skip||(leg.next>=0&&!lines[leg.next].passenger()))leg.next=-1;
 }
 UE_LOG(LogTemp,Display,TEXT("FIELD_STOPS excluded %d playable %d"),disabled,lines.Num()-disabled);
 UE_LOG(LogTemp,Display,TEXT("FIELD_BUS lines %d calls %d traced %d matched %d traffic %d"),n,total,shapes,fits,running);
 return f.n==f.b.Num();
}
const BusSheet& routeCard()const{return busSheets[selectedSheet];}
const BusCall& selectedBoarding()const{return routeCard().calls[selectedCall];}
void closestCall(int sheetIndex){
 selectedSheet=sheetIndex;
 double best=1.e20;
 for(int i=0;i<routeCard().calls.Num();i++){
  const auto& v=routeCard().calls[i];
  double score=(v.point-here()).Size()+(!v.fitted()?65.:0.);
  if(score<best){best=score;selectedCall=i;}
 }
}
void selectCoach(int leg=-1){
 areaMap=false;coachMap=true;sheetSearch.Reset();sheetTimeout=0.;transitError=0.;
 if(!lines.IsValidIndex(leg)||!lines[leg].passenger()){
  leg=-1;double best=1.e20;
  for(int i=0;i<lines.Num();i++){
   const auto& item=lines[i];
   if(!item.passenger())continue;
   const auto& call=busSheets[item.cityRoute].calls[item.cityCall];
   double score=(call.point-here()).Size()+(!call.fitted()?120.:0.);
   if(score<best){leg=i;best=score;}
  }
 }
 if(leg<0)return;
 selectedSheet=lines[leg].cityRoute;selectedCall=lines[leg].cityCall;
 mapFactor=2.2;metroCentre=selectedBoarding().point;
}
void coachJumpTo(int number,int ars){
 for(int i=0;i<busSheets.Num();i++)if(busSheets[i].digits==FString::FromInt(number)){
  closestCall(i);
  for(int j=0;j<routeCard().calls.Num();j++)if(routeCard().calls[j].ars==ars){selectedCall=j;break;}
  break;
 }
 metroCentre=selectedBoarding().point;
}
// ARS alone can be shared by two visits to the same stop. The launch
// guide uses the original route ID and stop sequence from the city workbook.
bool coachBySequence(int routeId,int sequence){
 for(int i=0;i<busSheets.Num();i++){
  const auto& sheet=busSheets[i];
  if(sheet.number!=routeId)continue;
  for(int j=0;j<sheet.calls.Num();j++){
   const auto& call=sheet.calls[j];
   if(call.seq!=sequence||!call.street())continue;
   selectedSheet=i;selectedCall=j;metroCentre=call.point;
   if(!checking)UE_LOG(LogTemp,Display,TEXT("ROUTES_BUS %d seq %d node %d leg %d"),sheet.number,call.seq,call.node,call.leg);
   return true;
  }
 }
 return false;
}
bool advanceToStreet(){
 const auto& calls=routeCard().calls;
 for(int n=1;n<calls.Num();++n){
  int idx=(selectedCall+n)%calls.Num();
  if(calls[idx].street()){selectedCall=idx;metroCentre=calls[idx].point;return true;}
 }
 return false;
}
void browseCoaches(APlayerController* pc,int stepSize,int across,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 const FKey digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
 sheetTimeout-=dt;
 if(sheetTimeout<0.)sheetSearch.Reset();
 bool update=false;
 if(hit(EKeys::BackSpace)&&!sheetSearch.IsEmpty()){sheetSearch.LeftChopInline(1);update=true;}
 for(int k=0;k<10;k++)if(hit(digits[k])){
  if(sheetSearch.Len()>=5)sheetSearch.Reset();
  sheetSearch+=FString::FromInt(k);update=true;
 }
 if(update){
  sheetTimeout=4.;int best=-1,ordinal=-1;double distance=1.e20;
  for(int i=0;i<busSheets.Num();i++){
   auto& card=busSheets[i];
   if(sheetSearch.Len()==5){
    for(int j=0;j<card.calls.Num();j++){
     auto& item=card.calls[j];
     if(item.ars!=FCString::Atoi(*sheetSearch))continue;
     double score=(i==selectedSheet?0.:1.e4)+(item.fitted()?0.:1.e3)+(item.leg>=0?0.:500.);
     if(score<distance){distance=score;ordinal=j;best=i;}
    }
   }else if(card.digits.StartsWith(sheetSearch)){
    double penalty=card.digits==sheetSearch?0.:1.e5;
    for(auto& item:card.calls){
     double score=(item.point-here()).Size()+penalty;
     if(score<distance){best=i;distance=score;}
    }
   }
  }
  if(best>=0){closestCall(best);if(ordinal>=0)selectedCall=ordinal;transitError=0.;}
  else transitError=1.8;
 }
 if(across){
  int n=busSheets.Num();closestCall((selectedSheet+across+n)%n);sheetSearch.Reset();
 }
 if(stepSize){
  int n=routeCard().calls.Num();
  selectedCall=(selectedCall+stepSize+n)%n;
 }
 if(hit(EKeys::R)){
  auto& calls=routeCard().calls;
  for(int scan=1;scan<=calls.Num();scan++){
   int i=(selectedCall+scan)%calls.Num();
   if(calls[i].leg>=0&&calls[i].fitted()){selectedCall=i;return;}
  }
  transitError=2.;
 }
}
