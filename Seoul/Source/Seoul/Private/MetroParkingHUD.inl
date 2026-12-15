if(s.bayIndex>=0){
 const auto q=s.parkingPose();
 int wins=0;for(int best:s.parkingBest)if(best>0)wins++;
 const FLinearColor gold(1.,.66,.18),muted(.47,.58,.63);
 if(s.highView&&!s.matched){
  // Predict the body envelope using the same bicycle model as the car.
  double direction=s.car.speed>.01?1.:-1.;
  double heading=s.car.heading,curvature=tan(s.car.steer*.52)/2.86;
  P centre=s.here();
  FVector before[2];
  for(int step=0;step<28;step++){
   P forward(cos(heading),sin(heading)),normal(-forward.Y,forward.X);
   P bumper=centre+forward*direction*2.33;
   bool hazard=!s.free(centre+forward*direction*1.49,.89);
   FLinearColor tint=hazard?FLinearColor(1.,.067,.022):step<6?gold:mint;
   FVector at[2];
   for(int j=0;j<2;j++){
    P tire=bumper+normal*(j?1.:-1.);
    at[j]=Project(pos(tire,s.terrain(tire)+.185)*100.);
    if(step>0&&step%5!=0)DrawLine(before[j].X,before[j].Y,at[j].X,at[j].Y,tint,2.35*f);
    before[j]=at[j];
   }
   if(hazard||step==5||step==14||step==27)DrawLine(at[0].X,at[0].Y,at[1].X,at[1].Y,tint,1.5*f);
   if(hazard)break;
   heading+=direction*curvature*.19;
   centre+=P(cos(heading),sin(heading))*direction*.19;
  }
 }
 double l=28*f,t=27*f,r=w-311*f;
 auto plate=[&](double x,double y,double wide,double tall){DrawRect(dark,x,y,wide*f,tall*f);};
 auto label=[&](FString a,double x,double y,FLinearColor c,double scale=1.){line(a,x,y,c,float(scale*f));};
 auto metric=[&](const TCHAR* name,double value,double y,bool ok,bool angle=false){
  label(name,r+18*f,t+y*f,gray,.97);
  label(angle?FString::Printf(TEXT("%.1f deg"),value):FString::Printf(TEXT("%.2f m"),value),r+173*f,t+y*f,ok?mint:white,1.12);
  DrawRect(ok?mint:muted,r+259*f,t+(y+5)*f,6*f,6*f);
 };
 plate(l,t,310,132);DrawRect(mint,l,t,4*f,132*f);
 label(FString::Printf(TEXT("SEOUL   /   PARK      %02d   /   25"),s.bayIndex+1),l+15*f,t+10*f,mint,1.04);
 label(s.stops[s.bayIndex].name,l+15*f,t+35*f,white,1.5);
 label(s.parkingStreet(),l+15*f,t+69*f,white,1.13);
 label(FString::Printf(TEXT("Personal best  %d      Complete  %d / 25"),s.parkingBest[s.bayIndex],wins),l+15*f,t+101*f,gray,.97);
 plate(r,t,283,199);
 label(s.matched?(s.perfect?TEXT("PARKED"):TEXT("ASSIST COMPLETE")):s.demonstrate?TEXT("PARK ASSIST"):TEXT("REVERSE INTO THE BAY"),r+18*f,t+12*f,s.matched?mint:gold,1.12);
 metric(TEXT("Along bay"),q.x,47,q.end()>=0.);
 metric(TEXT("Lateral offset"),q.y,78,q.side()>=0.);
 metric(TEXT("Angle"),q.degrees(),109,q.degrees()<=7.,true);
 DrawRect(muted,r+18*f,t+145*f,247*f,3*f);
 DrawRect(mint,r+18*f,t+145*f,247*f*FMath::Min(1.,s.parkedFor/.75),3*f);
 FString status=s.matched?(s.perfect?FString::Printf(TEXT("Score    %d / 100"),FMath::Max(1,q.marks()-s.carContacts*5)):TEXT("Try it yourself with R")):
   q.fits()?TEXT("Stop and hold still"):FString::Printf(TEXT("%s   %.1f km/h      %.1f s"),s.car.speed<-.01?TEXT("R"):s.car.speed>.01?TEXT("D"):TEXT("P"),FMath::Abs(s.car.speed)*3.6,s.parkClock);
 label(status,r+18*f,t+161*f,s.matched?mint:white,1.08);
 plate(l,h-102*f,393,78);
 label(TEXT("S   Reverse     W   Drive     A / D   Steer"),l+16*f,h-91*f,white,1.08);
 label(TEXT("Space   Brake     V   Camera     Z   Assist"),l+16*f,h-60*f,mint,1.03);
 plate(w-392*f,h-102*f,364,78);
 label(TEXT("Left / Right   Change district"),w-373*f,h-91*f,white,1.08);
 label(TEXT("R   Retry       X   Return to free roam"),w-373*f,h-60*f,mint,1.04);
 return;
}
