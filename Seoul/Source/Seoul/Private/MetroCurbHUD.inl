using Phase=FMetroScene::RunPhase;
if(s.runPhase!=Phase::Free){
 if(s.hide)return;
 const double k=FMath::Min(w/1320.,h/742.),m=31*k;
 const FLinearColor amber(1.,.55,.158),ink(.003,.012,.019,.934),cool(.36,.79,1.),light(.88,.923,.945);
 bool ride=s.runPhase==Phase::Ride,brief=s.runPhase==Phase::Brief,receipt=s.runPhase==Phase::Receipt;
 auto band=[&](double x,double y,double dx,double dy,FLinearColor col){DrawRect(col,x,y,dx*k,dy*k);};
 auto txt=[&](FString str,double x,double y,FLinearColor col,float z=1.){line(str,x,y,col,k*z);};
 const auto& route=ride?s.ridePath:s.footRoute;
 auto labelShop=[&](double x,double y){
  auto& site=s.runSite();Sign shop;
  if(s.specialRun())shop.ids={685,991,869,0,84,543,1316};
  else if(auto* t=s.tiles.Find(FIntPoint(site.tx,site.ty)))for(auto& v:t->signs)if(v.coffee==&site){shop=v;break;}
  if(shop.ids.Num())signText(shop,x,y,226*k,24*k,white);else txt(TEXT("Cafe delivery"),x,y,light,1.33);
 };

 FString town=s.specialRun()?TEXT("Hongdae   /   Seogyo-dong"):s.stops[s.runId].name;
 FString load=s.specialRun()?TEXT("Audio cables    /    32 Jandari-ro   B1"):s.runId%3==1?TEXT("Fresh bread    /    Counter"):s.runId%3==2?TEXT("Seasonal menus    /    Counter"):TEXT("Coffee beans    /    Counter");
 if(brief||receipt){
  double y=h*.485;
  band(m,y,428,239,ink);band(m,y,5,239,receipt?mint:amber);
  txt(receipt?TEXT("DELIVERED"):FString::Printf(TEXT("SEOUL   /   RIDER      %02d   OF   26"),s.runId+1),m+25*k,y+19*k,receipt?mint:amber,1.07);
  txt(town,m+25*k,y+51*k,white,1.86);
  labelShop(m+25*k,y+96*k);
  txt(load,m+25*k,y+135*k,light,1.15);
  if(receipt){
   txt(FString::Printf(TEXT("%d / 3    %.1f s     %.0f%% intact     Best total  %d / 78"),s.rateRide(),s.tripSeconds,s.integrity,s.driverRating()),m+25*k,y+166*k,mint,1.08);
   txt(TEXT("E   Next job      R   Retry      Esc   Free roam"),m+25*k,y+201*k,white);
  }else{
   txt(FString::Printf(TEXT("%.0f m    /    Target %.0f s     /    Best %d of 3"),s.ridePath.length(),s.allowance(),s.stars[s.runId]),m+25*k,y+167*k,gray);
   txt(TEXT("E   Take job      N   Voice      Esc   Free roam"),m+25*k,y+201*k,white);
  }
 }else{
  const double remain=FMath::Max(0.,route.length()-(ride?s.roadS:s.stageS));
  const bool exchange=s.runPhase==Phase::Exchange;
  FString hint=exchange?TEXT("Passing the parcel"):ride?s.stopGap()<8.4?TEXT("S   Stop     E   Park and unload"):
   s.heldLight?TEXT("Red light    /    Waiting"):s.yielding?TEXT("Yielding to traffic"):TEXT("WASD   Ride      Space   Follow      V   View"):
   s.atCounter()?TEXT("E   Hand over parcel"):s.specialRun()&&!s.atVenue()&&remain<1.63?TEXT("E   Enter the B1 venue"):TEXT("WASD   Walk      Space   Follow      Mouse   Look");
  band(m,m,331,128,ink);band(m,m,4,128,amber);
  txt(FString::Printf(TEXT("%02d    /    %s"),s.runId+1,*town),m+19*k,m+14*k,amber,1.10);
  labelShop(m+19*k,m+41*k);
  txt(FString::Printf(TEXT("%.0f m    /    %.0f s of %.0f s    /    %.0f%%"),remain,s.tripSeconds,s.allowance(),s.integrity),m+19*k,m+84*k,light,1.04);
  band(m+19*k,m+111*k,290,3,gray*.27f);band(m+19*k,m+111*k,290.*(1.-remain/FMath::Max(.01,route.length())),3,mint);
  double x=w-m-174*k;
  band(x,m,174,174,ink);
  P centre(x+87*k,m+87*k),u(cos(s.car.heading),sin(s.car.heading)),v(-u.Y,u.X);
  auto screen=[&](P p){P d=p-s.here();return centre+P(d|v,-(d|u))*k*(ride?1.03:4.9);};
  auto stroke=[&](P a,P d,FLinearColor col,double size){DrawLine(a.X,a.Y,d.X,d.Y,col,size*k);};
  if(!s.atVenue())for(auto& pair:s.tiles)for(const auto& seg:pair.Value.roads){
   if((seg.a-s.here()).SizeSquared()>90.*90.)continue;
   P a=screen(seg.a),d=screen(seg.b);
   if((a-centre).GetAbsMax()<83*k&&(d-centre).GetAbsMax()<83*k)stroke(a,d,FLinearColor(.074,.11,.135),seg.foot?1.:3.6);
  }
  double arc=ride?s.roadS:s.stageS;
  P prev=screen(s.pt(route.at(arc).p));
  for(double j=arc;j<route.length()&&j<arc+119.;j+=1.2){
   P q=screen(s.pt(route.at(j+1.2).p));
   if((q-centre).GetAbsMax()<82*k&&(prev-centre).GetAbsMax()<82*k)stroke(prev,q,mint,3.6);prev=q;
  }
  P dot=screen(s.pt(route.track.back().p));
  if((dot-centre).GetAbsMax()<80*k)band(dot.X-4*k,dot.Y-4*k,8,8,amber);
  for(int side:{-1,1})stroke(centre+P(6*side,6)*k,centre-P(0,7)*k,white,3.);
  if(ride)txt(FString::Printf(TEXT("%02d   km/h"),int(s.car.speed*3.6)),x+39*k,m+138*k,white,1.37);
  if(ride){
   for(auto& cue:route.cues){
    double eta=cue.s-arc;
    if(eta<-.75)continue;
    if(eta>80.)break;
    band(x,m+182*k,174,37,ink);
    txt(FString::Printf(TEXT("%s    %.0f m"),cue.angle>0?TEXT("RIGHT"):TEXT("LEFT"),FMath::Max(0.,eta)),x+20*k,m+191*k,mint,1.12);
    break;
   }
  }
  if(!exchange&&remain>.69){
   auto dest=route.at(arc+(ride?10.:2.8));P p=s.pt(dest.p);
   if(((p-s.here())|u)>.42){
    double h0=s.atVenue()?s.stairHeight(s.runSite().local(p).Y):s.terrain(p)+.137;
    auto q=Project(pos(p,h0+(ride?.49:.22))*100.);P at(q.X,q.Y);
    if(at.X>m&&at.X<w-m&&at.Y>m&&at.Y<h-145*k){
     for(int side:{-1,1}){stroke(at+P(12*side,-9)*k,at,ink,7.);stroke(at+P(12*side,-9)*k,at,mint,3.7);}
    }
   }
  }
  band(m,h-86*k,483,55,ink);
  txt(hint,m+19*k,h-69*k,mint,1.13);
  txt(TEXT("R   Recover     B   Hide     Esc   End shift"),w-343*k,h-58*k,white);
 }
 if(s.riderNote>0.||s.dispatchPing<4.45){
  FString title=s.riderNote>0.?s.rideTip:s.dispatchText;
  double width=FMath::Max(240.,title.Len()*9.8+44.);
  double y=h-(brief||receipt?76.:148.)*k;
  band((w-width*k)*.5,y,width,42,ink);txt(title,(w-width*k)*.5+19*k,y+11*k,white,1.08);
 }
 return;
}
