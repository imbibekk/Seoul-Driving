// Match the original flat footway polylines before replacing them.
// Elevations and materials are reconstructed from the published clearance,
// the surveyed ends, terrain, and on-site photographs. All dimensions in m.
// Dorimcheon-ro footbridge (OSM 552128775). It connects to the
// station concourse between the train floor and two elevated road decks.
// The width, heights, glass, supports and tread spacing are modeled.
// Keep this independent of the five posted clearances in the city file.
static constexpr int guroPass=5;
static const SeoulOverpass::Span& walkSpan(int id){
 static constexpr SeoulOverpass::Span entry={-7,9,173,-6688.63,9820.80,-6727.95,9892.41,3.18,-15.973,4.5};
 return id==guroPass?entry:SeoulOverpass::spans[id];
}
struct Boardwalk {
 int index;
 P a,b,u,v;
 double length,top,width,cap;
 explicit Boardwalk(int id):index(id){
  const auto& s=walkSpan(id);
  a=P(s.ax,s.ay);b=P(s.bx,s.by);u=(b-a).GetSafeNormal();v=P(-u.Y,u.X);
  length=(b-a).Size();top=s.top;width=s.width;
  cap=id==0?.57:id==1?1.146:id==3?1.22:id==4?.88:id==guroPass?1.114:.97;
 }
 int entries()const{return index==0?1:index==2||index==4||index==guroPass?4:2;}
 P anchor(bool atSecondLanding)const{return atSecondLanding?b:a;}
 P metres(double d,double across=0.)const{return a+u*d+v*across;}
 bool nearby(P p)const{
  return (p-(a+b)*.5).GetAbsMax()<=.5*length+24.;
 }
};
struct Flight{
 P toe,knee,head;
 double start,finish,wide,first,run;
 int steps;
 double inclined=0.;
 void init(bool flatHead=false){
  first=(knee-toe).Size();
  run=first+(head-knee).Size();inclined=flatHead?first:run;
  steps=FMath::Max(1,FMath::CeilToInt((finish-start)/.177));
 }
 P at(double t)const{
  if(t<first)return FMath::Lerp(toe,knee,t/first);
  return FMath::Lerp(knee,head,(t-first)/(run-first));
 }
 P heading(double t)const{return (at(FMath::Min(run,t+.47))-at(FMath::Max(.0,t-.47))).GetSafeNormal();}
 double height(double d)const{
  const int stair=FMath::Clamp(FMath::CeilToInt(d*steps/inclined),0,steps);
  return FMath::Lerp(start,finish,double(stair)/steps);
 }
 double along(P p,double& side)const{
  double best=1.e6,station=0.;
  auto projectPiece=[&](P a,P b,double startAt){
   const P dir=b-a;
   const double t=FMath::Clamp(((p-a)|dir)/dir.SizeSquared(),0.,1.);
   double gap=(p-a-dir*t).SizeSquared();
   if(gap<best){best=gap;station=startAt+t*dir.Size();}
  };
  if(first>.02)projectPiece(toe,knee,0.);
  projectPiece(knee,head,first);
  side=FMath::Sqrt(best);
  return station;
 }
};
Flight stair(const Boardwalk& s,int j)const{
 // Stair toes follow the mapped step endpoints. Keep the upper landings
 // clear of the lift towers and the traffic underneath the spans.
 const bool atSecondLanding=j%2==1;
 P toe=s.a,bend=s.a,upper=s.anchor(atSecondLanding);
 double width=1.8;
 if(s.index==0){
  toe=P(858.16,4356.92);bend=P(864.42,4358.66);
  upper=s.a-s.u*.45;width=2.10;
 }else if(s.index==1){
  toe=atSecondLanding?P(918.81,3815.4):P(886.93,3836.67);
  upper+=s.v*(atSecondLanding?-1.91:1.91);width=1.69;
 }else if(s.index==2){
  const P toes[]={P(7926.02,-519.52),P(7952.91,-502.60),P(7950.42,-521.06),P(7926.02,-500.56)};
  toe=toes[j];upper+=s.v*((j==0||j==3)?1.98:-1.98);
  width=1.85;
 }else if(s.index==3){
  toe=atSecondLanding?P(17280.87,3085.27):P(17225.28,3047.36);
  upper+=s.v*(atSecondLanding?-1.59:1.59);width=2.15;
 }else if(s.index==guroPass){
  // Ways 552128773 / 764 / 766 / 770. A short, level return
  // on 552128772 and 552128768 connects each pair of stairs.
  const P toes[]={P(-6703.61,9812.96),P(-6747.31,9882.50),P(-6673.90,9828.42),P(-6711.63,9901.64)};
  const P heads[]={P(-6693.14,9818.23),P(-6732.32,9890.23),P(-6682.89,9823.72),P(-6725.05,9893.92)};
  toe=toes[j];bend=heads[j];width=1.94;
  upper+=s.v*(j<2?1.44:-1.44);
 }else{
  // The hospital overpass has four descending arms. The pair toward the
  // hospital turn around the lift shaft on the raised hospital sidewalk.
  const P toes[]={P(-3221.98,1476.04),P(-3171.46,1493.61),P(-3198.55,1453.74),P(-3181.42,1518.34)};
  toe=toes[j];width=1.76;
  if(j==2)bend=P(-3207.84,1461.97);
  if(j==1||j==3){
   // The SE stairheads turn outward from the common landing.
   upper=s.b+s.u*(j==1?-1.15:.04)+s.v*(j==1?-1.92:1.92);
  }else if(j==0)upper=s.a+s.v*1.93;
  else upper=s.a+s.u*.77-s.v*1.87;
 }
 if(s.index!=0&&s.index!=guroPass&&!(s.index==4&&j==2))bend=toe;
 Flight f{toe,bend,upper,terrain(toe)+.137,s.top,width,0.,0.,0};
 f.init(s.index==guroPass);return f;
}
struct BridgePost {P centre;double radius;bool glass;};
static int supports(const Boardwalk& s,BridgePost* out){
 int n=0;
 auto post=[&](P p,double radius,bool lift=false){out[n++]={p,radius,lift};};
 if(s.index==0){
  post(s.a+s.u*.66,.51);
  post(s.a-s.v*2.58,1.04,true);
 }else if(s.index==1){
  post(s.a,.43);post(s.b,.43);
  post(P(892.12,3818.96),.94,true);post(s.b+s.v*3.05,.94,true);
 }else if(s.index==2){
  post(s.a,.47);post(s.b,.47);
 }else if(s.index==3){
  post(s.a,.61);post(s.b,.61);
  post(s.a-s.v*2.93,1.16,true);post(s.b+s.v*2.93,1.16,true);
 }else{
  post(s.a,.43);post(s.b,.43);
  if(s.index!=guroPass){
   post(P(-3211.72,1466.18),1.22,true);
   post(P(-3172.80,1505.69),1.22,true);
  }
 }
 return n;
}
static int nearBridge(P p){
 // Cheap rejection on every contact, including the all-stations runs.
 if(p.X>837.&&p.X<946.&&p.Y>3777.&&p.Y<4400.){
  if(p.Y>4302.)return 0;
  if(p.Y<3871.)return 1;
 }
 if((p-P(7938.,-511.)).GetAbsMax()<38.)return 2;
 if((p-P(17253.,3064.)).GetAbsMax()<55.)return 3;
 if((p-P(-3194.,1488.)).GetAbsMax()<52.)return 4;
 if((p-P(-6708.,9857.)).GetAbsMax()<56.)return guroPass;
 return -1;
}
bool upperWalk(P p,double previous,double radius,double& z)const{
 if(!namsanActive)return false;
 const int index=nearBridge(p);if(index<0)return false;
 Boardwalk s(index);
 const double d=(p-s.a)|s.u;
 double from=-s.cap,to=s.length+s.cap;
 if(index==0)to+=1.75;
 if(d>=from-.04&&d<=to+.04&&FMath::Abs((p-s.a)|s.v)+radius<=s.width*.5-.055&&
    FMath::Abs(s.top-previous)<.58){
  z=s.top;return true;
 }
 for(int i=0;i<s.entries();i++){
  Flight flight=stair(s,i);
  double side;
  const double station=flight.along(p,side);
  // A flat end on the lowest tread leaves a full-width exit into
  // the street. A circular end cap would trap the player on its rim.
  if(station<.001&&((p-flight.toe)|flight.heading(0.))<-.002)continue;
  if(side+radius>flight.wide*.5-.055)continue;
  double floor=flight.height(station);
  if(FMath::Abs(floor-previous)<.58){z=floor;return true;}
 }
 return false;
}
bool bridgeSolid(P p,double radius,double z)const{
 if(!namsanActive)return false;
 const int index=nearBridge(p);if(index<0)return false;
 const Boardwalk s(index);
 if(z>s.top+2.6||z<terrain(p)-1.8)return false;
 BridgePost posts[4];const int count=supports(s,posts);
 for(int j=0;j<count;j++){
  const auto& post=posts[j];const P delta=p-post.centre;
  if(FMath::Abs(delta|s.u)<post.radius+radius&&FMath::Abs(delta|s.v)<post.radius+radius)return true;
 }
 if(z>s.top-.38)return false;
 for(int j=0;j<s.entries();j++){
  auto f=stair(s,j);
  double side;double d=f.along(p,side);
  if(side>f.wide*.5+radius)continue;
  if(radius<=.34&&d<.74)continue;
  const double gap=f.height(d)-z;
  if(gap>-.18&&gap<(radius>.34?3.04:2.43))return true;
 }
 return false;
}
// Silver roof and green glazed screens. Keep both stair openings on
// each end landing and the approach to the concourse free of uprights.
static void guroGlass(Builder& b,P a,P d,double lo,double hi,double half){
 const FColor saved=b.color;
 const P u=(d-a).GetSafeNormal(),v(-u.Y,u.X);
 const double length=(d-a).Size();
 const bool flat=FMath::Abs(lo-hi)<.02;
 const bool landing=flat&&length>14.;
 const int n=FMath::Max(1,FMath::RoundToInt(length/2.18));
 auto point=[&](double t,double off,double h){
  return pos(FMath::Lerp(a,d,t)+v*off,FMath::Lerp(lo,hi,t)+h);
 };
 auto span=[&](int mat,double off,double up,double w,double h,uint32 col){
  b.ink(col);railBeam(b,mat,point(0.,off,up),point(1.,off,up),w,h);
 };
 span(Heritage,0.,2.748,half*2.+.30,.123,0xc6c8c0);
 span(Heritage,0.,2.637,half*2.-.13,.091,0xa3b9b9);
 for(double sign:{-1.,1.}){
  const double y=sign*(half+.009);
  span(MetalTint,sign*(half+.104),2.661,.162,.216,0x91a3a5);
  span(MetalTint,y,2.474,.131,.121,0x507270);
  for(int i=0;i<n;++i){
   // The two large spans run north-south. Their outer ends share
   // a flat, unpartitioned landing with the east-west stair arms.
   const double f=double(i)/n,g=double(i+1)/n;
   if(landing&&((a.Y<9835.&&i==0)||(d.Y>9888.&&i+1==n)))continue;
   b.ink(0x508581);
   b.face(AtriumPane,point(f,y,.168),point(g,y,.168),point(g,y,2.422),point(f,y,2.422),P(0.,0.),P(1.,1.),false,true);
   const V base=point(f,y,.097);
   b.ink(0x62878a);
   b.beam(MetalTint,P(base.X,base.Y),u,base.Z,.079,.095,2.52);
   b.ink(0xb2c1c4);
   railBeam(b,MetalTint,point(f,y,.286),point(g,y,.286),.078,.059);
   if(sign>0.)b.beam(Heritage,FMath::Lerp(a,d,f),v,base.Z+2.402,half*2.,.084,.11);
  }
 }
 b.color=saved;
}
void drawBridge(Builder& b,int site){
 const Boardwalk s(site);
 const FColor saved=b.color;
 const double z=s.top,w=s.width*.5;
 const double tail=-s.cap,end=s.length+s.cap;
 const bool roofed=site==2;
 const double railH=roofed?1.49:site==3?1.05:1.16;
 auto plate=[&](int mat,V a,V d,V e,V f){
  b.face(mat,a,d,e,f);b.face(mat,d,a,f,e);
 };
 // A thin solid rail in a true sloping plane with a horizontal width.
 auto slope=[&](int mat,P a,P d,double low,double high,double wide,double height){
  const P u=(d-a).GetSafeNormal(),v(-u.Y*wide*.5,u.X*wide*.5);
  const V p=pos(a-v,low),q=pos(d-v,high),r=pos(d+v,high),t=pos(a+v,low),h(0,0,height);
  b.face(mat,p,q,q+h,p+h);b.face(mat,r,t,t+h,r+h);
  b.face(mat,p+h,q+h,r+h,t+h);b.face(mat,t,r,q,p);
  b.face(mat,t,p,p+h,t+h);b.face(mat,q,r,r+h,q+h);
 };
 auto rail=[&](P a,P d,double lo,double hi,bool stairs){
  double length=(d-a).Size();if(length<.03)return;
  P dir=(d-a).GetSafeNormal();
  int posts=FMath::Max(1,FMath::CeilToInt(length/1.74));
  double height=stairs?1.04:railH;
  slope(Metal,a,d,lo+height,hi+height,.064,.068);
  slope(Metal,a,d,lo+.141,hi+.141,.051,.047);
  for(int j=0;j<=posts;j++){
   const double f=double(j)/posts;
   P at=FMath::Lerp(a,d,f);
   b.beam(Metal,at,dir,FMath::Lerp(lo,hi,f)-.045,.078,.078,height+.13);
   if(!stairs)b.beam(Concrete,at,dir,FMath::Lerp(lo,hi,f)+height+.064,.088,.088,.065);
  }
  if(site==guroPass){
   // Low edge and tubular rail. The separate assembly supplies the glass.
   slope(Metal,a,d,lo+.56,hi+.56,.039,.053);
  }else if(site==4||site==3){
   for(int j=1;j<=3;j++)
    slope(Metal,a,d,lo+.143+j*.203,hi+.143+j*.203,.039,.041);
  }else{
   int pickets=FMath::Max(1,FMath::RoundToInt(length/.151));
   for(int j=0;j<pickets;j++){
    const double f=(j+.5)/pickets;
    b.beam(Metal,FMath::Lerp(a,d,f),dir,FMath::Lerp(lo,hi,f)+.158,.028,.029,height-.13);
   }
  }
 };
 // The Baebong school crossing has a curved canopy over the deck and
 // all four approaches. The ribs stay separate from the traffic below.
 auto shade=[&](P a,P d,double lo,double hi,double half){
  const P u=(d-a).GetSafeNormal(),v(-u.Y,u.X);
  auto at=[&](P p,double h,int k){
   double t=k/5.-1.;
   return pos(p+v*(t*half),h+2.31+.42*FMath::Sqrt(FMath::Max(0.,1.-t*t)));
  };
  b.ink(0xb4aaa1);
  for(int k=0;k<10;k++)plate(Heritage,at(a,lo,k),at(d,hi,k),at(d,hi,k+1),at(a,lo,k+1));
  b.color=saved;
  for(double sign:{-1.,1.}){
   slope(Metal,a+v*(sign*half),d+v*(sign*half),lo+2.27,hi+2.27,.08,.084);
  }
  int ribs=FMath::CeilToInt((d-a).Size()/2.38);
  for(int j=0;j<=ribs;j++){
   double f=double(j)/ribs,h=FMath::Lerp(lo,hi,f);
   P p=FMath::Lerp(a,d,f);
   for(int k=0;k<10;k++){
    V x=at(p,h,k),y=at(p,h,k+1);P along(u*.031);
    V left(along.X,along.Y,0),up(0,0,.04);
    plate(Metal,x-left+up,y-left+up,y+left+up,x+left+up);
   }
   for(double sign:{-1.,1.})b.beam(Metal,p+v*(sign*half),u,h-.047,.067,.078,2.39);
  }
 };
 // Longitudinal steel girders and the non-slip wearing course.
 b.beam(Concrete,s.metres(s.length*.5),s.u,z-.26,end-tail,s.width,.202);
 for(double side:{-1.,1.}){
  b.ink(site==4?0xdde1df:0x7b8587);
  b.beam(Heritage,s.metres(s.length*.5,side*(w-.18)),s.u,z-.633,end-tail,.205,.405);
  b.color=saved;
  b.beam(Metal,s.metres(s.length*.5,side*(w-.18)),s.u,z-.662,end-tail,.318,.043);
  b.beam(Metal,s.metres(s.length*.5,side*(w-.046)),s.u,z-.139,end-tail,.102,.186);
 }
 for(double along=tail;along<end;along+=2.82){
  b.beam(Metal,s.metres(along+.04),s.v,z-.459,s.width-.41,.08,.249);
 }
 auto surface=[&](double a,double d){
  const int bands=FMath::CeilToInt((d-a)/2.18);
  for(int j=0;j<bands;j++){
   double t0=FMath::Lerp(a,d,double(j)/bands),t1=FMath::Lerp(a,d,double(j+1)/bands);
   b.face(Floor,pos(s.metres(t0,-w),z),pos(s.metres(t1,-w),z),
          pos(s.metres(t1,w),z),pos(s.metres(t0,w),z),P(t0*.6,0.),P(t1*.6,s.width*.6),false,true);
   for(double side:{-1.,1.})
    b.beam(Concrete,s.metres(.5*(t0+t1),side*(w-.107)),s.u,z+.002,t1-t0,.086,.018);
  }
 };
 surface(tail,site==0?end+1.75:end);
 // Entrances run along the side of the landings at the three transverse
 // stairs. The open end of the first deck meets the actual hill street.
 for(double sign:{-1.,1.}){
  double offset=sign*(w-.05);
  double lo=1.06,hi=s.length-1.06;
  if(site==0){lo=sign>0?tail:1.37;hi=end;}
  if(site==4){lo=1.93;hi=s.length-2.18;}
  rail(s.metres(lo,offset),s.metres(hi,offset),z,z,false);
 }
 if(site!=0)for(double cap:{tail,end})rail(s.metres(cap,-w),s.metres(cap,w),z,z,false);
 if(roofed)shade(s.a,s.b,z,z,w-.042);
 if(site==guroPass){
  // Split the roof where the station's existing slab fits over it.
  guroGlass(b,s.metres(tail),s.metres(28.74),z,z,w);
  guroGlass(b,s.metres(46.77),s.metres(end),z,z,w);
 }
 if(site==0||site==3){
  int lamps=site==0?1:2;
  for(int j=1;j<=lamps;++j){
   P p=s.metres(s.length*j/(lamps+1.),w-.114);
   b.beam(Metal,p,s.u,z,.108,.105,3.69);
   b.beam(Slate,p-s.v*.365,s.v,z+3.59,.82,.165,.114);
   b.beam(Light,p-s.v*.596,s.v,z+3.57,.35,.147,.04);
  }
 }
 for(int j=0;j<s.entries();j++){
  auto f=stair(s,j);
  // The treads and the contact solver use the same discrete rise.
  for(int k=0;k<f.steps;k++){
   const double d0=f.inclined*k/f.steps,d1=f.inclined*(k+1.)/f.steps;
   double y=f.height(.5*(d0+d1));
   P a=f.at(d0),d=f.at(d1),u=(d-a).GetSafeNormal();
   double len=(d-a).Size();
   b.beam(Concrete,(a+d)*.5,u,y-.244,len+.016,f.wide,.244);
   b.beam(Metal,a+u*.012,u,y+.001,.038,f.wide-.092,.007);
  }
  if(f.inclined<f.run){
   const P dir=(f.head-f.knee).GetSafeNormal();
   b.beam(Floor,(f.knee+f.head)*.5,dir,z-.253,f.run-f.inclined+.042,f.wide,.253);
  }
  auto part=[&](P a,P d,double lo,double hi){
   const P u=(d-a).GetSafeNormal(),v(-u.Y,u.X);
   slope(Metal,a,d,lo-.42,hi-.42,f.wide-.074,.284);
   for(double sign:{-1.,1.}){
    const double side=sign*(f.wide*.5-.048);
    slope(Concrete,a+v*side,d+v*side,lo-.425,hi-.425,.105,.568);
    rail(a+v*side,d+v*side,lo+.097,hi+.097,true);
   }
   if(roofed)shade(a,d,lo,hi,.5*f.wide-.032);
   if(site==guroPass)guroGlass(b,a,d,lo,hi,.5*f.wide);
  };
  if(f.first>.1){
   double mid=f.height(f.first);
   part(f.toe,f.knee,f.start,mid);
   part(f.knee,f.head,mid,f.finish);
   b.beam(Concrete,f.knee,f.heading(f.first),mid-.223,.46,f.wide,.179);
   b.beam(Metal,f.knee,f.heading(f.first),terrain(f.knee),.293,.296,mid-terrain(f.knee)-.19);
  }else part(f.toe,f.head,f.start,f.finish);
  b.beam(Gold,f.toe+f.heading(0.)*.112,f.heading(0.),f.height(.016)+.011,.14,f.wide-.23,.018);
 }
 BridgePost posts[4];int postCount=supports(s,posts);
 for(int j=0;j<postCount;j++){
  const auto& post=posts[j];double r=post.radius;
  const P at=post.centre;
  const double base=terrain(at)-.21;
  if(!post.glass){
   b.beam(Concrete,at,s.u,base,r*1.91,r*1.84,z-base-.46);
   b.beam(Concrete,at,s.u,z-.82,1.0,s.width-.14,.564);
   continue;
  }
  // Glazed shafts. The two hospital lifts already have matching base
  // footprints in the building file, so continue them above the roof.
  double start=site==4?base+3.31:base;
  const double height=z+3.91;
  b.ink(site==4?0x86b4b6:0x488c80);
  b.beam(Acrylic,at,s.u,start,2.*r-.035,2.*r-.035,height-start);
  b.color=saved;
  b.beam(Concrete,at,s.u,height,2.*r+.31,2.*r+.31,.155);
  for(double sign:{-1.,1.}){
   for(double side:{-1.,1.}){
    b.beam(Metal,at+s.u*(sign*r)+s.v*(side*r),s.u,start,.122,.124,height-start);
   }
   for(double y=start+.23;y<height;y+=1.56){
    b.beam(Metal,at+s.u*(sign*r),s.v,y,r*2.,.084,.087);
    b.beam(Metal,at+s.v*(sign*r),s.u,y,r*2.,.084,.087);
   }
  }
  P toFoot=(s.metres(FMath::Clamp((at-s.a)|s.u,0.,s.length))-at).GetSafeNormal();
  P side(-toFoot.Y,toFoot.X);
  for(double y:{base+.29,z}){
   if(y<start)continue;
   b.beam(Slate,at+toFoot*(r+.047),side,y,1.51,.13,2.29);
   for(double sign:{-1.,1.})
    b.beam(Metal,at+toFoot*(r+.117)+side*(.328*sign),side,y,.631,.084,2.17);
   b.beam(Light,at+toFoot*(r+.153),side,y+2.2,.457,.039,.071);
  }
 }
 if(site==0){
  // Handrail running downhill from the bridge, with an opening where
  // the stair-free entrance meets the east sidewalk.
  for(int j=0;j<11;j++){
   const auto& a=SeoulNamsan::street[j];const auto& d=SeoulNamsan::street[j+1];
   P start(a.x,a.y),finish(d.x,d.y);
   P dir=(finish-start).GetSafeNormal(),side(-dir.Y,dir.X);
   int count=FMath::Max(1,FMath::CeilToInt((finish-start).Size()/1.7));
   for(int k=0;k<count;k++){
    P x=FMath::Lerp(start,finish,double(k)/count)+side*2.74;
    P y=FMath::Lerp(start,finish,double(k+1)/count)+side*2.74;
    if((x-s.b).Size()<2.92||(y-s.b).Size()<2.92)continue;
    double h0=terrain(x)+.141,h1=terrain(y)+.141;
    b.beam(Metal,x,dir,h0-.134,.089,.084,1.27);
    for(double above:{.28,.69,1.078})slope(Metal,x,y,h0+above,h1+above,.062,.061);
   }
  }
 }
 b.color=saved;
}
bool replaceOverpass(Builder& b,FIntPoint key,int mesh,int section,int points,int flags,double width,P a,P end,bool& skip){
 skip=false;
 if(!namsanActive||flags!=1)return true;
 if(key==FIntPoint(-7,9)&&mesh>=171&&mesh<=173){
  static constexpr SeoulOverpass::Piece piecesGuro[]={
   {guroPass,171,1,3,-6732.32,9890.23,-6727.95,9892.41},
   {guroPass,171,2,3,-6727.95,9892.41,-6725.05,9893.92},
   {guroPass,172,1,3,-6682.89,9823.72,-6688.63,9820.80},
   {guroPass,172,2,3,-6688.63,9820.80,-6693.14,9818.23},
   {guroPass,173,1,2,-6688.63,9820.80,-6727.95,9892.41}
  };
  for(const auto& q:piecesGuro)if(q.mesh==mesh&&section==q.section){
   if(points!=q.count||FMath::Abs(width-2.24)>.012||
      (a-P(q.ax,q.ay)).Size()>.02||(end-P(q.bx,q.by)).Size()>.02)return false;
   if(mesh==173)drawBridge(b,guroPass);
   skip=true;return true;
  }
  return false;
 }
 for(const auto& piece:SeoulOverpass::removed){
  const auto& s=SeoulOverpass::spans[piece.site];
  if(s.x!=key.X||s.y!=key.Y||piece.mesh!=mesh||piece.section!=section)continue;
  if(points!=piece.count||FMath::Abs(width-2.24)>.012||
     (a-P(piece.ax,piece.ay)).Size()>.02||(end-P(piece.bx,piece.by)).Size()>.02)return false;
  if(section==1&&mesh==s.mesh)drawBridge(b,piece.site);
  skip=true;break;
 }
 return true;
}
// Keep the original surveyed trunk and species. Reduce only an oversized
// crown overlapping the walking prism. Under the span cap the height at
// the underside of the girder, including the small transition in grade.
bool fitBridgeTree(P p,double ground,double radius,double height,V& shape)const{
 if(!namsanActive||radius<.02||height<.1)return true;
 int k=nearBridge(p);if(k<0)return true;
 const Boardwalk s(k);
 const double along=FMath::Clamp((p-s.a)|s.u,-s.cap,s.length+s.cap);
 double gap=(p-s.metres(along)).Size()-.5*s.width;
 double under=s.top-ground-.94;
 for(int j=0;j<s.entries();j++){
  auto f=stair(s,j);double side;
  double station=f.along(p,side);
  if(side-.5*f.wide>=gap)continue;
  gap=side-.5*f.wide;under=f.height(station)-ground-.65;
 }
 if(gap>radius+.4||height<under)return true;
 double side=FMath::Clamp((gap-.31)/radius,0.,1.);
 double low=FMath::Clamp(under/height,0.,1.);
 if(low>side){
  if(low<.13)return false;
  shape.Z*=low;shape.X*=FMath::Sqrt(low);shape.Y*=FMath::Sqrt(low);
 }else{
  if(side<.13)return false;
  shape.X*=side;shape.Y*=side;
 }
 return true;
}
// E at a landing uses a lift. Only expose a transfer if both ends
// are usable in the current tile, including room beside the street door.
struct LiftTrip {P place,look;double z;bool down;};
bool bridgeLift(P p,double z,LiftTrip& next)const{
 int site=nearBridge(p);
 if(!namsanActive||!car.walking||site<0)return false;
 Boardwalk s(site);BridgePost posts[4];
 const int count=supports(s,posts);
 for(int i=0;i<count;i++){
  auto& shaft=posts[i];if(!shaft.glass)continue;
  bool second=(shaft.centre-s.a).SizeSquared()>(shaft.centre-s.b).SizeSquared();
  P forward=second?-s.u:s.u;
  P deck=s.anchor(second)+forward*.62;
  const bool upstairs=FMath::Abs(z-s.top)<.3&&(p-deck).Size()<2.43;
  if(!upstairs&&(FMath::Abs(z-terrain(p)-.137)>.58||(p-shaft.centre).Size()>3.12))continue;
  if(!roadClear(deck,.29,s.top,true))continue;
  P axis=(deck-shaft.centre).GetSafeNormal();
  for(int t=0;t<24;t++){
   const double theta=PI/12.*((t%2?-1:1)*((t+1)/2));
   const P dir(axis.X*cos(theta)-axis.Y*sin(theta),axis.X*sin(theta)+axis.Y*cos(theta));
   const double extent=shaft.radius/FMath::Max(FMath::Abs(dir|s.u),FMath::Abs(dir|s.v));
   P lobby=shaft.centre+dir*(extent+.58);
   auto freeDoor=[&](P q){
    double baseZ=terrain(q)+.137,other=0.;
    return within(q)&&!upperWalk(q,baseZ,0.,other)&&clearOfTraffic(q,.38)&&
        roadClear(q,.34,baseZ,false)&&(FMath::Abs(busZ-baseZ)>2.7||!busBlock(q,.36));
   };
   if(!freeDoor(lobby)||!freeDoor(lobby+dir*.64))continue;
   if((p-lobby).Size()>1.85&&!upstairs)continue;
   next=upstairs?LiftTrip{lobby,dir,terrain(lobby)+.137,true}:LiftTrip{deck,forward,s.top,false};
   return true;
  }
 }
 return false;
}
bool useLift(){
 LiftTrip liftMove;if(!bridgeLift(here(),lastZ,liftMove))return false;
 car.x=liftMove.place.X;car.y=liftMove.place.Y;car.speed=0.;
 car.heading=atan2(liftMove.look.Y,liftMove.look.X);lastZ=liftMove.z;
 orbit=0.;tilt=0.;locate();readLimit();
 if(auto* pc=Cast<APlayerController>(owner->GetController()))if(pc->PlayerCameraManager)pc->PlayerCameraManager->SetGameCameraCutThisFrame();
 flash(liftMove.down?TEXT("Lift   /   Street level"):TEXT("Lift   /   Footbridge"),1.9);
 return true;
}
// Ground contact and road clearance in the streamed game, including the
// modified hill and both directions on each individual stair flight.
bool reviewOverpasses(){
 int liftPairs=0,samples=0,climbs=0,failures=0,under=0;
 const double saved=lastZ;
 const bool walking=car.walking;
 auto problem=[&](int site,int arm,P p,int code,double actual,double target){
  if(++failures<=32)UE_LOG(LogTemp,Display,TEXT("FOOT_HOLD site=%d stair=%d at=%.2f,%.2f reason=%d value=%.3f expected=%.3f"),site,arm,p.X,p.Y,code,actual,target);
 };
 for(int id=0;id<=guroPass;id++){
  Boardwalk s(id);
  if(!pilotStream(s.a))return false;
  auto probeWalk=[&](P p,double wanted,int arm){
   bool deck=false;const double z=surface(p,deck);
   if(!deck||FMath::Abs(z-wanted)>.262)problem(id,arm,p,1,z,wanted);
   else if(!within(p)||!roadClear(p,.24,z,deck))problem(id,arm,p,2,z,wanted);
   if(FMath::Abs(z-lastZ)>.56)problem(id,arm,p,3,z,lastZ);
   lastZ=z;++samples;
  };
  car.walking=true;
  for(int j=0;j<s.entries();j++){
   const auto f=stair(s,j);
   if(f.finish-f.start<2.6||f.steps<15||f.run<7.)return false;
   P meet=s.anchor(j%2==1);
   for(bool ascending:{true,false}){
    lastZ=ascending?f.start:s.top;
    for(int k=0;k<=240;k++){
     int n=ascending?k:240-k;
     if(n<=210){
      double station=f.run*n/210.;
      probeWalk(f.at(station),f.height(station),j);
     }else probeWalk(FMath::Lerp(f.head,meet,(n-210)/30.),s.top,j);
    }
    ++climbs;
   }
  }
  lastZ=s.top;
  for(int j=0;j<=520;j++)probeWalk(FMath::Lerp(s.a,s.b,j/520.),s.top,-1);
  if(id==0){
   for(int j=1;j<=42;j++)probeWalk(s.b+s.u*(j*.05),s.top,-2);
  }
  // Verify the rail, using the same three-dimensional player query.
  for(double sign:{-1.,1.}){
   P edge=s.metres(s.length*.5,sign*(s.width*.5-.143));
   if(roadClear(edge,.24,s.top,true))problem(id,-1,edge,4,0.,1.);
  }
  // At every flight toe test the transition from/to the unmodified pavement.
  for(int j=0;j<s.entries();j++){
   const auto f=stair(s,j);
   bool entry=false;
   for(double angle:{0.,-.62,.62,-1.19,1.19,-1.55,1.55}){
    P dir=-f.heading(0.);
    dir=P(dir.X*cos(angle)-dir.Y*sin(angle),dir.X*sin(angle)+dir.Y*cos(angle));
    lastZ=f.start;bool ok=true;
    for(int n=1;n<=25;n++){
     P pt0=f.toe+dir*(n*.055);bool deck=false;
     double h=surface(pt0,deck);
     bool pass=roadClear(pt0,.24,h,deck);
     if(!pass||FMath::Abs(h-lastZ)>.61||(n==25&&!clearOfTraffic(pt0,.24))){
      if(angle==0.)UE_LOG(LogTemp,Display,TEXT("FOOT_EDGE site=%d arm=%d step=%d pass=%d deck=%d delta=%.2f"),id,j,n,int(pass),int(deck),h-lastZ);
      ok=false;break;
     }
     lastZ=h;
    }
    if(ok){entry=true;break;}
   }
   if(!entry)problem(id,j,f.toe,10,0.,1.);
  }
  if(id!=2&&id!=guroPass)for(int k=0;k<(id==0?1:2);k++){
   P upper=s.anchor(k==1)+s.u*(k==1?-.62:.62);
   LiftTrip bottom,top;
   if(!bridgeLift(upper,s.top,bottom)||!bottom.down||!bridgeLift(bottom.place,bottom.z,top)||
      top.down||(upper-top.place).Size()>.02||FMath::Abs(s.top-top.z)>.02)
    problem(id,k,upper,11,0.,1.);
   else {
    UE_LOG(LogTemp,Display,TEXT("FOOT_LIFT site=%d side=%d xy=%.2f,%.2f"),id,k,bottom.place.X,bottom.place.Y);
    ++liftPairs;
   }
  }
  car.walking=false;
  double minimum=1.e6;int onStreet=0;
  if(id==guroPass){
   // The original five surveys cross local streets. Here the upper
   // decks are the limiting case, so test the fitted lane field too.
   int raisedTests=0;double gap=1.e8;
   for(double a=0.;a<=s.length+.05;a+=.125){
    for(double side:{-.5,0.,.5}){
     const P at=s.metres(a,s.width*side);
     const auto p=xy(at);
     network.around(p,14.,[&](int link){
      const auto& row=network.links[link];
      if(!network.activeLink(link)||row.len<.02||row.flags&1)return;
      const auto u=network.dir(link),delta=p-network.nodes[row.a].p;
      const double along=FMath::Clamp(delta.dot(u),0.,row.len);
      if((delta-u*along).length()>row.width*.5)return;
      const double surfaceZ=network.zAt(link,along)+.137;
      const double space=s.top-.662-surfaceZ;
      gap=FMath::Min(gap,space);++raisedTests;
      if(space<walkSpan(id).clearance-.012||bridgeSolid(at,.96,surfaceZ))
       problem(id,link,at,12,space,walkSpan(id).clearance);
     });
    }
   }
   UE_LOG(LogTemp,Display,TEXT("FOOT_RIVER samples=%d minimum=%.3f"),raisedTests,gap);
   if(raisedTests<500)return false;
  }
  for(const auto& pair:tiles)for(const auto& r:pair.Value.roads){
   if(r.foot||r.w<1.38||r.bridge)continue;
   const P path=r.b-r.a;
   for(double shift:{-.34*s.width,0.,.34*s.width}){
    P centre=s.a+s.v*shift;
    double den=cross(s.u,path);
    if(FMath::Abs(den)<.0001)continue;
    double t=cross(r.a-centre,s.u)/den,d=cross(r.a-centre,path)/den;
    if(t<0.||t>1.||d<0.||d>s.length)continue;
    P p=centre+s.u*d;
    double z=terrain(p)+.137;
    double clear=s.top-.662-z;
    minimum=FMath::Min(minimum,clear);++onStreet;++under;
    if(clear+.012<walkSpan(id).clearance)problem(id,-1,p,5,clear,walkSpan(id).clearance);
    if(bridgeSolid(p,1.12,z))problem(id,-1,p,6,z,0.);
    double other=0.;
    if(upperWalk(p,z,0.,other))problem(id,-1,p,7,z,other);
   }
  }
  UE_LOG(LogTemp,Display,TEXT("FOOT_SPAN site=%d length=%.2f width=%.2f top=%.3f roads=%d clearance=%.3f"),id,s.length,s.width,s.top,onStreet,minimum);
  if(!onStreet)return false;
 }
 int roadSamples=0;
 for(int id:SeoulNamsan::hillLanes){
  const auto& link=network.links[id];
  for(int k=0;k<=64;k++){
   double d=link.len*k/64.;P p=pt(network.laneAt(id,d,1));
   if(!pilotStream(p))return false;
   lastZ=network.zAt(id,d)+.137;bool deck=false;
   double z=surface(p,deck);
   if(FMath::Abs(z-lastZ)>.63||!roadClear(p,.96,z,deck))problem(0,-3,p,8,z,lastZ);
   ++roadSamples;
  }
 }
 car.walking=walking;lastZ=saved;
 UE_LOG(LogTemp,Display,TEXT("FOOT_CLEAR spans=6 samples=%d traversals=%d under=%d hillside=%d lift_pairs=%d failed=%d"),samples,climbs,under,roadSamples,liftPairs,failures);
 return samples>=11360&&climbs==34&&liftPairs==7&&!failures;
}
