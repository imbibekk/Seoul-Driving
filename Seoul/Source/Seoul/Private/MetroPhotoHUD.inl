if(s.photo){
 if((!s.photoReview&&FScreenshotRequest::IsScreenshotRequested())||s.photoFilm)return;
 double f=FMath::Min(w/1280.,h/720.);
 if(s.gridLines){
  for(int k:{1,2}){
   DrawLine(w*k/3.,0,w*k/3.,h,FLinearColor(1,1,1,.31),1.);
   DrawLine(0,h*k/3.,w,h*k/3.,FLinearColor(1,1,1,.31),1.);
  }
 }
 if(!s.seeControls)return;
 double x=26*f,y=23*f;
 FString place=s.postcard<0?(s.current>=0?s.stops[s.current].name:TEXT("Seoul")):s.civicTour?s.stops[s.postcard].name+FString(s.civicHigh?TEXT("   /   Roof"):TEXT("   /   Street")):s.views()[s.postcard].label;
 FString roll=s.postcard<0?TEXT("LOCAL"):FString::Printf(TEXT("%02d   /   %02d"),s.postcard+1,s.photoCount());
 if(s.housingTour){
  place=s.estates[s.homeSlot].title;
  roll=FString::Printf(TEXT("%02d  /  25"),s.homeSlot+1);
 }
 if(s.palaceSlot>=0){
  place=s.palaceSpots[s.palaceSlot].title;
  roll=FString::Printf(TEXT("%02d  /  12"),s.palaceSlot+1);
 }
 DrawRect(dark,x,y,418*f,69*f);
 DrawRect(mint,x,y,4*f,69*f);
 line(FString(s.palaceSlot>=0?TEXT("SEOUL    /    PALACES    "):s.housingTour?TEXT("SEOUL    /    APARTMENTS    "):s.civicTour?TEXT("SEOUL    /    CIVIC    "):s.placeTour?TEXT("SEOUL    /    LANDMARKS    "):s.alleyTour?TEXT("SEOUL    /    ALLEYS      "):TEXT("SEOUL    /    PHOTO       "))+roll,x+18*f,y+9*f,mint,1.04*f);
 line(place,x+18*f,y+31*f,white,1.28*f);
 DrawRect(dark,w-x-223*f,y,223*f,69*f);
 line(s.mood==0?TEXT("DAYLIGHT"):s.mood==1?TEXT("AFTER RAIN"):TEXT("BLUE HOUR"),w-x-207*f,y+9*f,mint,1.04*f);
 line(FString::Printf(TEXT("%.0f mm    /    %.1f m"),18./tan(FMath::DegreesToRadians(s.angleView*.5)),s.optic.Z-s.lastZ),w-x-207*f,y+31*f,white,1.28*f);
 DrawRect(dark,x,h-87*f,w-2*x,64*f);
 line(TEXT("WASD   Move      Mouse   Look      E Q   Height      Z X   Zoom      J   Light      T   Grid      B   Hide"),x+17*f,h-77*f,white,1.07*f);
 line(TEXT("Arrows  Travel    V  Civic / Roof    Y  Landmarks    P  Palace    G  Walk    R  Homes    U  Alleys    Space  Save    C  Resume"),x+17*f,h-51*f,mint,1.07*f);
 if(s.photoNote>0){DrawRect(dark,w*.5-184*f,h-143*f,368*f,44*f);line(s.photoMessage,w*.5-163*f,h-131*f,white,1.08*f);}
 return;
}
