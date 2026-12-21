// The road surface, the camera and the collision queries all use the
// same metre-space stations. The level above the tunnel remains intact.
bool sinwolActive=false;
// Short messages use the same glyph atlas as the city's existing overhead signs.
// The boards are estimated wayfinding cues, not a live variable-message feed.
static void sinwolText(Builder& b,P at,P across,double bottom,double span,double high,
                       uint32 tint,std::initializer_list<uint16> glyphs){
 Sign line;
 for(uint16 glyph:glyphs)line.ids.Add(glyph);
 words(b,line,at,-across,bottom,span,high,tint);
}
static void sinwolGuide(Builder& b,P at,P u,double z){
 const FColor keep=b.color;
 P across(-u.Y,u.X);
 for(double sign:{-1.,1.}){
  const P anchor=at+across*(1.58*sign);
  b.ink(0x14352d);b.beam(Heritage,anchor,across,z+3.016,2.91,.126,.27);
  P panel=anchor-u*.071-across*(.146*sign);
  if(sign<0.)sinwolText(b,panel,across,z+3.021,1.84,.259,0xffffff,{1113,1213,376,570}); // 여의대로
  else sinwolText(b,panel,across,z+3.021,1.84,.259,0xffffff,{1135,623,1690,376,570}); // 올림픽대로
  P tip=anchor+across*(.994*sign)-u*.074;
  V head=pos(tip,z+3.072),delta(0.,0.,.047);
  for(double side:{-1.,1.}){
   V tail=pos(tip+across*(side*.103),z+3.177);
   b.face(GreenLight,head,tail,tail+delta,head+delta);b.face(GreenLight,tail,head,head+delta,tail+delta);
  }
 }
 b.color=keep;
}
// Follow the cut faces on the seven measured approach strips. Clamp the
// white lining below the local top so it cannot appear above a shallow ramp.
void sinwolRamp(Builder& b,const RoadLevels::Strip& r,int k){
 const auto& a=r.samples[k-1];const auto& h=r.samples[k];
 const P p=planar(a.p),q=planar(h.p),n=planar(a.n),m=planar(h.n);
 const P u=(q-p).GetSafeNormal(),side(-u.Y,u.X);
 const double z=a.z+.137,v=h.z+.137,len=h.s-a.s;
 const FColor keep=b.color;
 const bool sinwolEntry=r.way==931083421ULL;
 auto A=[&](double w,double y){return pos(p+n*w,z+y);};
 auto B=[&](double w,double y){return pos(q+m*w,v+y);};
 auto band=[&](int mat,double x,double width,double dz){
  b.face(mat,A(x,dz),B(x,dz),B(x+width,dz),A(x+width,dz),P(a.s*.36,0),P(h.s*.36,width*.36));
 };
 band(Road,-r.edge,r.edge*2.,0.);
 for(double sign:{-1.,1.}){
  const double dx=(r.edge-.062)*sign;
  const double cap0=FMath::Max(0.,terrain(p+n*dx)-z-.062),cap1=FMath::Max(0.,terrain(q+m*dx)-v-.062);
  const bool cut=FMath::Max(cap0,cap1)>.19;
  band(Paint,(r.half-.11)*sign-.064,.128,.015);
  if(!cut)continue;
  auto face=[&](int mat,double y0,double y1,double lip,double t0=0.,double t1=1.){
   auto point=[&](double t,double y){
    double cap=FMath::Lerp(cap0,cap1,t);
    double w=dx-lip*sign;
    return FMath::Lerp(A(w,0.),B(w,0.),t)+V(0.,0.,FMath::Min(y,cap));
   };
   if(y0>=FMath::Max(FMath::Lerp(cap0,cap1,t0),FMath::Lerp(cap0,cap1,t1)))return;
   V c=point(t0,y0),d=point(t1,y0),e=point(t1,y1),f=point(t0,y1);
   P uv(.71*len*(t1-t0),.71*(y1-y0));
   b.face(mat,c,d,e,f,P(0.,0.),uv);b.face(mat,d,c,f,e,P(0.,0.),uv);
  };
  const double cap=FMath::Max(cap0,cap1);
  face(Concrete,0.,.79,0.);
  if(sinwolEntry&&sign<0.&&a.s<87.){
   // Alternating safety colours on the shallow side of the entry cut.
   b.ink(0xe4ad31);face(Heritage,.21,.47,.017);
   b.ink(0x252627);
   for(int bandIndex=0;bandIndex<4;bandIndex++){
    double along=bandIndex*.25;
    face(Heritage,.21,.47,.026,along,along+.127);
   }
  }
  if(cap>.79){
   b.ink(0xd7dbd9);face(Heritage,.79,cap,.003);
   const bool blue=r.lanes>1;
   if(blue){b.ink(0x4e8aaf);face(Heritage,.79,.953,.011);}
   b.ink(0x6b7577);
   for(int row=0;;row++){
    double y=.79+.163*row;
    if(y>=cap)break;
    face(Heritage,y,y+.012,.022);
    const int columns=FMath::Max(1,FMath::RoundToInt(len/.49));
    for(int column=0;column<columns;column++){
     double t=(column+.5*(row%2))/columns;
     face(Heritage,y+.012,y+.163,.022,t,t+.012/len);
    }
   }
   face(Metal,.79,cap,.027,0.,.038/len);
  }
  b.color=keep;
  band(Metal,(r.half+.168)*sign-.087,.174,.013);
 }
 if(r.lanes>1)band(Paint,-.057,.114,.017);
 if(sinwolEntry&&a.s<45.){
  b.ink(0xcc719a);
  for(double sign:{-1.,1.})band(Heritage,1.625*sign-.154,.308,.018);
 }
 if(sinwolEntry&&a.s<76.&&h.s>=76.){
  // The height board is outside the lane, on the right of the descending pair.
  P post=(p+q)*.5+side*(r.edge-.245);
  double base=(z+v)*.5;
  b.beam(Metal,post+u*.091,u,base,.09,.095,2.15);
  b.ink(0xedba2a);b.beam(Heritage,post,side,base+1.69,.904,.079,1.51);
  const auto vertical=[&](double lat,uint32 color,std::initializer_list<uint16> chars){
   Sign label;
   for(uint16 glyph:chars)label.ids.Add(glyph);
   words(b,label,post-u*.048+side*lat,-side,base+2.036,.262,1.087,color,true);
  };
  vertical(-.177,0x1c2027,{1316,1698,405,570}); // 지하도로
  vertical(.177,0xa32122,{1588,133,322,1216}); // 통과높이
  sinwolText(b,post-u*.049,side,base+1.744,.814,.223,0xa32122,{8,4,5,53}); // 3.0m
 }
 if(sinwolEntry&&a.s<139.&&h.s>=139.){
  const P centre=(p+q)*.5;
  const double level=(z+v)*.5;
  for(double sign:{-1.,1.}){
   P anchor=centre+side*(sign*(r.edge-.185));
   b.beam(Metal,anchor,u,level,.186,.198,4.38);
   b.beam(Metal,anchor,u,level+4.64,.144,.155,1.295);
  }
  b.beam(Slate,centre,side,level+4.18,2.*r.edge,.41,.31);
  b.ink(0x192122);b.beam(Heritage,centre,side,level+4.471,5.78,.405,1.462);
  sinwolText(b,centre-u*.213,side,level+5.231,5.5,.524,0x8beb89,{927,1739,1374,1256,1162});
  sinwolText(b,centre-u*.213,side,level+4.617,5.5,.516,0xf7cd5a,{1588,1714,583,0,1231,413,116,1264});
 }
 b.color=keep;
}
void sinwolBore(Builder& b,Tile& t,const RoadLevels::Strip& r,int k){
 const auto& a=r.samples[k-1];const auto& h=r.samples[k];
 const int last=int(r.samples.size())-1;
 const P p=planar(a.p),q=planar(h.p),u=(q-p).GetSafeNormal(),side(-u.Y,u.X);
 const double z=a.z+.137,v=h.z+.137,len=h.s-a.s,clearance=r.headroom();
 double left=-r.edge,rightA=r.edge,rightB=r.edge;
 // At the fork and merge the two paths share one chamber up to the
 // measured shoulder separation. Suppress internal walls and end caps.
 const bool west=r.way==931083419ULL||r.way==862460947ULL;
 const auto* gaps=west?SeoulSinwol::olympicInGap:SeoulSinwol::olympicOutGap;
 const int split=west?int(UE_ARRAY_COUNT(SeoulSinwol::olympicInGap))-1:
                        int(UE_ARRAY_COUNT(SeoulSinwol::olympicOutGap))-1;
 const int nearIndex=west?last-k:k-1;
 bool junction=nearIndex<split&&!SeoulSinwol::motorway(r.way);
 if(junction&&SeoulSinwol::olympic(r.way))return;
 if(junction){
  rightA=FMath::Max(r.edge,2.405+gaps[nearIndex+(west?1:0)]);
  rightB=FMath::Max(r.edge,2.405+gaps[nearIndex+(west?0:1)]);
 }
 const auto A=[&](double w,double y){return pos(p+planar(a.n)*w,z+y);};
 const auto B=[&](double w,double y){return pos(q+planar(h.n)*w,v+y);};
 FColor original=b.color;
 auto sheet=[&](int m,double x0,double x1,double y0,double w0,double w1,double y1,bool two=false){
  V c=A(x0,y0),d=B(x1,y0),e=B(w1,y1),f=A(w0,y1);
  const double span=FMath::Max(.04,FMath::Sqrt(FMath::Square(w1-x1)+FMath::Square(y1-y0)));
  b.face(m,c,d,e,f,P(a.s*.43,0),P(h.s*.43,span*.43));
  if(two)b.face(m,d,c,f,e,P(h.s*.43,0),P(a.s*.43,span*.43));
 };
 auto band=[&](int m,double atA,double atB,double y,double width){
  sheet(m,atA,atB,y,atA+width,atB+width,y);
 };
 auto item=[&](int mat,double dx,double lat,double y,double longM,double depth,double height){
  b.beam(mat,p+u*dx+side*lat,u,FMath::Lerp(z,v,dx/len)+y,longM,depth,height);
 };
 // The wall-tile band and lane separation follow the July Roadview.
 // Module sizes, reflectors, lighting spacing and finishes are estimates.
 sheet(Road,left,left,0.,rightA,rightB,0.);
 band(Paint,left+.77,left+.77,.016,.127);
 band(Paint,rightA-.897,rightB-.897,.016,.127);
 if(r.lanes>1)band(Paint,-.056,-.056,.017,.112);
 const double remaining=r.samples.back().s;
 if(r.way==862460944ULL){
  if(h.s>remaining-198.){
   b.ink(0xc67198);band(Heritage,1.455,1.455,.018,.34);b.color=original;
  }
  for(double distance:{162.,27.})if(a.s<remaining-distance&&h.s>=remaining-distance)
   sinwolGuide(b,(p+q)*.5,u,(z+v)*.5);
 }else if(r.way==862460946ULL&&h.s<185.){
  b.ink(0xc67198);band(Heritage,-.17,-.17,.018,.34);b.color=original;
 }
 if(junction){
  double w0=gaps[nearIndex+(west?1:0)],w1=gaps[nearIndex+(west?0:1)];
  // Ease the right guide across the diverging floor, then separate the
  // shoulders with a painted taper. A curb across this line would block a turn.
  auto centre=[](double offset){return FMath::Max(1.625+.5*offset,offset);};
  if(!west){
   b.ink(0xc67198);band(Heritage,centre(w0)-.17,centre(w1)-.17,.018,.34);b.color=original;
  }
  if(FMath::Max(w0,w1)>3.25){
   auto inside=[](double w){return FMath::Clamp(w-1.625,1.625,3.25);};
   double x=inside(w0),y=inside(w1);
   band(Paint,x-.063,y-.063,.019,.126);
   if(FMath::Max(w0,w1)>4.875){
    double f0=FMath::Max(x,w0-1.625),f1=FMath::Max(y,w1-1.625);
    band(Paint,f0-.062,f1-.062,.019,.124);
    for(int index=0;index<3;index++){
     double fbase=index*.29+.04;
     auto diagonal=[&](double fraction,double along){
      double t0=fbase+along+fraction*.142;
      V lo=FMath::Lerp(A(x,.021),B(y,.021),t0),hi=FMath::Lerp(A(f0,.021),B(f1,.021),t0);
      return FMath::Lerp(lo,hi,fraction);
     };
     b.face(Paint,diagonal(0.,0.),diagonal(0.,.037),diagonal(1.,.037),diagonal(1.,0.));
    }
   }
  }
 }
 // Flat soffit with a recessed service channel and paired wall luminaires.
 sheet(Cement,rightA,rightB,clearance,left,left,clearance,true);
 if(k%3==1){
  double w=(rightA+rightB)*.5;
  b.beam(Slate,(p+q)*.5+side*((w+left)*.5),side,(z+v)*.5+clearance-.012,w-left,.024,.024);
 }
 for(double sign:{-1.,1.}){
  const double wa=sign>0.?rightA:left,wb=sign>0.?rightB:left;
  const double ca=wa-.549*sign,cb=wb-.549*sign;
  sheet(Concrete,ca,cb,0.,ca,cb,.214,true);
  sheet(Concrete,ca,cb,.214,wa,wb,.214,true);
  auto wall=[&](int material,double from,double to,double lip=0.){
   sheet(material,wa-lip*sign,wb-lip*sign,from,wa-lip*sign,wb-lip*sign,to,true);
  };
  wall(Slate,.2,.63);
  wall(Concrete,.63,clearance+.013);
  const bool towardsRamp=r.way==862460944ULL&&h.s>remaining-200.;
  b.ink((towardsRamp||junction)&&sign>0.?0xbb7d4e:SeoulSinwol::olympic(r.way)?0x183967:0x316482);
  wall(Heritage,.754,.89,.012);
  if(SeoulSinwol::olympic(r.way)){b.ink(0x709fbf);wall(Heritage,.658,.715,.014);}
  wall(Metal,.63,.663,.016);
  for(double y=1.04;y<clearance-.095;y+=.254)wall(Cement,y,y+.009,.005);
  wall(Metal,clearance-.228,clearance-.198,.018);
  double edge=(wa+wb)*.5;
  for(int j=0;j<3;j++){
   double dx=(j+.5)*len/3.,across=FMath::Lerp(wa,wb,dx/len)-sign*.561;
   if((j+k)%2)b.ink(0xddac44);else b.ink(0x212121);
   item(Heritage,dx,across,.06,FMath::Min(.64,len*.27),.052,.13);
  }
  b.color=original;
  // The housing stays outside the signed 3 m vehicle envelope.
  if(k%2==0){
   item(Metal,len*.5,edge-.105*sign,clearance-.28,1.52,.209,.159);
   item(Light,len*.5,edge-.212*sign,clearance-.257,1.33,.065,.124);
  }
  if(k%11==0){
   item(Metal,len*.5,edge-.088*sign,.755,.733,.154,1.25);
   item(Red,len*.5,edge-.177*sign,.833,.548,.057,1.074);
   item(RedLight,len*.5,edge-.224*sign,1.702,.084,.029,.092);
  }
  if(k%7==0)item(Paint,len*.5,edge-.592*sign,.158,.198,.072,.072);
 }
 t.tunnelLamps.Add(pos((p+q)*.5+side*((rightA+rightB+2.*left)*.25),(z+v)*.5+clearance-.19));
 // Only the six ends that meet daylight receive an entrance frame.
 bool begins=r.way==862460944ULL||r.way==931083419ULL||r.way==862460947ULL;
 if((begins&&k==1)||(!begins&&k==last)){
  const P origin=begins?p:q,across=planar(begins?a.n:h.n);
  P out(across.Y,-across.X);if(begins)out=-out;
  const double level=begins?z:v;
  auto lip=[&](double x,double y,double f){return pos(origin+across*x+out*f,level+y);};
  for(int j=0;j<10;j++){
   double x=r.edge*(j*.2-1.),y=r.edge*((j+1)*.2-1.);
   double top0=FMath::Max(clearance+.59,terrain(origin+across*x)-level+.14);
   double top1=FMath::Max(clearance+.59,terrain(origin+across*y)-level+.14);
   V aa=lip(x,clearance,.04),bb=lip(y,clearance,.04),cc=lip(y,top1,.04),dd=lip(x,top0,.04);
   b.face(Concrete,aa,bb,cc,dd);b.face(Concrete,bb,aa,dd,cc);
  }
  b.beam(Slate,origin+out*.115,across,level+clearance+.04,2*r.edge+.19,.302,.39);
  for(double sign:{-1.,1.}){
   P post=origin+across*(sign*(r.edge+.103));
   b.beam(Concrete,post,across,level-.15,.314,.49,clearance+.74);
   b.beam(Metal,post+out*.26,across,level+.01,.242,.09,2.45);
   for(int j=0;j<5;j++)b.beam(Gold,post+out*.31,across,level+.212+.43*j,.25,.02,.15);
  }
  if(begins&&r.way!=862460944ULL){
   const double wide=2.*(r.edge-.219);
   b.ink(0xf7c441);b.beam(Heritage,origin+out*.129,across,level+clearance+.438,wide,.152,.643);
   sinwolText(b,origin+out*.218,across,level+clearance+.528,wide-.15,.467,0x221f1b,
              {927,1739,1374,1256,1162,0,8,4,5,53}); // 소형차전용 3.0m
   b.color=original;
  }
  if(begins)for(int j=0;j<r.lanes;j++){
   const double dx=r.half*(2.*(j+.5)/r.lanes-1.);
   for(double sign:{-1.,1.}){
    V aa=lip(dx,clearance+.081,.289),bb=lip(dx+.15*sign,clearance+.231,.289);
    V up(0.,0.,.067);
    b.face(GreenLight,aa,bb,bb+up,aa+up);b.face(GreenLight,bb,aa,aa+up,bb+up);
   }
  }
 }
 b.color=original;
}

