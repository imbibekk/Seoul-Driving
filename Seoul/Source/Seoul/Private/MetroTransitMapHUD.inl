if(s.transitMap){
 const bool areas=s.areaMap,buses=s.coachMap;
 const auto& stations=s.platforms;
 const auto& zones=s.fieldAreas;
 FMetroScene::CityPaper paper(w,h,s.metroCentre,s.mapFactor);
 const double z=paper.k;
 const P origin(paper.l,paper.t);
 auto px=[&](P a){return origin+a*z;};
 const FLinearColor ocean(.009,.022,.036),sub(.021,.046,.069),hair(.061,.113,.155),cream(.99,.85,.54);
 const FLinearColor lines[]={white,{.17,.44,1.},{.085,.86,.34},{1.,.35,.046},{.06,.73,1.},{.64,.35,1.},{.91,.41,.18},{.52,.72,.092},{1.,.17,.42},{.91,.7,.32}};
 auto panel=[&](double x,double y,double dx,double dy,FLinearColor tint){DrawRect(tint,origin.X+x*z,origin.Y+y*z,dx*z,dy*z);};
 auto pin=[&](P p,FLinearColor tint,double r){
  if(p.X<25.+r||p.X>845.-r||p.Y<64.+r||p.Y>664.-r)return;
  panel(p.X-r,p.Y-r,2*r,2*r,tint);
 };
 auto write=[&](FString txt,double x,double y,FLinearColor tint,double scale=1.,double limit=380.){
  float width=0,height=0;GetTextSize(txt,width,height,nullptr,1.);
  line(txt,origin.X+x*z,origin.Y+y*z,tint,z*FMath::Min(scale,limit/FMath::Max(1.,double(width))));
 };
 auto hangul=[&](const Sign& text,double x,double y,double height,double width,FLinearColor tint){
  P p=px(P(x,y));signText(text,p.X,p.Y,width*z,height*z,tint);
 };
 auto curve=[&](const TArray<P>& vertices,bool loop,FLinearColor tint,double weight){
  for(int i=loop?0:1;i<vertices.Num();i++){
   P a=paper.mapXY(vertices[i?i-1:vertices.Num()-1]);P b=paper.mapXY(vertices[i]);
   P d=b-a;double low=0.,high=1.;
   auto clip=[&](double v,double gap){
    if(FMath::Abs(v)<1.e-6)return gap>=0.;
    if(v<0)low=FMath::Max(low,gap/v);else high=FMath::Min(high,gap/v);
    return low<=high;
   };
   if(clip(-d.X,a.X-26.)&&clip(d.X,844.-a.X)&&clip(-d.Y,a.Y-65.)&&clip(d.Y,663.-a.Y)){
    P from=px(a+d*low),to=px(a+d*high);
    DrawLine(from.X,from.Y,to.X,to.Y,tint,weight*z);
   }
  }
 };
 DrawRect(FLinearColor(.002,.006,.013,.97),0,0,w,h);
 panel(25,64,820,600,ocean);panel(861,64,394,600,ocean);
 P view=paper.focus-P(410,300)/paper.scale;
 double rx=820./paper.scale,ry=600./paper.scale;
 double x0=FMath::Max(-20000.,view.X),x1=FMath::Min(20000.,view.X+rx);
 double y0=FMath::Max(-19000.,view.Y),y1=FMath::Min(21000.,view.Y+ry);
 P start=px(paper.mapXY(P(x0,y0)));
 DrawTexture(driver->TransportBase,start.X,start.Y,(x1-x0)*z*paper.scale,(y1-y0)*z*paper.scale,
  (x0+20000.)/40000.,(y0+19000.)/40000.,(x1-x0)/40000.,(y1-y0)/40000.,FLinearColor(.82,.88,.96),BLEND_Opaque);
 panel(25,64,820,600,FLinearColor(.001,.006,.015,areas||buses?.14:.34));
 // Keep district labels at screen scale while zooming. Hide them near the cursor.
 TArray<P> written;
 for(int i=0;i<25;i++){
  if(s.ferryMap)break;
  P q=paper.mapXY(s.stops[i].point);FString label=s.stops[i].name;label.RemoveFromEnd(TEXT("-gu"));
  float width=0,height=0;GetTextSize(label,width,height,nullptr,1.);
  double offset=width*.44;
  if(q.X<30+offset||q.X>840-offset||q.Y<80||q.Y>641||(q-paper.mapXY(s.cityAim())).Size()<48.)continue;
  bool crowded=false;
  for(P a:written)if(FMath::Abs(a.X-q.X)<84.&&FMath::Abs(a.Y-q.Y)<26.){crowded=true;break;}
  if(crowded)continue;
  written.Add(q);
  write(label,q.X-offset,q.Y-8,FLinearColor(.27,.42,.55),.88);
 }
 write(s.ferryMap?TEXT("SEOUL    /    HAN RIVER"):s.signalMap?TEXT("SEOUL    /    JUNCTIONS"):buses?TEXT("SEOUL    /    CITY BUS"):areas?TEXT("SEOUL    /    CITY AREAS"):TEXT("SEOUL    /    METRO"),25,17,white,1.78);
 write(s.ferryMap?TEXT("8    PIERS    /    KST"):s.signalMap?TEXT("T-DATA    /    C-ITS"):buses?TEXT("712 BUS   +   3 RIVER"):areas?TEXT("121   SEOUL AREAS"):TEXT("LINES   1   -   9"),341,26,gray,.98,185.);
 write(s.ferryMap?TEXT("H    Metro"):TEXT("H    Hangang Bus"),548,25,mint,1.04,150.);
 write(s.signalMap?TEXT("J    Metro"):TEXT("J    Junctions"),723,25,mint,1.04,132.);
 write(areas?TEXT("Tab    Metro map"):TEXT("Tab    City areas"),875,25,mint,1.04,136);
 write(buses?TEXT("B    Metro"):TEXT("B    Buses"),1024,25,mint,1.04,105);
 write(TEXT("Esc    Close"),1158,25,gray,1.);
 #include "MetroHangangHUD.inl"
 #include "MetroSignalMapHUD.inl"
 if(buses){
  const auto& card=s.routeCard();
  for(auto& call:card.calls)if(!call.trace.IsEmpty())curve(call.trace,false,FLinearColor(.07,.46,.78),3.2);
  for(auto& call:card.calls){
   P site=paper.mapXY(call.point);
   pin(site,call.terminal()?lines[4]:call.waypoint()?cream:call.leg>=0?mint:gray,s.mapFactor>1.?3.5:2.);
  }
  const auto& selected=s.selectedBoarding();
  if(!selected.trace.IsEmpty()){
   curve(selected.trace,false,ocean,9.);
   curve(selected.trace,false,cream,5.);
   P end=paper.mapXY(selected.trace.Last());
   pin(end,ocean,8.);pin(end,white,5.);
  }
  pin(paper.mapXY(s.here()),mint,5.);
 }else if(!areas){
  for(auto& leg:s.cityLegs){
   if(!leg.source||(leg.a>leg.b&&stations[leg.a].line!=6))continue;
   auto c=lines[stations[leg.a].line];c.A=.52;
   curve(leg.curve,false,c,2.1);
  }
  for(auto& st:stations)if(st.town>=0){
   P p=paper.mapXY(st.point);
   pin(p,lines[st.line],s.mapFactor>1.?3.:2.1);
   if(st.next.Num()>2)pin(p,white,1.7);
  }
  for(int j:s.cityPlan){
   auto& leg=s.cityLegs[j];
   curve(leg.curve,false,ocean,7.2);
   curve(leg.curve,false,leg.source?lines[stations[leg.a].line]:cream,4.7);
  }
  for(int j:s.cityPlan){
   auto& leg=s.cityLegs[j];
   pin(paper.mapXY(stations[leg.b].point),white,leg.source?2.9:5.5);
  }
  int reports=0,originKind=0;
  for(const auto& st:stations)if(st.town>=0&&st.line==stations[s.arriveStation].line&&st.reportAt>0&&s.fieldNow>=st.reportAt&&s.fieldNow-st.reportAt<90000){
   P at=paper.mapXY(st.point);
   pin(at,ocean,8.5);pin(at,mint,6.5);pin(at,ocean,3.);
   ++reports;originKind=st.reportSource;
  }
  if(reports){
   panel(40,78,360,34,dark);
   panel(52,90,10,10,mint);
   write(FString::Printf(TEXT("%s   /   L%d    %d reports under 90 s"),originKind==2?TEXT("Seoul sample"):originKind?TEXT("Imported"):TEXT("Seoul"),stations[s.arriveStation].line,reports),74,86,mint,.95,317);
  }
  P fromPoint=paper.mapXY(stations[s.originStation].point);
  pin(fromPoint,ocean,8.);pin(fromPoint,mint,5.);
 }else{
  for(auto& area:zones){
   for(auto& ring:area.rings)curve(ring,true,FLinearColor(.36,.8,.69,.55),1.25);
   pin(paper.mapXY(area.centre),area.access.IsEmpty()?gray:mint,2.5);
  }
  for(auto& ring:zones[s.zoneChoice].rings)curve(ring,true,cream,3.1);
  pin(paper.mapXY(s.here()),white,5.);
 }
 P aim=paper.mapXY(s.cityAim());pin(aim,ocean,10.);pin(aim,cream,7.);pin(aim,ocean,3.);
 if(buses){
  panel(40,616,562,36,dark);
  panel(427,630,8,8,cream);write(TEXT("Route waypoint"),444,625,white,.97);
  panel(54,632,23,4,FLinearColor(.07,.46,.78));write(TEXT("BIS trace"),86,625,white,.97);
  panel(176,630,8,8,mint);write(TEXT("3D ride"),193,625,white,.97);
  panel(275,630,8,8,gray);write(TEXT("Stop on foot"),293,625,white,.97);
 }else if(!areas){
  panel(40,622,296,31,dark);
  for(int i=1;i<=9;i++){
   panel(48+i*32-32,628,21,19,lines[i]);
   write(FString::FromInt(i),55+i*32-32,629,ocean,.99);
  }
 }
 const int right=885;
 if(buses){
  const auto& card=s.routeCard();
  const auto& current=s.selectedBoarding();
  write(current.terminal()?FString(TEXT("RIVER    /    NOV 2026 RECORD")):FString(current.waypoint()?TEXT("WAYPOINT    /    "):TEXT("BUS    /    "))+s.stops[current.town].name,right,85,mint,1.03,344.);
  hangul(card.name,right,119,31,196,white);
  panel(1097,110,132,46,sub);
  write(s.sheetSearch.IsEmpty()?TEXT("Type digits"):s.sheetSearch+TEXT("_"),1110,123,s.sheetSearch.IsEmpty()?gray:mint,1.08,111);
  panel(right,177,344,1,hair);
  write(FString::Printf(TEXT("STOP    %s      /      SEQ   %d"),*current.code(),current.seq),right,198,gray,1.05);
  hangul(current.name,right,231,24,341,white);
  bool next=card.calls.IsValidIndex(s.selectedCall+1)&&card.calls[s.selectedCall+1].seq==current.seq+1;
  if(next){
   write(current.metres?FString::Printf(TEXT("NEXT    /    %d m    %s"),current.metres,current.central()?TEXT("Median bus lane"):TEXT("")):TEXT("NEXT    /    Trace unavailable"),right,281,gray,1.,340);
   hangul(card.calls[s.selectedCall+1].name,right,311,20,340,white);
  }else write(TEXT("End of this city section"),right,285,gray,1.08);
  panel(right,355,344,1,hair);
  write(current.waypoint()?TEXT("Virtual point    /    No boarding"):current.terminal()?TEXT("Pier    /    Winter timetable available"):current.fitted()?TEXT("3D ride on a matched corridor"):current.leg>=0?TEXT("3D ride on an estimated path"):TEXT("Visit this stop on foot"),right,373,cream,1.14,341);
  write(FString::Printf(TEXT("%d city calls    /    %d mapped sections"),card.calls.Num(),card.verified),right,404,gray,1.,342);
  write(TEXT("Left / Right    Route      Up / Down    Stop"),right,459,white,.99,344);
  write(TEXT("Type line digits or a five-digit stop ID"),right,488,gray,1.,344);
  write(current.terminal()?TEXT("H   Winter sailing times"):current.waypoint()?TEXT("This point marks the route only"):TEXT("R   Matched ride     W   Walk     D   Drive"),right,517,gray,1.,344);
 }else if(areas){
  auto& area=zones[s.zoneChoice];
  write(FString::Printf(TEXT("POI%03d     /     SEOUL OPEN DATA"),area.code),right,89,mint,1.);
  hangul(area.korean,right,137,33,341,white);
  write(area.label,right,190,gray,1.12,344);
  panel(right,234,344,1,hair);
  write(TEXT("AREA BOUNDARY"),right,262,gray,.96);
  write(FString::Printf(TEXT("%.1f km from your position"),(s.here()-area.centre).Size()*.001),right,292,white,1.29);
  write(area.access.IsEmpty()?TEXT("Outside the playable city"):TEXT("Arrive on foot inside this area"),right,336,cream,1.13);
  write(TEXT("Click a point or use Up / Down"),right,432,white,1.04);
  write(TEXT("Left / Right    Skip 10 areas"),right,466,gray,1.);
  write(TEXT("Mouse wheel    Zoom to selection"),right,500,gray,1.);
 }else{
  const auto& a=stations[s.originStation];const auto& b=stations[s.arriveStation];
  write(TEXT("FROM   /   NEAREST STATION"),right,86,gray,.97);
  panel(right,120,40,31,lines[a.line]);write(FString::FromInt(a.line),right+14,124,ocean,1.38);
  hangul(a.korean,right+56,120,29,272,white);
  write(TEXT("TO    /    ")+s.stops[b.town].name,right,189,gray,.97);
  panel(right,223,40,31,lines[b.line]);write(FString::FromInt(b.line),right+14,227,ocean,1.38);
  hangul(b.korean,right+56,223,29,272,white);
  panel(right,278,344,1,hair);
  FDateTime day=FDateTime(2025,1,1)+FTimespan::FromDays(s.tripDay);
  const TCHAR* labels[]={TEXT("Weekday"),TEXT("Saturday"),TEXT("Sun / holiday")};
  write(FString::Printf(TEXT("%s    %s    %s"),*day.ToString(TEXT("%Y-%m-%d")),*s.timeOnTicket(s.tripStart),labels[s.timetable.calendar[s.tripDay+1]]),right,292,mint,1.04,343);
  if(!s.cityPlan.IsEmpty()){
   FString board=s.firstTrain<0?TEXT("Walk"):s.timeOnTicket(s.firstTrain);
   write(FString::Printf(TEXT("%s   >   %s     %d min"),*board,*s.timeOnTicket(s.tripEnd),(s.tripEnd-s.tripStart+59)/60),right,323,white,1.41,344);
   write(FString::Printf(TEXT("%s%.1f km    /    %d %s    /    Wait included"),s.surveyedLength?TEXT("~"):TEXT(""),s.travelMetres*.001,s.travellingChanges,s.travellingChanges==1?TEXT("change"):TEXT("changes")),right,356,gray,.94,346);
  }
  int transfers=0;
  for(int j=0;j<s.cityPlan.Num()&&transfers<3;j++){
   auto& leg=s.cityLegs[s.cityPlan[j]];if(leg.source&&!s.newBoard(j))continue;
   const auto& st=stations[leg.source?leg.a:leg.b];
   double y=388+transfers*27;
   write(leg.source?TEXT("Change"):FString::Printf(TEXT("%d   >   %d"),stations[leg.a].line,st.line),right,y,lines[st.line],1.04,77);
   hangul(st.korean,right+81,y,18,251,white);++transfers;
  }
  if(!transfers)write(s.cityPlan.IsEmpty()?TEXT("Choose another station"):TEXT("Direct service"),right,390,cream,1.08);
  if(b.reportAt>0&&s.fieldNow-b.reportAt<90000&&s.fieldNow>=b.reportAt){
   const TCHAR* states[]={TEXT("Entering"),TEXT("Arrived"),TEXT("Departed"),TEXT("Left prior stop")};
   write(FString::Printf(TEXT("%s   /   %s    %lld s ago"),b.reportSource==2?TEXT("Sample"):b.reportSource==1?TEXT("Import"):TEXT("Train"),states[b.report],static_cast<long long>((s.fieldNow-b.reportAt)/1000)),right,485,mint,1.);
  }else write(TEXT("[  ]   15 min      Shift + [  ]   Day"),right,485,gray,1.);
  write(TEXT("Left / Right   District     Up / Down   Stop"),right,516,gray,.97,345);
 }
 if(s.leavingCity){
  int next=-1;P current=paper.mapXY(s.cityPosition(next));
  pin(current,ocean,11.);pin(current,white,8.);pin(current,mint,5.);
  panel(right,558,344,5,hair);panel(right,558,344*s.transitElapsed/s.tripLength(),5,mint);
  write(TEXT("NEXT"),right,591,gray,.97);hangul(stations[next].korean,right+60,586,24,262,white);
  write(TEXT("Enter    Skip ride"),right,626,gray,.97);
 }else{
  bool ready=buses?true:areas?!zones[s.zoneChoice].access.IsEmpty():!s.cityPlan.IsEmpty();
  if(!buses&&!areas&&!s.signalMap&&!s.ferryMap)
   write(s.recentHall()>=0?TEXT("I   Visit hall      R   Last station"):TEXT("I    Visit station hall"),right+3,641,mint,.99,334);
  panel(right,569,344,62,ready?mint:sub);
  write(s.transitError>0.?(buses?TEXT("Unavailable for this stop"):TEXT("No accessible entrance")):buses?(s.selectedBoarding().waypoint()?TEXT("Enter     Next street stop"):s.selectedBoarding().terminal()?TEXT("Enter     Winter service"):s.selectedBoarding().leg>=0?TEXT("Enter     Ride this bus"):TEXT("Enter     Walk to stop")):ready?(areas?TEXT("Enter     Walk here"):TEXT("Enter     Ride to station")):TEXT("Preview only"),right+20,588,ready?ocean:gray,1.3,308);
 }
 write(buses?TEXT("Seoul Open Data   /   Nov 2026 stops    +    Seoul T-Data BIS   /   Dec 2026"):areas?TEXT("Seoul Open Data Plaza   /   City data boundaries     2026"):TEXT("Seoul Metro   /   Sep 2025 local timetable    +    OpenStreetMap contributors"),
  25,680,gray,.98,780);
 write(buses?TEXT("Missing traces left open"):areas?TEXT("Highlighted area   /   Selected"):TEXT("Replay   /   Line transfer ~3 min"),905,680,gray,.98,345);
 return;
}
