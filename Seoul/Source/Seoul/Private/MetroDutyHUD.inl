if(s.dutyMode){
 if(s.hide||s.service<0)return;
 const double k=FMath::Min(w/1310.,h/740.),right=w/k,bottom=h/k;
 const FLinearColor sheet(.006,.014,.035,.925),blue(.015,.12,.66),mist(.069,.14,.205),gold(1.,.68,.105),warn(1.,.27,.12);
 auto box=[&](double x,double y,double wide,double tall,FLinearColor color){DrawRect(color,x*k,y*k,wide*k,tall*k);};
 auto write=[&](double x,double y,FString text,FLinearColor color,double size=1.){line(text,x*k,y*k,color,size*k);};
 auto name=[&](int ord,double x,double y,double size){
  DrawTexture(driver->BusLabels,x*k,y*k,size*k,size*k*24./256,(ord%16*256)/4096.,(ord/16*24)/4096.,.0625,24./4096.);
 };
 auto& d=s.duty;auto& leg=s.lines[s.service];
 bool complete=d.state==SeoulDuty::Complete;
 double left=s.dutyLeft(),speed=FMath::Abs(d.speed*3.6);
 if(complete){
  const double x=right*.5-299,y=bottom*.5-176;
  box(x,y,598,352,sheet);box(x,y,598,4,mint);
  write(x+26,y+26,FString::Printf(TEXT("SEOUL    /    %d      SHIFT COMPLETE"),leg.line),mint,1.38);
  write(x+26,y+65,FString::Printf(TEXT("%d stops      %.0f m      %d min %02d sec"),d.stops,d.odometer,int(d.elapsed/60.),int(d.elapsed)%60),white,1.28);
  name(leg.finish,x+26,y+103,318);
  write(x+392,y+62,FString::Printf(TEXT("%d"),d.score()),white,3.64);
  write(x+393,y+118,TEXT("SERVICE  /  100"),gray,1.02);
  box(x+26,y+157,546,1,mist);
  write(x+26,y+176,FString::Printf(TEXT("Stop error    %.2f m       Hard braking    %d       Drift    %.1f s"),d.doorError/d.goal,d.harsh,d.soft),gray,1.05);
  write(x+26,y+211,FString::Printf(TEXT("This session     %d completed        Best score     %d"),s.dutySession,s.dutyBest),white,1.18);
  box(x+26,y+258,546,1,mist);
  write(x+26,y+287,leg.next>=0?TEXT("ENTER   Continue line"):TEXT("ENTER   Next district"),mint,1.21);
  write(x+284,y+287,TEXT("R   Retry       TAB   Leave bus"),white,1.13);return;
 }
 box(28,26,424,88,sheet);box(28,26,104,88,blue);
 write(43,37,TEXT("SEOUL"),white,.97);
 write(40,55,FString::FromInt(leg.line),white,2.65);
 write(150,37,FString::Printf(TEXT("STOP    %02d / %02d        %s"),d.stops+1,d.goal,d.stops?*leg.arrival:*leg.pickup),gray,1.04);
 name(d.stops?leg.finish:leg.start,149,64,284);
 for(int i=0;i<d.goal;i++){
  double span=424./d.goal;
  box(28+i*span,114,span-2,4,i<d.stops?mint:i==d.stops?gold:mist);
 }
 const double bx=right-293;
 box(bx,26,265,88,sheet);
 write(bx+14,36,left< -1.48?TEXT("PAST STOP"):TEXT("TO STOP"),gray,.98);
 write(bx+14,54,FString::Printf(TEXT("%.1f m"),FMath::Abs(left)),white,1.96);
 write(bx+154,36,TEXT("ALIGNMENT"),gray,.98);
 double offset=FMath::Clamp(d.lateral*28.,-42.,42.);
 box(bx+151,78,98,2,mist);box(bx+178,76,44,6,blue);box(bx+199,66,2,26,gray);
 box(bx+196+offset,70,8,18,FMath::Abs(d.lateral)<.81?mint:gold);
 double y=bottom-111;
 if(s.dutyView!=1){
 box(28,y,244,83,sheet);
 write(42,y+10,FString::Printf(TEXT("%02d"),FMath::RoundToInt(speed)),white,2.82);
 write(105,y+16,TEXT("km/h"),gray,1.03);
 write(105,y+35,d.reverse?TEXT("R"):TEXT("D"),d.reverse?warn:mint,1.18);
 write(154,y+14,d.assist?TEXT("H    Guide"):TEXT("H    Manual"),d.assist?mint:gray,1.02);
 write(154,y+36,s.dutyLimiter?TEXT("Q    Assist"):TEXT("Q    Free"),s.dutyLimiter?mint:gray,1.02);
 box(43,y+64,209,4,mist);box(43,y+64,FMath::Clamp(speed/54.,0.,1.)*209.,4,blue);
 }
 FString hint=TEXT("W   Accelerate      S   Brake      A / D   Steer");FLinearColor ink=white;
 if(s.notice>0){hint=s.msg;ink=gold;}
 else if(d.state==SeoulDuty::Closing){hint=TEXT("Doors closing");ink=gold;}
 else if(d.state==SeoulDuty::Exchange){
  if(d.doorTime<SeoulDuty::Bus::minimum){hint=FString::Printf(TEXT("Passenger exchange     %.1f s"),SeoulDuty::Bus::minimum-d.doorTime);ink=gold;}
  else {hint=TEXT("E    Close doors");ink=mint;}
 }else if(d.aligned(s.dutyTarget())){hint=TEXT("E    Open doors");ink=mint;}
 else if(s.dutyBlocked){hint=TEXT("Obstacle     /     X   Reverse when stopped");ink=warn;}
 else if(d.reverse){hint=TEXT("Reversing     /     X   Drive when stopped");ink=warn;}
 else if(left< -1.48){hint=TEXT("Stop and press X to reverse");ink=warn;}
 else if(s.dutyCode>0&&s.dutyCode<4){
  const TCHAR* rel=s.dutyCode==1?TEXT("Crosswalk"):s.dutyCode==2?TEXT("Signal"):TEXT("Traffic");
  hint=FString::Printf(TEXT("%s    /    Hold back    %.0f m"),rel,s.dutyLimit);ink=gold;
 }else if(left<44.){
  hint=s.dutyLimiter?TEXT("Stop assist     /     Hold W to pull in"):TEXT("Brake to stop within 1.4 m");
  if(left<1.5&&speed<1.0)hint=TEXT("Realign     /     Reverse or retry with R");
  ink=gold;
 }
 if(s.dutyView==1){
  box(473,26,421,57,sheet);box(473,26,4,57,ink);
  write(491,36,hint,ink,1.08);
  write(491,57,FString(d.assist?TEXT("H  Guide     "):TEXT("H  Manual     "))+(s.dutyLimiter?TEXT("Q  Assist"):TEXT("Q  Free"))+TEXT("      V  View     TAB  Leave"),gray,.93);
  return;
 }
 box(293,y+30,414,53,sheet);box(293,y+30,4,53,ink);
 write(312,y+47,hint,ink,1.19);
 box(right-356,y+30,328,53,sheet);
 write(right-338,y+48,TEXT("V   View     B   HUD     R   Retry     TAB   Leave"),gray,1.04);
 return;
}
