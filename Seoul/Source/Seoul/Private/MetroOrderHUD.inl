if(s.job.live()&&!s.aerial){
 using Step=NightShift::Step;
 const auto& work=s.job;const auto& order=s.offers[work.id];double left=w-364*f;
 bool end=work.step==Step::Done,pickup=work.door()==0;
 auto& shop=order.venue[work.door()];
 FLinearColor accent=pickup?hot:mint;
 box(left,23*f,339*f,126*f,dark);box(left,23*f,5*f,126*f,accent);
 line(FString::Printf(TEXT("NIGHT SHIFT   /   %s  %02d"),*s.stops[work.id/3].name,work.id%3+1),left+18*f,33*f,accent,1.06*f);
 signText(shop,left+18*f,60*f,295*f,24*f,white);
 double remain=FMath::Max(0.,order.path.length()-s.walked);
 FString info=end?(work.fastest?TEXT("Personal best"):TEXT("Delivered")):pickup?TEXT("Collect order"):s.detour>2.3?TEXT("Return to route"):s.waiting?TEXT("Wait for green"):measure(remain);
 line(info,left+18*f,102*f,white,1.11*f);
 line(timeText(work.clock),left+213*f,99*f,work.clock<=order.par()?mint:hot,1.22*f);
 box(left+5*f,145*f,334*f*s.walked/order.path.length(),4*f,accent);
 if(!s.showKeys){
  FString hint=end?TEXT("E   Next delivery      /      Esc   Return to car"):work.hand()?TEXT("Handing over order"):pickup?TEXT("E   Collect parcel      /      V   Camera"):s.counterGap()<=2.35?TEXT("E   Deliver parcel"):s.waiting?TEXT("Waiting at crossing     /     Keep holding Space"):TEXT("Space   Follow     Shift   Run     E   Deliver     V   View");
  if(end&&!s.recordSaved)hint=TEXT("Record could not be saved    /    E   Next job");
  double width=460*f;
  box((w-width)*.5,h-80*f,width,46*f,dark);line(hint,(w-width)*.5+16*f,h-68*f,white,1.06*f);
 }
 if(work.step==Step::Moving){
  auto p=order.at(s.walked+FMath::Clamp(s.detour<2.3?10.:0.,0.,remain));
  P d=p-s.here();
  if((aim|d)>.35&&d.Size()>1.6){
   auto v=Project(pos(p,s.terrain(p)+(remain<11.?1.97:.82))*100.);
   if(v.X>24&&v.X<w-24&&v.Y>24&&v.Y<h-90){
    P tip(v.X,v.Y);stroke(tip-P(10,9)*f,tip,dark,8*f);stroke(tip-P(-10,9)*f,tip,dark,8*f);
    stroke(tip-P(10,9)*f,tip,s.waiting?hot:mint,4*f);stroke(tip-P(-10,9)*f,tip,s.waiting?hot:mint,4*f);
   }
  }
 }
}