// Check both traffic lanes, including the three pre-existing ramp endings.
// This uses the same streamed cells and clearance queries as the car.
bool sinwolReview(){
 if(!sinwolActive||!pilotLoad())return false;
 int sinwolSamples=0,failed=0,cuts=0,covered=0;TSet<int> logged;
 auto inspectBoreLane=[&](int id){
  const auto& link=network.links[id];
  const int steps=FMath::Max(2,FMath::CeilToInt(link.len/.55));
  for(int j=0;j<steps;j++)for(int lane=0;lane<link.lanes;lane++){
   const double s=link.len*(j+.5)/steps;
   P p=pt(network.laneAt(id,s,lane));
   const double z=network.zAt(id,s)+.137;
   if(!pilotStream(p))return false;
   auto layer=levels.find(xy(p),z-.137,.34,.44,1.12);
   if(!layer.road||!layer.inside(1.12))return false;
   if(layer.road->covered())covered++;else cuts++;
   ++sinwolSamples;
   if(!within(p)||!roadClear(p,1.12,z,false)){
    failed++;
    if(!logged.Contains(id)&&logged.Num()<26){
     UE_LOG(LogTemp,Display,TEXT("SINWOL_HOLD edge=%d lane=%d s=%.3f xy=%.3f,%.3f elevation=%.3f terrain=%.3f"),id,lane,s,p.X,p.Y,z,terrain(p));logged.Add(id);
    }
   }
  }
  return true;
 };
 for(int i=SeoulSinwol::first;i<SeoulSinwol::first+SeoulSinwol::count;i++)if(!inspectBoreLane(i))return false;
 for(const auto& tie:SeoulSinwol::ties)if(!inspectBoreLane(tie.edge))return false;
 UE_LOG(LogTemp,Display,TEXT("SINWOL_CLEAR total=%d covered=%d cut=%d failed=%d"),sinwolSamples,covered,cuts,failed);
 return !failed&&covered>49000&&cuts>2000;
}
