// Landings are water supported. Only the deck and the gangway centrelines
// come from the map. The freeboard and cladding are visual estimates.
void accessRamp(Builder& b,const SeoulVenues::Ramp& g,double deck,bool sparse){
 P start(g.x0,g.y0),end(g.x1,g.y1),u=(end-start).GetSafeNormal(),v=outward(u);
 double z=publicLevel(end)+.092;
 // An elevated road above the Oksu landing can raise the coarse terrain
 // at the end of a gangway. Avoid cutting a high ramp across that road.
 if(z>deck+6.5)z=deck+6.5;
 if(z<deck-.25)z=deck-.25;
 V a=pos(start-u*.14,deck+.049),d=pos(end+u*.15,z),edge=pos(v*1.23,0.),up(0.,0.,1.);
 b.ink(0xbabbb4);
 b.face(Heritage,a-edge,d-edge,d+edge,a+edge,P(0,0),P(1,1),false,true);
 if(verifyGrade)UE_LOG(LogTemp,Display,TEXT("PUBLIC_RAMP at %.2f %.2f waterdeck %.2f bank %.2f model %.2f"),start.X,start.Y,deck,publicLevel(end),z);
 for(int s:{-1,1}){
  V p=a+edge*s,q=d+edge*s;
  rod3(b,p-up*.14,q-up*.14,.19,0xbfc1b9,4);
  if(sparse)continue;
  for(double h:{.35,.67,1.05})rod3(b,p+up*h,q+up*h,h>1?.065:.034,h>1?0x526166:0xb9bec0,4);
  int posts=FMath::Max(3,FMath::CeilToInt((end-start).Size()/2.31));
  for(int k=0;k<=posts;k++){
   auto m=FMath::Lerp(p,q,double(k)/posts);
   rod3(b,m,m+up*1.07,.061,0x989f9e,4);
   if(k%4==0)rod3(b,m+up*.5,m+up*.68,.084,0xfaf5cf,4,Light);
  }
 }
}
void waterLanding(Builder& b,const Venue& r,double z,int band){
 const P centre(r.x,r.y),u(r.ux,r.uy),v=outward(u);
 const bool publicPier=r.type==SeoulVenues::River;
 const int levelsCount=publicPier?r.floors:1;
 const double w=r.w,d=r.d,top=z+r.height;
 const double floor=(r.height-.44)/levelsCount;
 auto beam=[&](int tint,P pt,double h,double width,double depth,double thick,int mat=Heritage){
  b.ink(tint);b.beam(mat,pt,u,h,width,depth,thick);
 };
 venueBand(b,r,z-1.82,z-.24,0x32434d,MetalTint);
 venueBand(b,r,z-.24,z,0xc4c7bf);
 venuePlate(b,r,z,0x969895);
 // The local +Y axis is the building depth. Offset the service stair at
 // opposite ends to follow each pier's long axis and roof configuration.
 const int serviceEnd=(r.caption==SeoulPlaces::Ttukseom||r.caption==SeoulPlaces::Mangwon)?-1:1;
 if(!band)for(int i=0;i<r.outer;i++){
  P a=mapPin(r.ring[i]),end=mapPin(r.ring[(i+1)%r.outer]);
  int n=FMath::CeilToInt((a-end).Size()/2.98);
  for(int k=0;k<n;k++){
   P at=FMath::Lerp(a,end,(k+.5)/n);
   b.ink(0x252c30);b.beam(Heritage,at,(end-a).GetSafeNormal(),z-1.12,.29,.51,.91);
  }
 }
 for(int j=0;j<levelsCount;j++){
  double h=z+floor*j;
  const double width=w*(levelsCount==3&&j==2?.82:.89),depth=d*(j==0?.69:.78);
  beam(0x425765,centre,h,width,depth,floor-.32);
  beam(0xd2d1cb,centre,h+floor-.37,width+1.64,depth+.98,.42);
  if(band)continue;
  for(int s:{-1,1}){
   P mid=centre+v*s*(depth*.5+.048);
   double bay=width/FMath::Max(4,FMath::CeilToInt(width/2.));
   int bayCount=FMath::RoundToInt(width/bay);
   for(int k=0;k<bayCount;k++){
    auto pt=mid+u*((k+.5)*bay-width*.5);
    int silver=((k*7+j)%11==2?0x688596:0x507181);
    beam(silver,pt,h+.27,bay-.073,.092,floor-.95,MetalTint);
    beam(0xdeddd8,pt-u*(bay*.5),h+.04,.085,.171,floor-.41,MetalTint);
    if(j==0&&k>bayCount*.31&&k<bayCount*.69){
     beam(0xa5b2b2,pt+v*(s*.06),h+1.04,bay,.045,.064);
     if(k%2==0)beam(0x353e42,pt+u*(bay*.38)+v*(s*.115),h+.84,.061,.064,.72);
    }
   }
   beam(0x424f54,mid,h+floor-.82,width+.07,.235,.19);
   beam(0xddd8cd,mid+v*(.34*s),h+floor-.431,width*.974,.083,.073,Light);
   if(j==0&&publicPier){
    auto q=mid+v*(s*.783);
    beam(0x174967,q,h+2.52,11.48,.173,.92);
    caption(b,SeoulPlaces::BoatBus,q+v*(s*.117)-u*(1.89*s),u*s,h+2.72,3.35,.52,0xe3f4ec);
    caption(b,r.caption,q+v*(s*.117)+u*(2.44*s),u*s,h+2.72,2.17,.52,0xf4efdb);
    beam(0x60c6cc,q+v*(s*.106)+u*(.399*s),h+2.71,.052,.04,.547);
   }
   beam(0xd6dbd5,centre+u*(s*width*.5),h,.24,depth,floor-.38);
  }
 }
 const int tint=publicPier?r.tint:0x99a6a2;
 beam(tint,centre,top-.44,w*.94,d*.86,.44);
 if(!band){
  for(int s:{-1,1}){
   beam(0xe2e5de,centre+v*(d*s*.421),top-.06,w*.935,.131,.19);
   beam(0xe2e5de,centre+u*(w*s*.467),top-.06,.148,d*.86,.19);
  }
  if(levelsCount>1){
   auto p=centre+u*(w*serviceEnd*.337);
   beam(0xd8d9d2,p,top,w*.193,d*.45,.88);
   for(int j=0;j<4;j++)beam(0x6c7c7f,p+u*((j-1.5)*1.26),top+.87,.94,1.37,.15);
  }else if(r.caption==SeoulPlaces::Oksu||r.caption==SeoulPlaces::Magok){
   for(int j=0;j<14;j++){
    auto p=centre+u*((j-6.5)*w*.046);
    beam(0x314654,p,top+.024,w*.045,d*.505,.081,MetalTint);
    beam(0xa2adb1,p,top+.098,.022,d*.505,.017);
   }
  }
 }
 for(int i=0;i<r.nRamps;i++)accessRamp(b,r.ramps[i],z,band!=0);
 if(verifyGrade)UE_LOG(LogTemp,Display,TEXT("PUBLIC_PIER at %.2f %.2f water %.2f ground %.2f"),r.x,r.y,z-1.34,publicLevel(centre));
}
