if(s.schedule){
 const double k=FMath::Min(w/1120.,h/680.),x=(w-1016*k)*.5,y=(h-604*k)*.5;
 const FLinearColor teal(.025,.175,.212),passive(.056,.103,.14),gold(1.,.64,.18);
 auto put=[&](double a,double b,FString str,FLinearColor color,double size=1.){line(str,x+a*k,y+b*k,color,size*k);};
 auto band=[&](double a,double b,double ww,double hh,FLinearColor col){DrawRect(col,x+a*k,y+b*k,ww*k,hh*k);};
 DrawRect(FLinearColor(.002,.006,.011,.7),0,0,w,h);
 band(0,0,1016,604,dark);band(0,0,1016,3,mint);
 put(28,22,TEXT("SEOUL    /    CITY BUS"),mint,1.46);
 put(28,57,TEXT("Type a line or a five-digit stop number.   Try 708 or 02137."),white,1.12);
 band(733,20,249,66,passive);
 put(749,31,TEXT("SEARCH"),gray,.88);put(748,48,s.findLine+TEXT("_"),mint,1.62);
 put(30,107,TEXT("LINE"),gray);put(118,107,TEXT("FROM"),gray);put(427,107,TEXT("NEXT STOP"),gray);
 put(740,107,TEXT("BOARD IN"),gray);put(911,107,TEXT("STOPS"),gray);
 int firstRow=s.busIndex/8*8;
 if(!s.matches.Num())put(30,166,TEXT("No matching departure. Press Backspace to edit."),white,1.3);
 for(int n=firstRow;n<FMath::Min(firstRow+8,s.matches.Num());n++){
  int index=s.matches[n];auto& l=s.lines[index];double top=137+(n-firstRow)*48;
  bool active=n==s.busIndex;
  band(18,top,977,46,active?teal:dark);
  if(active)band(18,top,4,46,mint);
  put(30,top+10,FString::FromInt(l.line),gold,1.35);
  auto label=[&](double left,int i,const FString& code){
   put(left,top+13,code,active?white:gray,1.03);
   DrawTexture(driver->BusLabels,x+(left+61)*k,y+(top+12)*k,235*k,22*k,(i%16*256)/4096.,(i/16*24)/4096.,256./4096.,24./4096.);
  };
  label(118,l.start,l.pickup);label(427,l.finish,l.arrival);
  put(740,top+13,s.stops[l.origin].name,white,1.);
  int count=0;for(int j=index;j>=0;j=s.lines[j].next)count++;
  put(925,top+10,FString::FromInt(count),mint,1.27);
 }
 put(29,539,TEXT("Up / Down   Select     Left / Right   Page     Enter   Ride     D   Drive     Backspace   Edit     G   Close"),white,1.05);
 put(29,571,TEXT("Seoul Open Data     /     November 2026     /     Simulated service"),gray,.95);
 put(820,568,FString::Printf(TEXT("%d   /   %d"),s.matches.IsEmpty()?0:s.busIndex+1,s.matches.Num()),mint,1.13);
 return;
}
