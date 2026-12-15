if(s.riverBoard||s.onBoat){
 if(s.hide&&!s.riverBoard)return;
 double z=FMath::Min(w/1280.,h/720.),left=(w-1280*z)*.5,top=(h-720*z)*.5;
 auto panel=[&](double x,double y,double a,double b,FLinearColor c){DrawRect(c,left+x*z,top+y*z,a*z,b*z);};
 auto put=[&](FString msg,double x,double y,FLinearColor c,double scale=1.1){line(msg,left+x*z,top+y*z,c,scale*z);};
 auto link=[&](P a,P b,FLinearColor c,double thick){DrawLine(left+a.X*z,top+a.Y*z,left+b.X*z,top+b.Y*z,c,thick*z);};
 FLinearColor sea(.035,.204,.298,.94),sky(.265,.718,1.),peach(1.,.613,.245);
 if(s.riverBoard){
  panel(67,42,1146,636,dark);
  put(TEXT("HAN RIVER"),104,72,mint,2.25);
  put(TEXT("38.05 km    /    Open launch"),105,117,white,1.2);
  put(TEXT("STARTING POINT"),777,83,sky,1.1);
  put(s.courseWay>0?TEXT("Eastbound   >"):TEXT("<   Westbound"),1021,83,mint,1.15);
  DrawTexture(driver->Atlas,left+104*z,top+180*z,615*z,280*z,.065,.315,.87,.396);
  auto screen=[&](P p){return P(104.,180.)+(p+P(17400,6400))*(615./34800.);};
  for(int i=0;i<s.channel.Num()-1;i+=31){
   P a=screen(s.channel[i]),b=screen(s.channel[FMath::Min(i+31,s.channel.Num()-1)]);
   link(a,b,(s.chain[i]-s.marks[s.reachIndex])*s.courseWay>=0?mint:sky,3.);
  }
  for(int i=0;i<15;i++){
   bool active=i==s.reachIndex;P v=screen(s.atHan(s.marks[i]));
   if(active){panel(v.X-8,v.Y-8,16,16,peach);panel(760,122+31*i,402,30,sea);}
   panel(v.X-3,v.Y-3,6,6,active?dark:white);
   put(FString::Printf(TEXT("%02d"),i+1),780,128+31*i,active?mint:gray);
   put(s.reach(i),832,128+31*i,active?mint:white,1.15);
   put(FString::Printf(TEXT("%5.1f km"),s.marks[i]/1000.),1062,128+31*i,active?mint:gray,1.);
  }
  put(s.reach(s.reachIndex),106,494,white,1.83);
  put(FString::Printf(TEXT("%.1f km to %s"),(s.courseWay>0?s.chain.Last()-s.marks[s.reachIndex]:s.marks[s.reachIndex])/1000.,s.reach(s.courseWay>0?14:0)),107,535,mint,1.18);
  put(TEXT("Enter   Launch      /      Space   Follow the channel"),106,612,mint,1.23);
  put(TEXT("Up / Down   Select     Left / Right   Reverse     O   Close"),732,613,gray,1.07);
 }else{
  int next=s.activeWay==1?14:0;
  for(int i=0;i<15;i++)if((s.marks[i]-s.riverKm)*s.activeWay>.1&&FMath::Abs(s.marks[i]-s.riverKm)<FMath::Abs(s.marks[next]-s.riverKm))next=i;
  panel(36,562,384,119,dark);
  put(FString::Printf(TEXT("%02.0f"),s.helm.v*3.6),56,575,white,2.34);put(TEXT("km/h"),123,594,gray,1.);
  put(s.reach(next),189,578,mint,1.28);
  put(FString::Printf(TEXT("%.2f km along course"),FMath::Abs(s.marks[next]-s.riverKm)*.001),189,603,gray,.99);
  panel(56,638,343,3,sea);
  for(int i=0;i<15;i++)panel(55+s.marks[i]/s.chain.Last()*343.,636,2,7,sky);
  panel(51+s.riverKm/s.chain.Last()*343.,633,10,13,mint);
  put(s.helm.impact>0?TEXT("Shallows    /    Reverse or press Space"):s.cruise?TEXT("Cruising    /    WASD to take control"):TEXT("WASD   Helm     Space   Join course"),55,651,s.helm.impact>0?peach:white,1.);
  panel(764,640,480,41,dark);put(TEXT("O  Route     V  View     J  Light     B  Hide     R  Reset     E  Drive"),781,652,white,1.);
 }
 return;
}
