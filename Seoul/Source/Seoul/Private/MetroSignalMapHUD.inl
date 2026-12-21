// T-Data site index and TOPIS hourly replay, independent from today's packets.
if(s.signalMap){
 const auto& focus=s.monitored[s.chosenSite];
 int townCount=0,pinCount=0;
 for(int j=0;j<s.monitored.Num();++j){
  if(!s.allowedPin(j))continue;
  const auto& entry=s.monitored[j];
  P p=paper.mapXY(entry.centre);
  bool local=entry.district==focus.district;
  bool matched=entry.axis[0]>=0||entry.axis[1]>=0;
  pin(p,matched?(local?mint:FLinearColor(.094,.42,.43)):(local?gray:FLinearColor(.18,.25,.34)),s.siteFilter==3?4.5:local?2.75:1.55);
  ++pinCount;if(local)++townCount;
 }
 P aim=paper.mapXY(focus.centre);
 pin(paper.mapXY(s.here()),white,4.5);
 pin(aim,ocean,11.);pin(aim,cream,8.);pin(aim,ocean,4.);
 if(aim.X>=33&&aim.X<836&&aim.Y>69&&aim.Y<652){
  double bar=FMath::Min(258.,focus.title.ids.Num()*16.+22.);
  double x=FMath::Clamp(aim.X-bar*.5,32.,838.-bar),y=aim.Y>128?aim.Y-50.:aim.Y+16.;
  panel(x,y,bar,32.,dark);hangul(focus.title,x+11.,y+7.,17.,bar-22.,white);
 }
 panel(40,614,545,39,dark);
 panel(598,614,230,39,dark);
 write(s.siteFilter==3?TEXT("T    Exit district tour"):TEXT("T    Tour all 25 districts"),615,624,mint,1.05,203.);
 panel(53,630,8,8,mint);write(TEXT("Matched approach"),70,624,white,.93);
 panel(211,630,8,8,gray);write(TEXT("Simulated"),228,624,white,.93);
 panel(326,630,8,8,cream);write(TEXT("Selected"),343,624,white,.93);
 write(FString::Printf(TEXT("%d sites"),pinCount),477,624,gray,.93,96.);
 int axes=int(focus.axis[0]>=0)+int(focus.axis[1]>=0);
 const int x=885;
 write(FString::Printf(TEXT("%s    /    SITE   %d"),*s.stops[focus.district].name,focus.site),x,84,mint,1.04,238.);
 panel(1122,78,107,32,sub);
 write(s.junctionDigits.IsEmpty()?TEXT("Type ID"):s.junctionDigits+TEXT("_"),1134,85,s.siteMissing?cream:s.junctionDigits.IsEmpty()?gray:mint,1.,87.);
 hangul(focus.title,x,126.,30.,340.,white);
 write(FString::Printf(TEXT("%d through %s    /    %d walk %s"),axes,axes==1?TEXT("axis"):TEXT("axes"),focus.walkLinks,focus.walkLinks==1?TEXT("link"):TEXT("links")),x,173,gray,1.,339.);
 panel(x,206,344,1,hair);
 const auto day=FDateTime(2025,1,1)+FTimespan::FromHours(s.siteHour);
 write(TEXT("TOPIS    /    ")+day.ToString(TEXT("%Y-%m-%d    %H:00"))+TEXT(" KST"),x,224,mint,1.04,338.);
 if(focus.speedLinks.IsValidIndex(s.siteSpeed)){
  int idx=focus.speedLinks[s.siteSpeed];
  const auto& street=s.topisRoads[idx];
  double now=s.hourValue(idx,s.siteHour);
  hangul(street.name,x,257,23.,200.,white);
  write(now>0.?FString::Printf(TEXT("%.1f km/h"),now):TEXT("Missing"),1108,260,cream,1.28,121.);
  write(FString::Printf(TEXT("Link %lld     /     R    Road %d of %d"),static_cast<long long>(street.code),s.siteSpeed+1,focus.speedLinks.Num()),x,294,gray,.95,340.);
  double peak=5.;
  int startOfDay=s.siteHour/24*24;
  for(int j=0;j<24;j++)peak=FMath::Max(peak,s.hourValue(idx,startOfDay+j));
  const double pitch=344./24;
  for(int j=0;j<24;j++){
   double q=s.hourValue(idx,startOfDay+j);
   bool picked=s.siteHour==startOfDay+j;
   double barH=q>0.?FMath::Max(2.,85.*q/peak):0.;
   panel(x+j*pitch,329.,pitch-2.4,88.,picked?hair:sub);
   if(q>0.)panel(x+j*pitch,417.-barH,pitch-2.4,barH,picked?cream:FLinearColor(.1,.53,.57));
   if(!(j%6))write(FString::Printf(TEXT("%02d"),j),x+j*pitch,422,gray,.86);
  }
  write(TEXT("23"),1210,422,gray,.86);
 }else{
  write(TEXT("No matched speed record"),x,274,white,1.19,339.);
  write(TEXT("Driving uses local traffic estimates."),x,309,gray,1.,339.);
  write(TEXT("Press F for sites with speed records."),x,338,gray,1.,339.);
 }
 write(TEXT("[  ]    Hour        Shift + [  ]    Day"),x,458,gray,.98,341.);
 write(TEXT("Left / Right    District     Up / Down    Site"),x,488,gray,.94,344.);
 const TCHAR* filter=s.siteFilter==1?TEXT("Walk links"):s.siteFilter==2?TEXT("TOPIS speeds"):TEXT("All sites");
 write(s.siteFilter==3?FString::Printf(TEXT("District   %02d  /  25      F   All sites"),focus.district+1):FString::Printf(TEXT("F    %s     /     %d in district"),filter,townCount),x,519,mint,.99,344.);
 panel(x,569,344,62,s.siteMissing?sub:mint);
 write(s.siteMissing?TEXT("ID unavailable"):s.transitError>0.?TEXT("Road unavailable"):TEXT("Enter     Drive here"),x+21,588,s.siteMissing?cream:ocean,1.3,302.);
 write(TEXT("Seoul T-Data   /   C-ITS lane map      +      Seoul Open Data Plaza   /   TOPIS 2025"),25,680,gray,.98,784.);
 write(TEXT("Recorded speeds   /   Empty bars missing"),876,680,gray,.96,370.);
 return;
}
