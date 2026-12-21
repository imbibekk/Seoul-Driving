UProceduralMeshComponent* winterLights=nullptr;
void sceneLights(){
 bool active=year25&&dateIndex>=0&&demand.festival;
 if(winterLights){winterLights->SetVisibility(active);return;}
 if(!active)return;
 // Original decorative pin lights on the actual planting beds, only during festival hours.
 Builder b(V(0.,140.,0.));
 for(auto& tree:plazaTrees){
  P p=tree.p;
  for(int i=0;i<28;i++){
   double a=.69*i+p.Y;
   b.box(i%6?Light:AmberLight,p+P(cos(a),sin(a))*.221,.59+.093*i,.084,.084,.076);
  }
  for(int i=0;i<26;i++){
   double a=2.4*i+p.X;
   P offset=P(cos(a),sin(a))*(.61+.51*cos(2.37*i));
   b.box(i%3?Light:AmberLight,p+offset,3.18+.73*sin(a*3.1),.107,.107,.098);
  }
 }
 winterLights=b.finish(owner,false);
}
void switchYear(bool yes){
 if(year25==yes)return;
 dateIndex=-1;previousDay=-2;year25=yes;
 Swap(archive,alternateSky);Swap(snowYear,alternateSnow);sceneLights();
}
void pulseHour(int value,bool replaceActors=true){
 switchYear(true);moment=((value%8760)+8760)%8760;
 loadFieldHours(moment);
 setHour(moment+(moment>=1416?24:0));
 pulseRefresh=0.;litCentre=P(1.e8,1.e8);sampleDemand(0.);
 if(replaceActors&&!riding&&!job.live()){
  resetPeople();resetZebras();generation=0;refill=0;
  for(auto& m:traffic)m.retire();
 }
 tickHour=0.;localChanges++;
 UE_LOG(LogTemp,Display,TEXT("PULSE_KST %d station %d boarding %d alighting %d walkers %d cars %d festival %d events %d wet %.2f"),moment,demand.code,demand.on,demand.off,demand.people,demand.cars,int(demand.festival),demand.events,archive[dateIndex].total);
}
FString momentLabel()const{
 const auto date=FDateTime(2025,1,1)+FTimespan::FromHours(moment);
 const TCHAR* week[]={TEXT("Mon"),TEXT("Tue"),TEXT("Wed"),TEXT("Thu"),TEXT("Fri"),TEXT("Sat"),TEXT("Sun")};
 return FString::Printf(TEXT("%s   %s   KST"),week[(moment/24+2)%7],*date.ToString(TEXT("%Y-%m-%d   %H:00")));
}
bool pulseControl(APlayerController* pc,double dt){
 bool toggleClock=pc->WasInputKeyJustPressed(EKeys::Backslash);
 int hop=int(pc->WasInputKeyJustPressed(EKeys::RightBracket))-int(pc->WasInputKeyJustPressed(EKeys::LeftBracket));
 if(toggleClock){
  if(!year25||dateIndex<0)pulseHour(moment);
  autoHour=!autoHour;tickHour=0.;
  flash(autoHour?TEXT("Time replay     1 hour / 60 seconds"):TEXT("Time replay paused"));return true;
 }
 if(hop){
  autoHour=false;
  if(pc->IsInputKeyDown(EKeys::LeftShift)||pc->IsInputKeyDown(EKeys::RightShift))pulseHour(moment+hop);
  else if(pc->IsInputKeyDown(EKeys::LeftControl)||pc->IsInputKeyDown(EKeys::RightControl))pulseHour(moment+hop*24);
  else{scenePick=(scenePick+hop+7)%7;pulseHour(sceneHours[scenePick]);}
  return true;
 }
 if(year25&&autoHour&&(tickHour+=FMath::Min(dt,.3))>=60.)pulseHour(moment+1,false);
 return false;
}
