if(s.heightSlot>=0){
 if(s.hide||FScreenshotRequest::IsScreenshotRequested())return;
 double unit=FMath::Min(w/1280.,h/720.);
 DrawRect(dark,24*unit,24*unit,351*unit,78*unit);
 DrawRect(mint,24*unit,24*unit,4*unit,78*unit);
 line(FString::Printf(TEXT("ROOFTOPS   /   %02d   OF   25       %d m"),s.heightSlot+1,FMath::RoundToInt(s.gardens[s.heightSlot].h)),43*unit,35*unit,mint,1.09*unit);
 line(s.stops[s.heightSlot].name,43*unit,59*unit,white,1.49*unit);
 DrawRect(dark,24*unit,h-92*unit,768*unit,68*unit);
 const TCHAR* action=s.heightMode==2?TEXT("A D   Orbit      C   Walk      V   Eyes      J   Light      B   Hide      Space   Photograph"):TEXT("WASD   Walk      Mouse   Look      V   View      C   Orbit      J   Light      B   Hide      Space   Photograph");
 line(action,42*unit,h-81*unit,white,1.11*unit);
 FString help=TEXT("Left / Right    Change district        E    Return to street");
 if(s.heightNote>0)help=IFileManager::Get().FileExists(*s.heightShot)?TEXT("Saved in Screenshots / Seoul"):TEXT("Taking photograph");
 line(help,42*unit,h-55*unit,mint,1.05*unit);
 return;
}
