if(s.year25&&s.dateIndex>=0&&!s.aerial&&!s.showKeys&&!s.job.live()&&!s.routing()&&!s.riding&&!s.onBoat&&!s.onTrain&&s.bayIndex<0){
 const double x=w-322*f,y=23*f;
 DrawRect(dark,x,y,298*f,84*f);DrawRect(mint,x,y,3*f,84*f);
 line(s.momentLabel(),x+15*f,y+8*f,white,1.07*f);
 FString now=s.demand.festival?TEXT("Seoul Light    /    Gwanghwamun"):s.demand.events?TEXT("Scheduled event nearby"):
  s.demand.distance>760.?TEXT("Seoul    /    City activity"):
  s.moment%24>=1&&s.moment%24<5?TEXT("Night    /    No hourly rail data"):
  s.demand.code==2534?FString::Printf(TEXT("Gwanghwamun    %d off   %d on"),s.demand.off,s.demand.on):
  FString::Printf(TEXT("Station %d     %d off   %d on"),s.demand.code,s.demand.off,s.demand.on);
 line(now,x+15*f,y+32*f,mint,.97*f);
 line(s.autoHour?TEXT("Time running     \\    Pause"):TEXT("[   ]   Scenes      Shift + [   ]   Hour"),x+15*f,y+56*f,gray,.89*f);
}
