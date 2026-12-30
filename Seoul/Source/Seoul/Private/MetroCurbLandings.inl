// Jamsil tower arrival and Jeonnong upper roadway. Link and mesh checks
// happen during network assembly and streaming. The roof, rail, surface
// and post dimensions are estimates. See Grounding/Landings.csv.
template<class SurveyPoint>
void arrivalDetail(Tile& t,Builder& b,P dir,double length,const SurveyPoint& at){
 const auto saved=b.color;
 auto point=[&](double s,double lateral){
  V q=at(s,lateral,0.);
  return P(q.X,q.Y);
 };
 auto road=[&](double s){return at(s,0.,0.).Z;};
 // Level fascia, sloping roadway, separate pedestrian apron. Follow
 // the actual 64-sided base where the arcade meets the glass.
 const double eave=FMath::Max(road(0.),road(length))+5.52;
 auto shell=[&](double s){
  double a=4.81,c=17.;
  for(int j=0;j<12;++j){
   const double test=(a+c)*.5;
   if(JamsilEntrance::contains(point(s,test),0.))c=test;
   else a=test;
  }
  return c+.31;
 };
 auto canopy=[&](double s,double d,double z){return pos(point(s,d),eave+z);};
 auto under=[&](double s,double d,double h){return pos(point(s,d),road(s)+h);};
 const double end=length-.3;
 for(int part=0;part<25;part++){
  double s=.31+(end-.31)*part/25.,e=.31+(end-.31)*(part+1)/25.;
  double l=shell(s),r=shell(e);
  const auto across=point(s,5.)-point(s,4.);
  // Running curb and stone laid in narrow courses along the facade.
  b.ink(part%2?0x8a8c86:0x84847f);
  b.face(Heritage,under(s,4.82,-.84),under(e,4.82,-.84),under(e,4.82,.14),under(s,4.82,.14));
  b.face(Heritage,under(s,4.82,.14),under(e,4.82,.14),under(e,4.97,.14),under(s,4.97,.14),P(0.,0.),P(1.,1.),false,true);
  b.ink(part%5==0?0x787978:0x717475);
  b.face(Heritage,under(s,4.97,.13),under(e,4.97,.13),under(e,r,.13),under(s,l,.13),
         P(s*.8,0.),P(e*.8,r-4.97),false,true);
  b.ink(0xd5ab46);
  b.face(Heritage,under(s,4.64,.021),under(e,4.64,.021),under(e,4.73,.021),under(s,4.73,.021),
         P(0.,0.),P(1.,1.),false,true);
  if(part>=1&&part<24){
   b.ink(0x386fa2);
   b.face(Heritage,under(s,3.17,.025),under(e,3.17,.025),under(e,3.38,.025),under(s,3.38,.025),
          P(0.,0.),P(1.,1.),false,true);
  }
  // A shallow bow over the passenger lane, with continuous box fascia.
  auto lip=[&](double run){return -.91+.00265*FMath::Square(run-.47*length);};
  const double a=lip(s),c=lip(e);
  b.ink(0x9da19f);
  b.face(MetalTint,canopy(s,a,0.),canopy(e,c,0.),canopy(e,c,.57),canopy(s,a,.57));
  b.face(MetalTint,canopy(e,c,0.),canopy(s,a,0.),canopy(s,a+.18,0.),canopy(e,c+.18,0.));
  b.ink(0x535b5e);
  b.face(MetalTint,canopy(s,a-.006,.39),canopy(e,c-.006,.39),canopy(e,c-.006,.43),canopy(s,a-.006,.43));
  b.ink(0xc9cfcb);
  b.beam(MetalTint,point(s,(a+l)*.5),across,eave+.016,l-a,.104,.33);
  if(part==24)b.beam(MetalTint,point(e,(c+r)*.5),across,eave,r-c,.104,.39);
  for(int pane=0;pane<5;pane++){
   const double d0=FMath::Lerp(a,l,pane*.2),d1=FMath::Lerp(a,l,(pane+1)*.2);
   const double d2=FMath::Lerp(c,r,(pane+1)*.2),d3=FMath::Lerp(c,r,pane*.2);
   V p=canopy(s,d0,.25),q=canopy(e,d3,.25),w=canopy(e,d2,.25),v=canopy(s,d1,.25);
   b.ink(0x94b3b7);
   b.face(DeckGlass,p,q,w,v);
   b.face(DeckGlass,v,w,q,p);
   b.ink(0xc2c8c7);
   const auto bar=point(e,d3)-point(s,d0);
   b.beam(MetalTint,(point(e,d3)+point(s,d0))*.5,bar.GetSafeNormal(),eave+.11,bar.Size()+.01,.079,.18);
  }
  if(part%4==1){
   b.ink(0xf8ebca);
   b.beam(Light,point(s,3.),dir,eave-.067,.67,.12,.069);
  }
  if(part%5==2){
   // Flared pale piers, behind the curb. Avoid projecting into the
   // wheel envelope even at the narrowest point of the glass base.
   double baseZ=road(s)+.11,stem=FMath::Max(5.64,l-.39);
   double h=eave-baseZ;
   const auto centre=point(s,stem);
   b.ink(0xcccfc8);
   b.beam(MetalTint,centre,dir,baseZ,.65,.59,h+.14);
   b.ink(0x555a5b);b.beam(MetalTint,centre,dir,baseZ,.69,.63,.33);
   b.ink(0xcdd3d0);
   auto ribs=[&](double k,double u){
    const double delta=FMath::Square(k);
    return pos(centre+dir*(u*(.31+.59*delta))-across*(.10+1.51*delta),baseZ+h*(.58+.42*k));
   };
   for(int k=0;k<5;k++){
    double f=k*.2,g=f+.2;
    b.face(MetalTint,ribs(f,-1.),ribs(f,1.),ribs(g,1.),ribs(g,-1.));
    for(double sign:{1.,-1.}){
     V u=ribs(f,sign),v=ribs(g,sign),deep=pos(across*.23,0.);
     b.face(MetalTint,u,v,v+deep,u+deep);
    }
   }
   addEdge(t,under(s-.34,stem-.32,.14),under(s+.34,stem-.32,.14));
  }
  if(part%2==0&&part>0&&part<24){
   double h=road(s)+.115;
   auto pad=point(s,5.14);
   b.ink(0x292e32);spun(b,MetalTint,pad,h,.092,.078,.85);
   b.ink(0xffba26);
   for(auto level:{.56,.69})spun(b,MetalTint,pad,h+level,.086,.085,.059);
   addEdge(t,pos(pad-dir*.015,h),pos(pad+dir*.015,h));
  }
 }
 b.color=saved;
}

template<class SurveyPoint>
void upperDetail(Tile& t,Builder& b,P dir,double length,const SurveyPoint& at){
 const auto saved=b.color;
 for(double s=4.;s<length-4.;s+=2.36){
  const auto c=at(s,0.,.012);const P p(c.X,c.Y);
  b.ink(0x544e4a);spun(b,MetalTint,p,c.Z,.146,.122,.059);
  b.ink(0xdd4f28);spun(b,Heritage,p,c.Z+.055,.063,.052,.73);
  b.ink(0xeaeae4);
  for(auto z:{.44,.56,.68})spun(b,MetalTint,p,c.Z+z,.064,.063,.051);
  addEdge(t,c-pos(dir*.017,0.),c+pos(dir*.017,0.));
 }
 b.color=saved;
}
