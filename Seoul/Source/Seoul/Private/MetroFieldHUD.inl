if(s.fieldInfo&&!s.showKeys&&!s.aerial&&!s.job.live()&&!s.routing()&&!s.withBus&&!s.riding&&!s.onBoat&&!s.onTrain&&s.bayIndex<0){
 const double fx=w-322*f,fy=(s.year25&&s.dateIndex>=0?115.:23.)*f;
 bool address=!s.mailLabel.ids.IsEmpty()&&(s.here()-s.mailPoint).Size()<120.;
 bool live=!s.feedFolder.IsEmpty();
 const auto* localSite=s.monitored.IsValidIndex(s.fieldSite)?&s.monitored[s.fieldSite]:nullptr;
 bool named=localSite&&!localSite->title.ids.IsEmpty();
 int receivedWalk=0,currentWalk=0;
 if(localSite&&live)for(int d=0;d<8;d++){
  int stageNow=localSite->packet.walking(d,s.fieldNow);
  if(stageNow>=0)++receivedWalk;
 }
 if(receivedWalk>0)for(const auto& junction:s.junctions){
  if(!junction.lane||s.jobStripe(junction.lane->p))continue;
  auto* key=s.walkSignals.Find(junction.lane->siteIndex);
  if(key&&key->X==s.fieldSite&&localSite->packet.walking(key->Y,s.fieldNow)>=0)++currentWalk;
 }
 auto* profile=s.fieldRoad.Find(s.fieldEdge);
 double panelH=100+(profile?24:0)+(named?24:0)+(receivedWalk?22:0)+(address?25:0)+(live?22:0);
 DrawRect(dark,fx,fy,298*f,panelH*f);DrawRect(FLinearColor(.18,.65,1.),fx,fy,3*f,panelH*f);
 auto label=[&](FString text,double y,FLinearColor tone,double scale=1.){
  float wide=0,high=0;GetTextSize(text,wide,high,nullptr,1.);
  line(text,fx+15*f,fy+y*f,tone,f*FMath::Min(scale,269./FMath::Max(1.,double(wide))));
 };
 const auto* localArea=s.fieldAreas.IsValidIndex(s.fieldZone)?&s.fieldAreas[s.fieldZone]:nullptr;
 FString districtLabel=s.current>=0&&s.stops.IsValidIndex(s.current)?s.stops[s.current].name:TEXT("Seoul");
 label(localArea?localArea->label:districtLabel,8.,white,1.15);
 double speed=s.year25?s.directPace(s.fieldEdge,s.demand.slot):0.;
 bool measured=profile&&s.hourReading(*profile)>0.;
 FString roadInfo=speed>0.?FString::Printf(TEXT("%s   /   %.1f km/h"),measured?TEXT("TOPIS recorded"):TEXT("2025 mean"),speed):
  s.year25?TEXT("2025   /   Area traffic model"):TEXT("Simulated traffic");
 if(profile&&s.recentPace(*profile)>0.)roadInfo=FString::Printf(TEXT("Seoul   /   %.1f km/h    %lld min ago"),speed,static_cast<long long>((s.fieldNow-s.trafficStamp)/60000));
 label(roadInfo,32.,gray,.97);
 bool fresh=localSite&&localSite->matches>0;
 FString signal=localSite?FString::Printf(TEXT("Junction %d    /    Simulated"),localSite->site):TEXT("Local signal cycle");
 if(fresh)signal=FString::Printf(TEXT("C-ITS   %d    /    %d %s    %lld s ago"),localSite->site,localSite->matches,localSite->matches==1?TEXT("axis"):TEXT("axes"),
  static_cast<long long>(FMath::Max<int64>(0,s.fieldNow-localSite->packet.sent)/1000));
 label(signal,54.,fresh?mint:gray,.96);
 FString zoneNote=localArea?FString::Printf(TEXT("POI%03d    /    Seoul Open Data"),localArea->code):TEXT("Seoul    /    T-Data  +  TOPIS");
 if(s.recentCrowd()>=0){
  const TCHAR* levels[]={TEXT("Quiet"),TEXT("Moderate"),TEXT("Busy"),TEXT("Crowded")};
  zoneNote=FString::Printf(TEXT("POI%03d   /   %s   %lld min ago"),localArea?localArea->code:0,levels[s.recentCrowd()],static_cast<long long>((s.fieldNow-s.crowdAt)/60000));
 }
 label(zoneNote,76.,gray,.88);
 double yy=98.;
 if(named){
  label(TEXT("Site"),yy+3.,gray,.84);
  signText(localSite->title,fx+67*f,fy+yy*f,215*f,18*f,white);
  yy+=24.;
 }
 if(profile){
  label(TEXT("Road"),yy+3.,gray,.84);
  signText(s.topisRoads[*profile].name,fx+67*f,fy+yy*f,215*f,18*f,white);
  yy+=24.;
 }
 if(receivedWalk){
  label(FString::Printf(TEXT("Walk signals    %d observed    /    %d linked"),receivedWalk,currentWalk),yy,mint,.91);
  yy+=22.;
 }
 if(address){
  line(s.mailRoad?TEXT("VWorld"):TEXT("Parcel"),fx+15*f,fy+(yy+3.)*f,mint,.84*f);
  signText(s.mailLabel,fx+67*f,fy+yy*f,215*f,18*f,white);
 }
 if(live)label(TEXT("Reference only   /   Signals may lag"),panelH-22,FLinearColor(1.,.73,.42),.88);
}
