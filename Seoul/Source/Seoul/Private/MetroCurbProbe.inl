void rideProbe(double dt){
 if(shot>=26){UE_LOG(LogTemp,Display,TEXT("RIDE_PROBE_END %d fixtures %d red %d"),shot,streetHardware,redStones);FPlatformMisc::RequestExit(false);return;}
 if(!startRide(shot)){UE_LOG(LogTemp,Display,TEXT("RIDE_INVALID %d"),shot);++shot;return;}
 auto& site=runSite();P goal=site.at(0.,-1.3);
 stream(goal,true);cycleStands(goal,true);
 int bestHits=99999999;double bestScore=1.e9;
 auto best=recordedRide(shot);
 auto test=[&](SeoulRoads::Fix a,SeoulRoads::Fix b){
  if(a.id<0||b.id<0)return;
  auto path=network.trace(network.connect(a,b),a.s,b.s);
  if(path.length()<145.||path.length()>750.)return;
  double fee=FMath::Abs(path.length()-398.)*.036+(pt(path.track.back().p)-goal).Size()*1.1;
  if(fee>bestScore)return;
  int hits=0;
  for(double s=path.length();s>=0.;s-=.29){
   auto q=path.at(s);P p=pt(q.p);
   if(!free(p,.389)||hitsDock(p,.389)||!within(p)||(network.links[q.id].flags&3))hits++;
   if(hits>bestHits)return;
  }
  P from=pt(path.track.back().p);
  for(int j=0;j<=90;j++)if(!free(FMath::Lerp(from,goal,j/90.),.31))hits+=10;
  double score=fee+hits*1000.;
  if(score<bestScore){best={a.id,a.s,b.id,b.s,path.length()};bestHits=hits;bestScore=score;}
 };
 test({best.a,best.s},{best.b,best.t});
 for(int k=0;k<9&&bestHits;k++){
  P dest=site.at(k?((k+1)/2)*(k%2?3.6:-3.6):0.,-3.2);
  auto b=network.snap(xy(dest));
  for(int j=0;j<28&&bestHits;j++){
   double theta=2.399963*j,r=385.-(j%5)*45.;
   auto a=network.snap(xy(goal+P(cos(theta),sin(theta))*r));
   test(a,b);
  }
 }
 UE_LOG(LogTemp,Display,TEXT("RIDE_BEST %d %d %d %.8f %d %.8f %.4f"),shot,bestHits,best.a,best.s,best.b,best.t,best.len);
 ++shot;
}
