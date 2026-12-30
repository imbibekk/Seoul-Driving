if(s.railMenu||s.onTrain){
 if(s.hide&&!s.railMenu)return;
 double z=FMath::Min(w/1280.,h/720.),left=(w-1280*z)*.5,top=(h-720*z)*.5;
 auto panel=[&](double x,double y,double a,double b,FLinearColor c){DrawRect(c,left+x*z,top+y*z,a*z,b*z);};
 auto put=[&](FString msg,double x,double y,FLinearColor c,double scale=1.1){line(msg,left+x*z,top+y*z,c,scale*z);};
 auto kr=[&](const Sign& st,double x,double y,double a){
  for(int i=0;i<st.ids.Num();i++){int id=st.ids[i];DrawTexture(driver->LetterSheet,left+(x+a*i)*z,top+y*z,a*z,a*z,(id%64)/64.,(id/64)/64.,1./64.,1./64.,white,BLEND_Additive);}
 };
 auto& selected=s.departures[s.railSelection];auto& r=s.tracks[selected.line];
 FLinearColor blue(.124,.617,1.),green(.145,.934,.527);
 if(s.railMenu){
  panel(48,33,1184,654,dark);
  put(TEXT("ELEVATED   /   SEOUL"),80,62,mint,1.47);put(TEXT("Up / Down   Section         Left / Right   Reverse direction"),571,64,gray,1.12);
  DrawTexture(driver->Atlas,left+80*z,top+117*z,398*z,398*z,0,0,1,1);
  auto screen=[&](P p){return P(left,top)+(P(80,117)+(p+P(20000,19000))*(398./40000.))*z;};
  for(auto& track:s.tracks){
   for(int i=1;i<track.points.Num();i+=6){
    P a=screen(track.groundAt(track.arc[i-1])),b=screen(track.groundAt(track.arc[FMath::Min(i+5,track.arc.Num()-1)]));
    DrawLine(a.X,a.Y,b.X,b.Y,track.line==2?green:blue,3*z);
   }
  }
  auto& from=r.stations[selected.from];auto& to=r.stations[selected.from+selected.way];
  P p=screen(r.groundAt(from.s));DrawRect(white,p.X-5*z,p.Y-5*z,10*z,10*z);
  kr(from.name,80,538,23);kr(to.name,293,538,23);put(TEXT(">"),256,540,mint,1.3);
  put(FString::Printf(TEXT("Metro  %.1f km   /   Ride  %.0f s"),r.sectionMetres[FMath::Min(selected.from,selected.from+selected.way)]/1000.,r.run(selected.from,selected.way).duration),82,580,gray);
  for(int i=0;i<s.departures.Num()/2;i++){
   int k=i*2+s.railSelection%2;auto& d=s.departures[k];auto& tr=s.tracks[d.line];
   int y=114+45*i;
   if(k==s.railSelection)panel(509,y,691,43,FLinearColor(.036,.134,.164,.96));
   auto fg=k==s.railSelection?white:gray;
   put(FString::Printf(TEXT("LINE  %d"),tr.line),527,y+12,tr.line==2?green:blue,1.);
   put(tr.stations[d.from].latin,640,y+10,fg,1.18);put(TEXT(">"),906,y+11,fg);
   put(tr.stations[d.from+d.way].latin,948,y+10,fg,1.18);
  }
  put(TEXT("Enter   Ride train       /       I   Close"),82,629,mint,1.16);
  put(TEXT("Simulated service     /     OpenStreetMap contributors"),648,630,gray,1.);
 }else{
  auto& q=s.riderInfo;bool moving=q.stopAge<0;
  int station=moving?q.from+q.heading:q.from;
  auto& dest=r.stations[station];bool terminal=!r.stations.IsValidIndex(q.from+q.heading);
  auto c=r.line==2?green:blue;
  panel(28,27,344,107,dark);panel(28,27,5,107,c);
  put(FString::Printf(TEXT("LINE   %d      /      %s"),r.line,terminal?TEXT("FINAL STOP"):moving?TEXT("NEXT"):TEXT("AT PLATFORM")),50,40,c,.99);
  kr(dest.name,48,63,21);put(dest.latin,50,92,white,1.18);
  double amount=moving?q.into/r.leg(q.from,q.heading):1.;
  panel(50,120,299,3,gray);panel(50,120,299*amount,3,c);
  panel(1008,28,244,56,dark);put(FString::Printf(TEXT("%02d km/h"),FMath::RoundToInt(3.6*q.speed)),1025,44,white,1.18);
  put(moving?FString::Printf(TEXT("%d m"),FMath::RoundToInt(r.leg(q.from,q.heading)-q.into)):q.doors>.08?TEXT("Doors open"):TEXT("Doors shut"),1125,45,c);
  panel(201,649,878,45,dark);
  put(TEXT("V   View       J   Light       B   Hide       I   Routes       Esc   Car"),224,663,white,1.01);
  put(!moving?TEXT("E    Leave at station"):s.railLeave?TEXT("E    Cancel stop request"):TEXT("E    Leave at next stop"),822,663,c,1.01);
 }
 return;
}
