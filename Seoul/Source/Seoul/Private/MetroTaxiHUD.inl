if(s.taxi.state!=SeoulTaxi::Free){
 if(s.hide)return;
 double f=FMath::Min(w/1280.,h/720.);
 if(s.taxi.state!=SeoulTaxi::Board&&s.taxi.state!=SeoulTaxi::Receipt){
 #include "MetroRadar.inl"
 }
 const FLinearColor amber(1.,.49,.063),panel(.009,.017,.028,.974),sky(.068,.148,.202);
 auto& m=s.taxi;
 auto stopName=[&](int id,double x,double y,double size){
  DrawTexture(driver->BusLabels,x,y,size,size*24/256,(id%16*256)/4096.,(id/16*24)/4096.,256./4096.,24./4096.);
 };
 const TCHAR* hours[]={TEXT("14:00   DAY"),TEXT("22:00   LATE"),TEXT("00:00   NIGHT")};
 auto pair=s.hires[s.fareId];auto& a=s.lines[pair.start];auto& b=s.lines[pair.end];
 if(m.state==SeoulTaxi::Board||m.state==SeoulTaxi::Receipt){
  bool paid=m.state==SeoulTaxi::Receipt;
  double left=w*.5-473*f,top=h*.5-252*f;
  auto put=[&](double x,double y,FString str,FLinearColor ink,double size=1.){line(str,left+x*f,top+y*f,ink,size*f);};
  auto fill=[&](double x,double y,double width,double height,FLinearColor ink){DrawRect(ink,left+x*f,top+y*f,width*f,height*f);};
  DrawRect(FLinearColor(.002,.004,.009,.52),0,0,w,h);
  fill(0,0,946,504,panel);fill(0,0,946,5,amber);
  put(34,31,TEXT("SEOUL     /     TAXI"),amber,1.54);
  put(326,36,paid?TEXT("TRIP RECEIPT"):TEXT("DISPATCH"),mint,1.11);
  put(632,36,FString::Printf(TEXT("%02d  RIDES       KRW  %d   THIS SESSION"),m.completed,m.earnings),white,1.09);
  fill(34,82,878,1,sky);
  put(34,105,FString::Printf(TEXT("%02d    /    25"),s.fareId/3+1),gray,1.01);
  put(34,130,s.stops[a.origin].name,white,2.11);
  put(35,186,TEXT("PICKUP     /     ")+a.pickup,mint,1.05);
  stopName(a.start,left+34*f,top+211*f,330*f);
  put(35,263,TEXT("DROP OFF     /     ")+b.arrival+TEXT("    ")+s.stops[b.dest].name,amber,1.05);
  stopName(b.finish,left+34*f,top+288*f,330*f);
  if(!paid){
   for(int i=0;i<3;i++){
    int id=s.fareId/3*3+i;bool active=id==s.fareId;
    auto item=s.hires[id];double dist=0;
    for(int j=item.start;j<=item.end;j++)dist+=s.lines[j].b-s.lines[j].a;
    double x=34+i*141;
    fill(x,350,132,65,active?sky:dark);if(active)fill(x,350,132,3,amber);
    put(x+12,359,FString::Printf(TEXT("%d     %.2f km"),i+1,dist*.001),active?white:gray,1.13);
    put(x+12,386,m.served[id]?TEXT("COMPLETED"):i==0?TEXT("SHORT"):i==1?TEXT("LOCAL"):TEXT("LONG"),m.served[id]?mint:gray,.91);
   }
  }else{
   put(34,356,FString::Printf(TEXT("KRW  %d"),m.amount()),amber,2.03);
   put(34,395,FString::Printf(TEXT("Comfort   %d / 5        %.2f km        %d min %02d s"),m.rating(),m.furthest*.001,int(m.duration)/60,int(m.duration)%60),white,1.11);
  }
  fill(486,108,426,236,FLinearColor(.022,.049,.067));
  FBox2D bounds(ForceInit);TArray<P> pts;
  for(int j=pair.start;j<=pair.end;j++){
   auto& l=s.lines[j];double lo=l.a+(j==pair.start?5.3:0.),hi=l.b+(j==pair.end?5.3:0.);
   for(double d=lo;d<hi;d+=6.)pts.Add(l.at(d));pts.Add(l.at(hi));
  }
  for(auto q:pts)bounds+=q;
  double scale=FMath::Min(365./FMath::Max(1.,bounds.GetSize().X),164./FMath::Max(1.,bounds.GetSize().Y));
  auto projectPoint=[&](P v){return P(left+699*f,top+226*f)+(v-bounds.GetCenter())*(scale*f);};
  s.taxiChart(bounds.GetCenter(),scale);
  for(const auto& street:s.taxiStreets){
   P start=P(left+699*f,top+226*f)+street.a*f,end=P(left+699*f,top+226*f)+street.b*f;
   DrawLine(start.X,start.Y,end.X,end.Y,FLinearColor(.065,.112,.141),street.width*f);
  }
  P prev=projectPoint(pts[0]);
  for(auto q:pts){P it=projectPoint(q);DrawLine(prev.X,prev.Y,it.X,it.Y,mint,3*f);prev=it;}
  for(int k:{0,1}){P q=projectPoint(k?pts.Last():pts[0]);DrawRect(k?amber:mint,q.X-7*f,q.Y-7*f,14*f,14*f);}
  put(501,120,TEXT("N   ^"),gray,.93);
  double span=scale>.45?50:scale>.16?100:200;
  fill(503,322,span*scale,2,gray);
  put(503,300,FString::Printf(TEXT("%d m"),int(span)),white,.89);
  put(486,368,hours[m.band],white,1.14);put(660,368,FString::Printf(TEXT("BASE     KRW  %d"),m.base()),white,1.14);
  put(486,395,TEXT("Simulated fare    /    Seoul sedan rates"),gray,1.01);
  fill(34,441,878,1,sky);
  put(34,461,paid?TEXT("Enter    Next request             Esc    Return to free drive"):TEXT("Arrows    District         1  2  3    Ride         J    Fare band         Enter    Take ride         Esc    Close"),white,1.15);
  return;
 }
 bool boarding=m.state==SeoulTaxi::Boarding,leaving=m.state==SeoulTaxi::Leaving;
 DrawRect(panel,24*f,24*f,321*f,119*f);DrawRect(amber,24*f,24*f,4*f,119*f);
 line(FString(TEXT("TAXI     /     "))+hours[m.band],43*f,35*f,amber,1.08*f);
 line(FString::Printf(TEXT("KRW   %d"),m.amount()),42*f,55*f,white,1.96*f);
 line(FString::Printf(TEXT("%02d:%02d"),int(m.duration)/60,int(m.duration)%60),245*f,65*f,mint,1.25*f);
 stopName(s.passenger()?b.finish:a.start,43*f,99*f,287*f);
 FString hint;
 bool close=s.fareGap()<=6&&s.gps.length()-s.gpsS<=9;
 if(boarding||leaving)hint=boarding?TEXT("Passenger boarding"):TEXT("Passenger leaving");
 else if(close){
  double align=s.gps.heading(s.gps.length()).dot({cos(s.car.heading),sin(s.car.heading)});
  hint=align<.6?TEXT("Face the direction of travel"):FMath::Abs(s.car.speed)>.32?TEXT("Space    Brake to a stop"):s.passenger()?TEXT("E    Drop off passenger"):TEXT("E    Pick up passenger");
 }else hint=s.passenger()?TEXT("Follow the green route to the destination"):TEXT("Pull up beside the waiting passenger");
 double x=w*.5-225*f;
 DrawRect(panel,x,h-87*f,450*f,67*f);
 line(hint,x+18*f,h-78*f,mint,1.24*f);
 line(TEXT("WASD   Drive     Space   Brake     V   View     R   Retry     Esc   Exit"),x+18*f,h-49*f,gray,.99*f);
 return;
}
