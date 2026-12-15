auto signText=[&](const Sign& venue,double x,double y,double width,double height,FLinearColor color){
 double size=FMath::Min(width/FMath::Max(1,venue.ids.Num()),height);
 for(int i=0;i<venue.ids.Num();i++){
  int code=venue.ids[i];
  DrawTexture(driver->LetterSheet,x+i*size,y+(height-size)*.5,size,size,(code%64)/64.,(code/64)/64.,1./64.,1./64.,color,BLEND_Additive);
 }
};
auto timeText=[](double t){return FString::Printf(TEXT("%02d:%05.2f"),int(t)/60,fmod(t,60.));};
if(s.dispatch){
 const double scale=FMath::Min(w/1174.,h/682.),x=(w-1088*scale)*.5,y=(h-608*scale)*.5;
 const FLinearColor gold(1.,.54,.145),panel(.011,.025,.036,.97),active(.017,.132,.134,.99),dim(.041,.069,.096,.94);
 auto band=[&](double a,double b,double width,double height,FLinearColor col){DrawRect(col,x+a*scale,y+b*scale,width*scale,height*scale);};
 auto put=[&](double a,double b,FString str,FLinearColor color,double k=1.){line(str,x+a*scale,y+b*scale,color,k*scale);};
 DrawRect(FLinearColor(.001,.004,.008,.72),0,0,w,h);
 band(0,0,1088,608,panel);band(0,0,1088,3,mint);
 put(26,25,TEXT("NIGHT  SHIFT"),mint,1.88);put(26,64,TEXT("SEOUL     /     FOOT COURIER"),gray,.97);
 put(364,25,s.stops[s.browse].name,white,1.75);
 put(364,65,TEXT("Up / Down   District          Left / Right   Delivery"),gray,.99);
 put(808,31,FString::Printf(TEXT("%02d / 75   Delivered"),s.book.finished()),white,1.14);
 put(808,60,FString::Printf(TEXT("%02d / 75   On time"),s.stampCount()),gold,1.04);
 DrawTexture(driver->Atlas,x+18*scale,y+124*scale,321*scale,321*scale,0,0,1,1);
 for(int i=0;i<25;i++){
  P q=(s.stops[i].point+P(20000,19000))*(321./40000.);
  if(i==s.browse){band(11+q.X,117+q.Y,14,14,dark);band(13+q.X,119+q.Y,10,10,gold);}
  else if(s.book.district(i))band(16+q.X,122+q.Y,4,4,mint);
 }
 put(22,469,TEXT("DISTRICT RECORD"),gray,.93);
 for(int j=0;j<3;j++)band(23+j*100,502,89,6,s.book.best[s.browse*3+j]?mint:dim);
 put(23,521,FString::Printf(TEXT("%d of 3 deliveries complete"),s.book.district(s.browse)),white,1.02);
 for(int i=0;i<3;i++){
  int idx=s.browse*3+i;const auto& order=s.offers[idx];double top=110.+i*147.;
  bool highlight=i==s.choice;
  band(359,top,700,134,highlight?active:dark);
  band(359,top,4,134,highlight?mint:dim);
  put(378,top+15,FString::Printf(TEXT("%02d"),i+1),highlight?mint:gray,1.4);
  put(435,top+17,TEXT("COLLECT"),gray,.87);put(435,top+53,TEXT("DELIVER"),gray,.87);
  for(int j=0;j<2;j++)signText(order.venue[j],x+521*scale,y+(top+12+36*j)*scale,323*scale,25*scale,j?white:mint);
  put(435,top+94,FString::Printf(TEXT("%.0f m     /     %d crossings     /     Target %.0f s"),order.path.length(),order.calls.Num(),order.par()),gray,1.);
  int best=s.book.best[idx];put(898,top+19,TEXT("BEST TIME"),gray,.9);
  put(898,top+49,best?timeText(best*.01):TEXT("Unplayed"),best?gold:white,1.19);
  if(best&&best<=order.par()*100)put(898,top+94,TEXT("ON TIME"),mint,.91);
 }
 put(26,567,TEXT("P   Close"),gray,1.04);
 put(364,567,TEXT("E   Pick up and deliver     /     Hold Space to follow the route"),white,1.);
 put(890,564,TEXT("Enter   Start"),mint,1.27);
 return;
}
