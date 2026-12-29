if(s.hallIndex>=0){
 if(s.hallMutedHUD)return;
 const auto& platform=s.platforms[s.hallIndex];
 const double k=FMath::Min(w/1280.,h/720.);
 const double l=29*k,top=26*k;
 DrawRect(dark,l,top,373*k,116*k);
 DrawRect(mint,l,top,4*k,116*k);
 line(FString::Printf(TEXT("LINE  %d"),platform.line),l+18*k,top+17*k,mint,1.11*k);
 signText(platform.korean,l+102*k,top+9*k,242*k,32*k,white);
 if(s.hallNext>=0){
  line(TEXT("Next    ")+s.timeOnTicket(s.hallTrain),l+18*k,top+52*k,white,k);
  signText(s.platforms[s.hallNext].korean,l+166*k,top+43*k,187*k,26*k,mint);
 }else line(TEXT("No scheduled departure in range"),l+18*k,top+52*k,gray,k);
 line(FString::Printf(TEXT("Modeled hall     /     2025 replay     /     Visit %d"),s.hallVisits),l+18*k,top+84*k,gray,.94*k);
 DrawRect(dark,(w-754*k)*.5,h-76*k,754*k,49*k);
 line(s.hallSaved?TEXT("W S  Walk     A D  Turn     Arrows  Sidestep     M  Trains     B  Hide     Esc  Street"):
  TEXT("Visit history unavailable     /     M  Trains     Esc  Street"),(w-716*k)*.5,h-61*k,white,1.025*k);
 return;
}
if(!s.hide&&!s.map&&!s.photo&&s.car.walking&&!s.aerial&&!s.job.live()&&!s.withBus&&!s.riding&&!s.onTrain&&!s.onBoat&&!s.routing()){
 int id=s.nearestHall(s.here());
 if(id>=0){
  const double k=FMath::Min(w/1280.,h/720.);
  DrawRect(dark,w*.5-202*k,h*.165,404*k,44*k);
  line(FString::Printf(TEXT("Shift + E    Station hall     /    Line %d"),s.platforms[id].line),w*.5-190*k,h*.165+13*k,mint,k);
  signText(s.platforms[id].korean,w*.5+68*k,h*.165+8*k,125*k,25*k,white);
 }
}
