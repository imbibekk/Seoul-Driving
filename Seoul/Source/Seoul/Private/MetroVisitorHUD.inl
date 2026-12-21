if(s.visitorMenu){
 const double f=FMath::Min(w/1140.,h/695.);
 const double left=w*.5-526.*f,top=h*.5-302.*f;
 const FLinearColor panel(.006,.014,.023,.985),quiet(.025,.048,.062),dim(.36,.515,.585),gold(1.,.64,.27);
 auto fill=[&](double x,double y,double a,double b,FLinearColor tone){DrawRect(tone,left+x*f,top+y*f,a*f,b*f);};
 auto put=[&](double x,double y,FString text,FLinearColor tone,double scale=1.){
  line(text,left+x*f,top+y*f,tone,scale*f);
 };
 DrawRect(FLinearColor(.001,.003,.009,.59),0,0,w,h);
 fill(0,0,1052,604,panel);fill(0,0,1052,3,mint);
 put(33,23,TEXT("SEOUL    /    VISITOR DRIVES"),white,1.68);
 put(405,28,s.visitorReturn?TEXT("END        <"):TEXT("START     <"),dim,1.);
 put(511,27,s.visitorFrom<0?TEXT("Current lane"):s.visitorOrigins[s.visitorFrom].label,mint,1.10);
 if(s.visitorFrom>=0)put(511,47,SeoulDongs::starts[s.visitorFrom],gray,.89);
 else if(s.nearestDong>=0)put(511,47,SeoulDongs::list[s.nearestDong].label,gray,.89);
 put(695,28,TEXT(">"),dim,1.);
 put(875,28,TEXT("F8 / ESC    CLOSE"),gray,.95);
 fill(32,69,988,1,quiet);
 put(39,86,TEXT("ROUTE"),dim,.92);put(102,86,s.visitorReturn?TEXT("DEPARTURE"):TEXT("DESTINATION"),dim,.92);put(302,86,TEXT("DISTRICT"),dim,.92);
 for(int i=0;i<s.visitorCount;i++){
  const auto& item=s.visitorPlaces[i];bool selected=s.visitorPick==i;
  double y=113.+i*37.;
  if(selected){fill(32,y-1,422,36,quiet);fill(32,y-1,3,36,mint);}
  put(48,y+8,i==10?FString(TEXT("Y")):FString::FromInt((i+1)%10),selected?mint:dim,1.12);
  put(102,y+8,item.label,selected?mint:white,1.10);
  put(302,y+9,item.district,selected?white:gray,.98);
 }
 const auto& place=s.visitorPlaces[s.visitorPick];
 const bool routeOK=s.visitorPath.track.size()>1;
 const P dest=s.visitorReturn&&routeOK?s.pt(s.visitorPath.track.back().p):P(place.x,place.y);P low=s.visitorSource.ComponentMin(dest),high=s.visitorSource.ComponentMax(dest);
 for(const auto& point:s.visitorPath.track){
  auto p=s.pt(point.p);low=low.ComponentMin(p);high=high.ComponentMax(p);
 }
 // Render the existing unlabelled transport atlas. Typeset district names
 // at screen resolution, keeping each label clear of the preview path.
 constexpr double mw=532.,mh=319.,mx=488.,my=91.;
 double scale=FMath::Max(3400./mw,FMath::Max((high.X-low.X)/(mw-88.),(high.Y-low.Y)/(mh-70.)));
 double sw=FMath::Min(40000.,mw*scale),sh=FMath::Min(40000.,mh*scale);
 P mid=(low+high)*.5;
 P uv(FMath::Clamp(mid.X+20000.-.5*sw,0.,40000.-sw),FMath::Clamp(mid.Y+19000.-.5*sh,0.,40000.-sh));
 auto pixel=[&](P p){P d=p+P(20000,19000)-uv;return P(mx+d.X*mw/sw,my+d.Y*mh/sh);};
 fill(mx,my,mw,mh,quiet);
 DrawTexture(driver->TransportBase,left+mx*f,top+my*f,mw*f,mh*f,uv.X/40000.,uv.Y/40000.,sw/40000.,sh/40000.,FLinearColor(.84,.91,.97),BLEND_Opaque);
 TArray<P,TInlineAllocator<25>> written;
 for(int i=0;i<25;i++){
  P q=pixel(s.stops[i].point);
  FString name=s.stops[i].name;name.RemoveFromEnd(TEXT("-gu"));
  float tw=0,th=0;GetTextSize(name,tw,th,nullptr,1.f);
  double half=tw*.465;
  if(q.X<mx+half+15||q.X>mx+mw-half-15||q.Y<my+54||q.Y>my+mh-36)continue;
  bool busy=(q-pixel(s.visitorSource)).Size()<half+19||(q-pixel(dest)).Size()<half+19;
  for(P other:written)if(FMath::Abs(other.X-q.X)<96.&&FMath::Abs(other.Y-q.Y)<26.)busy=true;
  if(!busy)for(const auto& node:s.visitorPath.track){
   P p=pixel(s.pt(node.p));
   if(FMath::Abs(p.X-q.X)<half+8.&&FMath::Abs(p.Y-q.Y)<17.){busy=true;break;}
  }
  if(busy)continue;
  written.Add(q);
  put(q.X-half+1.,q.Y-6.,name,panel,.93);
  put(q.X-half,q.Y-7.,name,FLinearColor(.55,.73,.80),.93);
 }
 if(routeOK)for(int pass=0;pass<2;pass++){
  P last=pixel(s.visitorSource);
  for(const auto& point:s.visitorPath.track){
   P to=pixel(s.pt(point.p));
   if((to-last).SizeSquared()<1.25)continue;
   DrawLine(left+last.X*f,top+last.Y*f,left+to.X*f,top+to.Y*f,pass?mint:panel,(pass?3.2:6.9)*f);
   last=to;
  }
 }
 auto locator=[&](P p,FLinearColor col){P q=pixel(p);fill(q.X-7,q.Y-7,14,14,panel);fill(q.X-4.5,q.Y-4.5,9,9,col);};
 locator(s.visitorSource,white);locator(routeOK?s.pt(s.visitorPath.track.back().p):dest,gold);
 fill(mx+11,my+10,173,26,panel);
 fill(mx+21,my+20,6,6,white);put(mx+33,my+15,TEXT("Start"),white,.89);
 fill(mx+89,my+20,6,6,gold);put(mx+101,my+15,TEXT("Approach"),gold,.89);
 // The bar uses the exact displayed metres per pixel, including the crop.
 double metres=sw<5500.?500.:sw<13000.?1000.:sw<26000.?2000.:5000.;
 double bar=metres*mw/sw;
 fill(mx+mw-bar-78,my+mh-32,bar+67,23,panel);
 fill(mx+mw-bar-69,my+mh-20,bar,1.75,white);
 for(double d:{0.,bar-1.5})fill(mx+mw-bar-69+d,my+mh-23,1.5,5,white);
 put(mx+mw-61,my+mh-28,metres<1000.?FString(TEXT("500 m")):FString::Printf(TEXT("%d km"),int(metres/1000.)),white,.86);
 put(489,425,s.visitorReturn?s.visitorOrigins[s.visitorFrom].label:place.label,white,1.43);
 put(683,430,s.visitorReturn?SeoulDongs::starts[s.visitorFrom]:SeoulDongs::goals[s.visitorPick],gray,.94);
 put(877,426,routeOK?FString::Printf(TEXT("%.2f km"),s.visitorPath.length()*.001):FString(TEXT("No route")),routeOK?mint:gold,1.32);
 FString metric=place.area;
 if(place.rank)metric+=FString::Printf(TEXT("    /    Area rank #%d"),place.rank);
 if(place.growth>0.)metric+=FString::Printf(TEXT("    /    +%.1f%% year on year"),place.growth);
 if(s.visitorReturn)metric=FString::Printf(TEXT("From %s    /    Inbound approach"),place.label);
 put(489,460,metric,gold,1.02);
 put(489,484,TEXT("Kakao Mobility   /   Foreign visitor taxi drop-offs by area   /   Jan-Oct 2026"),gray,.90);
 put(489,505,TEXT("Areas    /    Statistics Korea SGIS    /    vuski/admdongkor   2026.10"),dim,.83);
 fill(32,535,988,1,quiet);
 put(36,557,TEXT("Left / Right   District"),gray,.96);
 put(225,557,TEXT("Up / Down   Place"),gray,.96);
 if(s.namsanActive)put(392,557,TEXT("R   Reverse"),mint,.99);
 put(535,557,routeOK?(s.visitorFrom<0?TEXT("Enter     Set GPS from this lane"):TEXT("Enter     Move to selected start and drive")):TEXT("Choose another point or move to a public road"),routeOK?mint:gold,1.07);
 return;
}

