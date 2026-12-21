// Capture one repeatable, connected street scene per district, with optional
// one-shot samples. Raw reports stay in the private live-session directory.
int tourMatched=0,tourReceived=0,tourWalks=0,tourAddresses=0,tourProfiles=0;
void checkDistrictTour(){
 if(stage==3){
  if(shot<24&&FPlatformTime::Seconds()-fieldStartTime<15.8)return;
  stage=2;
 }
 if(stage==2){
  if(++shot>=25){
   UE_LOG(LogTemp,Display,TEXT("TOUR_END %d sites %d profiles %d packets %d matched %d walks %d addresses  %s"),
    shot,tourProfiles,tourReceived,tourMatched,tourWalks,tourAddresses,*review);
   stage=99;FPlatformMisc::RequestExit(false);return;
  }
  stage=0;
 }
 if(!stage){
  if(!shot)pulseHour(3056);
  openCity(false);openSignals();tourPick(shot);
  const auto& selected=monitored[chosenSite];
  if(selected.district!=shot||!allowedPin(chosenSite)||!driveToPin()){
   UE_LOG(LogTemp,Error,TEXT("FIELD_ERR tour visit %d"),shot);
   FPlatformMisc::RequestExit(false);stage=99;return;
  }
  leaveSignals();transitMap=false;hide=false;showKeys=false;headView=false;fieldInfo=true;
  mailLabel.ids.Reset();
  fieldStartTime=FPlatformTime::Seconds();stage=1;ticks=0;
 }
 bustle(.033);footfall(.033);camera(.033);skyGrade(.033);rainField(.033);leafFall(.033);++ticks;
 if(ticks<38)return;
 if(!feedFolder.IsEmpty()&&FPlatformTime::Seconds()-fieldStartTime<4.5)return;
 const auto& pin=monitored[tourPins[shot]];
 int walk=0;
 for(const auto& entry:walkSignals)if(entry.Value.X==tourPins[shot]&&pin.packet.walking(entry.Value.Y,fieldNow)>=0)++walk;
 auto* currentProfile=fieldRoad.Find(fieldEdge);
 bool received=pin.packet.sent&&fieldNow-pin.packet.sent<=12000;
 bool addr=!mailLabel.ids.IsEmpty()&&(here()-mailPoint).Size()<120.;
 tourReceived+=int(received);tourMatched+=int(pin.matches>0);tourWalks+=int(walk>0);tourAddresses+=int(addr);
 bool recorded=currentProfile&&hourReading(*currentProfile)>0.;
 if(!recorded||*currentProfile!=pin.speedLinks[tourSpeed[shot]])UE_LOG(LogTemp,Warning,TEXT("TOUR_PROFILE_MISMATCH %d %d"),pin.site,currentProfile?*currentProfile:-1);
 if(recorded)++tourProfiles;
 if(activeSite()!=pin.site)UE_LOG(LogTemp,Warning,TEXT("TOUR_SITE_MISMATCH %d %d"),pin.site,activeSite());
 UE_LOG(LogTemp,Display,TEXT("TOUR_STOP %d %d %d %d %d %d %d %d %d"),
  shot,pin.site,activeSite(),recorded?*currentProfile:-1,int(received),pin.matches,walk,int(addr),int(fieldNow/1000));
 FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("District_%02d.png"),shot+1),false,false);
 // Leave enough gap for the session-wide request ceiling, even with more than one game.
 stage=feedFolder.IsEmpty()?2:3;
}
