if(s.ferryMap){
 const auto& trip=s.ferry;
 const auto& landing=s.ferryPiers[s.focusPier()];
 const auto& curb=s.pierBus(s.focusPier());
 auto stamp=[&](int minute){return s.timeOnTicket(minute*60);};
 const FLinearColor upstream(.15,.64,1.),downstream(.11,.92,.74),labelBg(.009,.027,.047,.96);
 const int current=trip.position(s.ferryMinute);
 for(int i=0;i<7;i++){
  bool chosen=trip.passes(i)&&trip.passes(i+1);
  curve(s.ferryPiers[i].segment,false,ocean,chosen?8.:5.);
  curve(s.ferryPiers[i].segment,false,chosen?(i<2?downstream:upstream):hair,chosen?4.:2.);
 }
 // Keep the two shores at Oksu and Apgujeong visually distinct.
 const P tags[]={{53,190},{162,262},{279,507},{491,548},{497,301},{602,250},{710,338},{728,535}};
 for(int i=0;i<8;++i){
  P a=paper.mapXY(s.ferryPiers[i].point),b=tags[i];
  double width=i==5?114.:i==3?104.:i==7?87.:94.;
  FLinearColor tint=i==trip.from?mint:i==trip.to?cream:trip.passes(i)?white:gray;
  P p=px(a),q=px(b+P(width*.5,16));
  DrawLine(p.X,p.Y,q.X,q.Y,tint,1.2*z);
  panel(b.X,b.Y,width,32,labelBg);
  write(s.pierName(i),b.X+9,b.Y+6,tint,1.13,width-15.);
  pin(a,ocean,9.);pin(a,tint,6.);pin(a,ocean,2.);
 }
 if(s.ferryMoving||s.ferryArrived){
  P dot=paper.mapXY(s.ferryMarker());
  pin(dot,ocean,12.);pin(dot,cream,9.);pin(dot,ocean,6.);pin(dot,white,3.);
 }
 panel(43,82,783,67,labelBg);
 write(stamp(int(s.ferryMinute)),58,94,white,2.22);
 write(s.ferryArrived?TEXT("AT PIER"):s.ferryMoving?(trip.changing(s.ferryMinute)?TEXT("TRANSFER"):TEXT("ON THE RIVER")):TEXT("DEPARTURE"),178,94,mint,.94);
 write(s.ferryMoving&&current!=trip.to&&!trip.changing(s.ferryMinute)?FString(TEXT("To "))+s.pierName(current+trip.direction()):FString(s.pierName(current)),178,114,white,1.34,205.);
 write(TEXT("WINTER TIMETABLE    /    KST"),482,95,cream,1.,316.);
 write(TEXT("1 Dec 2026   -   28 Feb 2027"),482,117,gray,1.04,315.);
 panel(43,597,783,48,labelBg);
 panel(60,619,20,4,downstream);write(TEXT("West"),91,611,white,1.06);
 panel(157,619,20,4,upstream);write(TEXT("East"),188,611,white,1.06);
 write(TEXT("Click destination      /      Shift + click origin"),320,611,gray,1.04,475.);
 write(FString::Printf(TEXT("HANGANG BUS    /    SAILING   %02d  OF  08"),trip.run+1),885,83,mint,1.02,344.);
 write(FString(s.pierName(trip.from))+TEXT("   >   ")+s.pierName(trip.to),885,112,white,1.71,344.);
 write(FString::Printf(TEXT("%s   -   %s     /     %d min"),*stamp(trip.depart()),*stamp(trip.finish()),trip.finish()-trip.depart()),885,151,cream,1.23,344.);
 panel(885,188,344,1,hair);
 for(int i=0;i<8;++i){
  double y=204+i*30.;
  bool endpoint=i==trip.from||i==trip.to;
  FLinearColor tint=i==trip.from?mint:i==trip.to?cream:trip.passes(i)?white:gray;
  if(endpoint)panel(878,y,358,29,sub);
  panel(888,y+10,8,8,tint);
  write(s.pierName(i),906,y+5,tint,1.08,139.);
  if(!trip.passes(i))continue;
  if(i==2&&trip.transfer())write(stamp(trip.inbound(i))+TEXT("  +18"),1052,y+5,cream,1.,98.);
  else if(endpoint)write(i==trip.from?TEXT("FROM"):i==2?TEXT("ETA"):TEXT("TO"),1082,y+5,tint,.91);
  write(stamp(i==trip.to?trip.finish():trip.minute(i)),1166,y+4,tint,1.11,63.);
 }
 panel(885,451,344,1,hair);
 if(s.ferryMoving){
  write(trip.changing(s.ferryMinute)?TEXT("Yeouido    /    Change boats"):TEXT("Scheduled trip    /    Accelerated"),885,469,mint,1.22,344.);
  panel(885,515,344,4,hair);
  panel(885,515,344.*(s.ferryMinute-trip.depart())/(trip.finish()-trip.depart()),4,cream);
 }else{
  write(TEXT("Left / Right   From      Up / Down   To"),885,468,white,1.02,344.);
  write(TEXT("[   ]   Sailing       V   Take a boat offshore"),885,496,gray,1.,344.);
  write(FString::Printf(TEXT("W   Walk at stop %s    /    %.0f m direct"),*curb.code(),(curb.point-landing.point).Size()),885,524,gray,1.,344.);
 }
 panel(885,569,344,62,mint);
 write(s.transitError>0.?TEXT("Launch unavailable"):s.ferryArrived?TEXT("Enter     Plan return"):s.ferryMoving?TEXT("Enter     Skip to pier"):TEXT("Enter     Ride on map"),905,588,ocean,1.29,311.);
 write(TEXT("Seoul   /   Hangang Bus     +     OA-1095     /     Simulated course and movement"),25,680,gray,.98,806.);
 write(TEXT("Pier times    /    Yeouido arrival inferred"),871,680,gray,.95,379.);
 return;
}
