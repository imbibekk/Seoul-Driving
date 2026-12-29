// Local heading-up diagram built from the resident street geometry.
 {
 const FLinearColor glass(.006,.018,.029,.84),blue(.04,.43,.79),hot(1.,.54,.123),wet(.044,.089,.145);
 auto box=[&](double x,double y,double width,double height,FLinearColor color){DrawRect(color,x,y,width,height);};
 auto stroke=[&](P a,P b,FLinearColor color,double weight){DrawLine(a.X,a.Y,b.X,b.Y,color,weight);};
 auto measure=[](double d){return d<1000?FString::Printf(TEXT("%d m"),FMath::RoundToInt(d)):FString::Printf(TEXT("%.1f km"),d*.001);};
 P aim(cos(s.car.heading),sin(s.car.heading)),side(-aim.Y,aim.X);
 double panel=236*f,x0=25*f,y0=h-(s.showKeys?321:246)*f,mapHeight=156*f;
 if(!s.aerial){
  P centre(x0+panel*.5,y0+mapHeight*.64);
  double scale=f*(s.car.walking?1.85:.84);
  auto pixel=[&](P p){P v=p-s.here();return centre+P(v|side,-(v|aim))*scale;};
  auto draw=[&](P a,P b,FLinearColor c,double weight){
   P v=b-a;double lo=0,hi=1;
   auto clip=[&](double d,double h0){
    if(FMath::Abs(d)<1.e-7)return h0>=0.;
    if(d<0)lo=FMath::Max(lo,h0/d);else hi=FMath::Min(hi,h0/d);
    return lo<=hi;
   };
   double inset=weight*.5;
   if(clip(-v.X,a.X-x0-inset)&&clip(v.X,x0+panel-a.X-inset)&&clip(-v.Y,a.Y-y0-inset)&&clip(v.Y,y0+mapHeight-a.Y-inset))
    stroke(a+v*lo,a+v*hi,c,weight);
  };
  box(x0,y0,panel,mapHeight,glass);
  for(auto& item:s.tiles){
   auto& tile=item.Value;if((tile.origin+P(500,500)-s.here()).GetAbsMax()>737.)continue;
   // Footprints come from the same resident blocks as vehicle collision.
   for(const Block& b:tile.blocks){
    if(b.poly.IsEmpty()||b.overStreet||b.underGarage)continue;
    const P extent=(b.hi-b.lo)*.5;
    if(((b.lo+extent)-s.here()).GetAbsMax()>210.+extent.GetMax())continue;
    int first=0;
    for(int end:b.ends){
     for(int j=first,z=end-1;j<end;z=j++)
      draw(pixel(b.poly[z]),pixel(b.poly[j]),b.districtModel>=0?mint:FLinearColor(.063,.105,.132),.84*f);
     first=end;
    }
   }
   for(const auto& road:tile.roads){
    if(road.foot&&!s.car.walking)continue;
    if((road.a-s.here()).GetAbsMax()>225&&(road.b-s.here()).GetAbsMax()>225&&(road.a-road.b).SizeSquared()<2500)continue;
    auto a=pixel(road.a),b=pixel(road.b);
    if(road.bridge)draw(a,b,wet,scale*(road.w*2.+5));
    if(road.grade>=3){
     draw(a,b,FLinearColor(.093,.214,.258),FMath::Clamp(road.w*scale*1.19,1.*f,11.*f));
     draw(a,a+(b-a)*.56,FLinearColor(.29,.52,.58),1.07*f);
     continue;
    }
    draw(a,b,road.foot?FLinearColor(.063,.091,.117):road.w<4.5?FLinearColor(.106,.167,.188):FLinearColor(.17,.252,.293),FMath::Clamp(road.w*scale*1.17,1.*f,11.*f));
   }
  }
  if(s.job.live()){
   const auto& order=s.offers[s.job.id];const auto& pts=order.path.track;
   for(size_t i=1;i<pts.size();i++)draw(pixel(s.pt(pts[i-1].p)),pixel(s.pt(pts[i].p)),pts[i].s<s.walked?blue:mint,4.*f);
   P end=pixel(order.at(order.path.length()));
   if(end.X>x0+5*f&&end.X<x0+panel-5*f&&end.Y>y0+5*f&&end.Y<y0+mapHeight-5*f)box(end.X-4*f,end.Y-4*f,8*f,8*f,hot);
  }
  if(s.routing()){
   auto& track=s.gps.track;P prev=pixel(s.pt(track.front().p));
   for(auto& point:track){
    if(point.s<s.gpsS-220){prev=pixel(s.pt(point.p));continue;}
    if(point.s>s.gpsS+520)break;
    P posi=pixel(s.pt(point.p));
    draw(prev,posi,point.s<s.gpsS?blue:mint,4.4*f);prev=posi;
   }
   P target=pixel(s.marker());
   if(target.X>x0+5*f&&target.X<x0+panel-5*f&&target.Y>y0+5*f&&target.Y<y0+mapHeight-5*f)box(target.X-5*f,target.Y-5*f,10*f,10*f,hot);
  }
  if(s.service>=0){
   const auto& leg=s.lines[s.service];
   auto& track=leg.path.track;
   for(size_t k=1;k<track.size();k++){
    if(track[k].s<leg.a||track[k].s>leg.b)continue;
    draw(pixel(s.pt(track[k-1].p)),pixel(s.pt(track[k].p)),track[k].s>s.trip.along?mint:blue,3.6*f);
   }
   P pin=pixel(s.busP);
   if(pin.X>x0+5*f&&pin.X<x0+panel-5*f&&pin.Y>y0+5*f&&pin.Y<y0+mapHeight-5*f)box(pin.X-4*f,pin.Y-4*f,8*f,8*f,hot);
  }
  for(auto& item:s.traffic)if(item.live&&
    (FMath::Abs(item.z-s.lastZ)<3.||!s.layerAt(s.here(),s.lastZ).road)){
   P q=pixel(item.point);if(q.X>x0+1.4*f&&q.X<x0+panel-1.4*f&&q.Y>y0+1.4*f&&q.Y<y0+mapHeight-1.4*f)box(q.X-1.4*f,q.Y-1.4*f,2.8*f,2.8*f,item.braking?hot:white);
  }
  for(const auto& landmark:GeoChecks::sites){
   P q=pixel(P(landmark.x,landmark.y));
   if(q.X<x0+5*f||q.X>x0+panel-5*f||q.Y<y0+5*f||q.Y>y0+mapHeight-5*f)continue;
   box(q.X-4*f,q.Y-4*f,8*f,8*f,dark);
   box(q.X-2.5*f,q.Y-2.5*f,5*f,5*f,mint);
   if(q.Y>y0+23*f&&(q-centre).Size()>21*f){
    const double sx=FMath::Clamp(q.X-57*f,x0+3*f,x0+panel-168*f);
    line(landmark.name,sx,q.Y-20*f,mint,.79*f);
   }
  }
  auto arrow=[&](double width,FLinearColor c){
   P q=centre-P(0,9)*f;
   stroke(q,centre+P(6,6)*f,c,width*f);stroke(q,centre+P(-6,6)*f,c,width*f);
  };
  arrow(7,dark);arrow(4.2,white);
  const auto* hood=s.nearestDong<0?nullptr:&SeoulDongs::list[s.nearestDong];
  int radarDistrict=hood?hood->gu:s.current;
  box(x0,y0+mapHeight,panel,(hood?51.:39.)*f,dark);
  line(radarDistrict>=0?s.stops[radarDistrict].name:FString(TEXT("Seoul")),x0+10*f,y0+mapHeight+(hood?4.:11.)*f,white,1.04*f);
  if(hood)line(hood->label,x0+10*f,y0+mapHeight+25*f,mint,.9*f);
  line(FString::Printf(TEXT("%02d km/h"),FMath::RoundToInt(FMath::Abs(s.car.speed)*3.6)),x0+158*f,y0+mapHeight+11*f,mint,1.04*f);
  if(!s.car.walking&&!s.riding&&!s.job.live()&&!s.oldPaint&&(s.roadLimit||s.assistLimit)){
   bool over=s.roadLimit&&s.car.speed*3.6>s.roadLimit+1.;
   double px=x0+panel+9*f,py=y0+mapHeight-21*f;
   box(px,py,59*f,60*f,dark);
   FLinearColor rim=over?hot:s.assistLimit?mint:white;
   P pt(px+29*f,py+21*f);
   auto arc=[&](int i){return pt+P(cos(i*PI/16.),sin(i*PI/16.))*17*f;};
   for(int i=0;i<32;i++)stroke(arc(i),arc(i+1),rim,2.5*f);
   line(s.roadLimit?FString::FromInt(s.roadLimit):FString(TEXT("--")),pt.X-(s.roadLimit>99?12.:8.)*f,pt.Y-8*f,white,1.04*f);
   line(s.assistLimit?(s.roadLimit?TEXT("Q   ON"):TEXT("Q   IDLE")):TEXT("Q   LIMIT"),px+7*f,py+42*f,s.assistLimit?mint:gray,.868*f);
  }
  if(!s.showKeys&&s.taxi.state==SeoulTaxi::Free)line(TEXT("Shift+F Roof   Shift+T Taxi   Tab Map   L Keys"),x0+2*f,y0+mapHeight+47*f,white,.97*f);
 }else if(!s.showKeys){
  box(x0,h-64*f,519*f,37*f,glass);
  line(TEXT("A D   Orbit       W S   Zoom       Up Down   Height       F   Return"),x0+10*f,h-54*f,white,1.06*f);
 }
 if(s.routing()){
  double distance=s.gps.length()-s.gpsS;
  bool stopAtEnd=s.race&&s.checkpoint==2;
  FString cue=stopAtEnd?TEXT("Stop at finish"):TEXT("Continue");
  double next=distance;
  if(s.race){
   next=FMath::Max(0.,s.gps.length()*(s.checkpoint+1)/3.-s.gpsS);
   if(!stopAtEnd)cue=FString::Printf(TEXT("Gate %d / 2"),s.checkpoint+1);
  }
  for(const auto& turn:s.gps.cues)if(turn.s>s.gpsS+1.&&turn.s-s.gpsS<next){
   next=turn.s-s.gpsS;
   cue=FMath::Abs(turn.angle)>2.45?TEXT("Turn around"):turn.angle>0?TEXT("Turn right"):TEXT("Turn left");break;
  }
  if(!s.race){
   using Action=SeoulRoads::Direction;using Name=SeoulRoads::SectionName;
   for(auto& hint:s.hints){
    double gap=hint.s-s.gpsS;
    if(gap<=2.)continue;
    if(gap>=next-4.)break;
    if(hint.action==Action::Left)cue=TEXT("Keep left");
    else if(hint.action==Action::Right)cue=TEXT("Keep right");
    else if(hint.action==Action::Leave){
     if(hint.section==Name::Hyeonjeo||hint.section==Name::Bongwon)cue=TEXT("End of flyover");
     else cue=TEXT("Tunnel exit");
    }else switch(hint.section){
     case Name::Sajik:cue=TEXT("Sajik Tunnel");break;
     case Name::Geumhwa:cue=TEXT("Geumhwa Tunnel");break;
     case Name::Hyeonjeo:cue=TEXT("Hyeonjeo flyover");break;
     case Name::Bongwon:cue=TEXT("Bongwon flyover");break;
     case Name::Jungang:cue=TEXT("Jungang underpass");break;
     case Name::Sinchon:cue=TEXT("Sinchon underpass");break;
     default:continue;
    }
    next=gap;break;
   }
  }
  if(s.offRoute>.5)cue=TEXT("Return to route");
  double left=w-342*f;
  box(left,24*f,317*f,108*f,dark);box(left,24*f,4*f,108*f,s.race?hot:mint);
  line(s.destination,left+17*f,35*f,mint,1.11*f);
  line(cue+TEXT("    ")+measure(next),left+17*f,58*f,white,(cue.Len()>13?1.23:1.42)*f);
  FString stat=s.race?FString::Printf(TEXT("%.1f s left"),FMath::Max(0.,s.finishTime-s.journeyTime)):measure(distance)+TEXT(" remaining");
  line(stat+(s.taxi.state==SeoulTaxi::Free?TEXT("      /      T    Cancel"):TEXT("      /      Esc    Exit")),left+17*f,94*f,gray,1.04*f);
  box(left+4*f,128*f,313*f*FMath::Clamp(s.gpsS/s.gps.length(),0.,1.),4*f,mint);
  if(!s.aerial){
   double nextS=s.race?s.gps.length()*(s.checkpoint+1)/3.:s.gps.length();
   auto q=s.gps.at(nextS);P marker=s.pt(q.p);double gap=(s.here()-marker).Size();
   if(gap<184.&&gap>4.&&(aim|(marker-s.here()))>0){
    auto m=Project(pos(marker,q.z+3.7)*100.);
    if(m.X>32&&m.X<w-32&&m.Y>44&&m.Y<h-50){
     P tip(m.X,m.Y);stroke(tip-P(11,11)*f,tip,hot,5*f);stroke(tip-P(-11,11)*f,tip,hot,5*f);
     box(tip.X-33*f,tip.Y-42*f,66*f,23*f,dark);
     line(measure(gap),tip.X-23*f,tip.Y-39*f,white,1.04*f);
    }
   }
  }
 }
 if(s.taxi.state==SeoulTaxi::Free&&!s.aerial&&!s.showKeys&&!s.car.walking&&s.notice<=0){
  double gap=s.stopBeforeStripes(s.here(),aim,s.lastZ,s.car.speed);
  if(gap<38.){
   box(24*f,24*f,268*f,38*f,dark);
   line(gap<1.?FString(TEXT("Pedestrians     /     Wait")):FString(TEXT("Yield to pedestrians    "))+measure(gap),38*f,34*f,hot,1.06*f);
  }
 }
 #include "MetroOrderHUD.inl"
 if(s.service>=0&&!s.routing()&&!s.aerial&&(s.riding||s.withBus||(s.car.walking&&(s.busP-s.here()).Size()<30.))){
  auto& q=s.trip;auto& l=s.lines[s.service];
  double left=w-372*f;bool arrived=q.phase==SeoulBus::Drop||q.phase==SeoulBus::Leaving;
  box(left,24*f,347*f,105*f,dark);box(left,24*f,5*f,105*f,mint);
  line(FString::Printf(TEXT("BUS  %d     /     %s   >   %s"),l.line,*l.pickup,*l.arrival),left+18*f,34*f,mint,1.14*f);
  FString text=s.riding?s.stops[l.dest].name+TEXT("   ")+measure(FMath::Max(0.,l.b-q.along)):
   arrived?FString(TEXT("Arrived")):q.phase==SeoulBus::Inbound?TEXT("Arriving   ")+measure(l.a-q.along):
   q.phase==SeoulBus::Pickup?FString::Printf(TEXT("Doors     %.0f s"),q.duration-q.dwell):FString(TEXT("Departed"));
  FString hint=s.riding?(q.bell?TEXT("Stop requested     /     V   View"):l.next<0?TEXT("Last stop ahead     /     V   View"):TEXT("Y   Request stop     /     V   View")):
   q.phase==SeoulBus::Pickup&&q.doors()>.97?TEXT("Y   Board     /     U   Change line"):TEXT("U   Another bus     /     E   Car");
  line(text,left+18*f,58*f,white,1.29*f);line(hint,left+18*f,93*f,gray,1.02*f);
  box(left+5*f,125*f,342*f*FMath::Clamp((q.along-l.a)/(l.b-l.a),0.,1.),4*f,mint);
  // F6. This is the monthly hourly average from the stop registry,
  // distinct from the simulated bus timer above and any live feed.
  if(s.fieldInfo&&s.year25&&!s.showKeys){
   const auto* ref=s.statsByNode.Find(arrived||s.riding?l.to:l.from);
   if(ref){
    int peak=1,data[24][2];const int hour=s.moment%24;
    for(int hh=0;hh<24;hh++)for(int kind=0;kind<2;kind++){
     data[hh][kind]=s.stopFlow(*ref,s.moment-hour+hh,kind);peak=FMath::Max(peak,data[hh][kind]);
    }
    box(left,137*f,347*f,83*f,dark);
    line(FString::Printf(TEXT("ARS %05d    2025 avg.    %02d:00 KST"),s.stopStats[*ref].ars,hour),left+17*f,143*f,gray,.91*f);
    for(int hh=0;hh<24;hh++){
     const double xbar=left+(17+hh*13.)*f;
     if(hh==hour)box(xbar-1*f,164*f,12*f,29*f,FLinearColor(1.,1.,1.,.17));
     for(int kind=0;kind<2;kind++){
      double height=27.*data[hh][kind]/peak;
      if(height>.01)box(xbar+5.5*kind*f,(192.-height)*f,4.5*f,height*f,kind?hot:mint);
     }
    }
    line(FString::Printf(TEXT("%d boarding / h"),data[hour][0]),left+17*f,197*f,mint,.93*f);
    line(FString::Printf(TEXT("%d alighting / h"),data[hour][1]),left+176*f,197*f,hot,.93*f);
   }
  }
 }
 if(s.entryDoor()>=0&&!s.showKeys){
  box(w*.5-125*f,h-90*f,250*f,44*f,dark);line(TEXT("E    Use revolving door"),w*.5-104*f,h-78*f,mint,1.19*f);
 }
 if(s.notice>0&&!s.showKeys){box(24*f,24*f,358*f,37*f,dark);line(s.msg,38*f,34*f,white,1.06*f);}
 if(s.showKeys)line(TEXT("Shift+F Roof   Shift+J Weather   Z Car    Shift + Z   Paint     X   Park     P   Jobs     I   Rail    O   Boat    Shift+T   Taxi   T   Run   G   Find bus       U   Bus stop       Y   Board     L   Close"),38*f,109*f,white,1.12*f);
 }
