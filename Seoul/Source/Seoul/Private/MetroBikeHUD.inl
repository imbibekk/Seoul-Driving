if(s.rental>=0){
 double k=FMath::Min(w/1120.,h/630.);
 if(s.cycleMenu){
  double x=.5*w-264*k,y=.5*h-154*k;
  DrawRect(dark,x,y,528*k,308*k);
  auto row=[&](FString text,double dy,FLinearColor colour,float size=1.24f){line(text,x+29*k,y+dy*k,colour,k*size);};
  row(TEXT("SEOUL   /   PUBLIC BIKES"),23,mint);
  row(s.stationDigits.IsEmpty()?TEXT("Up / Down   Choose district   or   type a station number"):FString::Printf(TEXT("Station   %s     Backspace   Delete"),*s.stationDigits),67,gray);
  int index=s.bikeMenuIndex();
  if(index>=0){
   const auto& dock=s.docks[index];
   row(FString::Printf(TEXT("%s      # %d"),*s.stops[dock.district].name,dock.id),111,white,1.88);
   row(FString::Printf(TEXT("%.0f m away      /      %d listed docks"),(s.here()-dock.centre).Size(),dock.capacity),167,mint);
  }else row(TEXT("No playable station with this number"),121,white);
  row(TEXT("Enter   Start a new ride here      G   Set destination"),224,white);
  row(TEXT("P   District ride      Tab   Return to your ride"),258,gray);
  return;
 }
 if(s.hide)return;
 double left=26*k,bottom=h-26*k;
 DrawRect(dark,left,bottom-121*k,322*k,121*k);
 line(FString::Printf(TEXT("BIKE    /    %d      %s"),s.docks[s.rental].id,*s.stops[s.docks[s.rental].district].name),left+16*k,bottom-107*k,mint,1.11*k);
 line(FString::Printf(TEXT("%02d"),FMath::RoundToInt(s.bicycle.speed*3.6)),left+14*k,bottom-82*k,white,3.23*k);
 line(FString::Printf(TEXT("km/h      %.0f m"),s.bicycle.metres),left+96*k,bottom-64*k,white,1.27*k);
 auto& station=s.docks[s.nearestDock];bool close=(station.centre-s.here()).Size()<=9.;
 FString prompt=close?FString::Printf(TEXT("E   Return at %d when stopped"),station.id):FString::Printf(TEXT("Closest station   #%d    %.0f m"),station.id,(station.centre-s.here()).Size());
 line(s.cycleHint>0?s.cycleMsg:prompt,left+16*k,bottom-31*k,close?mint:gray,1.11*k);
 const auto& target=s.docks[s.cycleTarget];auto delta=(s.cycleCourse>=0?s.rideOptions[s.cycleCourse][0].end:target.centre)-s.here();
 double a=atan2(delta.Y,delta.X)-s.car.heading;
 double X=w*.5-41*k,Y=49*k;
 DrawRect(dark,w*.5-71*k,24*k,158*k,50*k);
 for(double side:{-1.,1.})DrawLine(X+sin(a)*12*k,Y-cos(a)*12*k,X+sin(a+side*2.41)*11*k,Y-cos(a+side*2.41)*11*k,mint,2.75*k);
 line(FString::Printf(TEXT("To  %d"),target.id),X+24*k,Y-17*k,white,1.07*k);
 line(FString::Printf(TEXT("%.0f m"),delta.Size()),X+24*k,Y+2*k,mint,1.03*k);
 DrawRect(dark,w-382*k,bottom-81*k,356*k,81*k);
 line(TEXT("W   Pedal    A D   Steer    S   Brake    H   Bell"),w-370*k,bottom-70*k,white,1.05*k);
 line(TEXT("Tab   Stations    V   View    J   Light    B   Hide"),w-370*k,bottom-48*k,white,1.05*k);
 line(TEXT("R   Restart      Esc   Back to car"),w-370*k,bottom-26*k,gray,1.05*k);
 return;
}
