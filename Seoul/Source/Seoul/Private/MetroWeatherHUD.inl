if(s.almanac){
 const double k=FMath::Min(w/1280.,h/720.);
 auto& r=s.archive[s.dateIndex];
 DrawRect(dark,24*k,24*k,372*k,224*k);
 DrawRect(mint,24*k,24*k,3*k,224*k);
 auto label=[&](FString str,int y,FLinearColor ink,float scale){line(str,47*k,y*k,ink,scale*k);};
 label(TEXT("SEOUL    /    WEATHER REPLAY"),42,mint,1.14);
 label(s.stamp(s.dateIndex),70,white,1.37);
 label(FString::Printf(TEXT("%s    %.1f C"),s.description(r),r.temperature),102,white,1.68);
 label(FString::Printf(TEXT("Wind   %.1f m/s       Cloud   %.0f%%"),r.speed,r.cloud),141,gray,1.13);
 label(FString::Printf(TEXT("Rain   %.1f mm       Snow   %.2f cm"),r.rain,r.snow),168,gray,1.13);
 label(TEXT("Hourly estimate   /   Open-Meteo   +   ERA5"),210,gray,.95);
 DrawRect(dark,24*k,256*k,372*k,65*k);
 label(s.seasonMenu?FString::Printf(TEXT("G    Visit %s"),s.outings[s.seasonPick].road):TEXT("Q    Explore seasonal drives"),264,mint,1.09);
 label(FString::Printf(TEXT("%s    /    Ground snow  %.1f cm"),s.seasonMenu?TEXT("Q    Weather"):TEXT("ERA5-Land"),s.snowDepth*100.),291,gray,.99);
 double left=(w-1232*k)/2;
 DrawRect(dark,left,h-140*k,1232*k,118*k);
 for(int i=0;i<8;i++){
  bool selected=s.dateIndex==(s.seasonMenu?s.outings[i].at:s.highlights[i].at);
  double x=left+(18+151*i)*k;
  DrawRect(selected?mint:gray,x,h-120*k,137*k,selected?3*k:k);
  line(FString::Printf(TEXT("%d   %s"),i+1,s.seasonMenu?s.outings[i].title:s.highlights[i].title),x,h-108*k,selected?mint:white,.94*k);
 }
 line(TEXT("Left / Right    Hour        Up / Down    Day        Shift    x7"),left+18*k,h-61*k,gray,1.07*k);
 line(s.weatherPlay?TEXT("Space    Pause"):TEXT("Space    Play"),left+493*k,h-61*k,mint,1.07*k);
 line(TEXT("Enter    Apply        Esc    Cancel        Backspace    Reset"),left+713*k,h-61*k,white,1.07*k);
 return;
}
