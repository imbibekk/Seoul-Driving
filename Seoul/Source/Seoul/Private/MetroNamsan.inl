// Two separate canopies would leave a seam in the middle of this plaza.
// Use the exact perimeter of the existing four-point roof instead.
bool namsanActive=false;
static P thirdFlow(bool outbound){
 return outbound?P(-.1192,.99287):P(.1553,-.98787);
}
static P thirdGate(bool outbound){
 return outbound?P(535.141,1934.23):P(562.90,1934.14);
}
static bool thirdBooth(P p,double radius){
 if((p-P(549.,1934.)).GetAbsMax()>22.)return false;
 for(bool outbound:{false,true}){
  const P local=p-thirdGate(outbound),u=thirdFlow(outbound),w(-u.Y,u.X);
  const double across=local|w;
  const double excess=FMath::Max(0.,FMath::Abs(local|u)-5.16);
  if(excess>radius)continue;
  for(int j=-2;j<=2;j++){
   const double dx=FMath::Max(0.,FMath::Abs(across-3.76*j)-.433);
   if(dx*dx+excess*excess<=radius*radius)return true;
  }
 }
 return false;
}
static bool namsanVicinity(P p){
 return (p.X>493.&&p.X<1052.&&p.Y>1828.&&p.Y<3480.)||
        (p.X>834.&&p.X<1094.&&p.Y>4151.&&p.Y<4599.);
}
bool namsanToll(Tile& t,Builder& b,Block& site,Bytes& file,int ni){
 const P outline[]={P(573.33,1940.76),P(524.57,1934.97),P(525.57,1927.10),P(574.58,1933.27)};
 if(site.poly.Num()!=4||site.ends.Num()!=1||ni!=6)return false;
 for(int i=0;i<4;i++)if((site.poly[i]-outline[i]).Size()>.025)return false;
 for(int i=0;i<ni;i++)if(!site.poly.IsValidIndex(file.i()))return false;
 const FColor saved=b.color;
 const double roof=26.88,baseZ=21.537;
 auto at=[&](double t0,int side){return pos(FMath::Lerp(site.poly[side],site.poly[3-side],t0),roof);};
 for(int k=0;k<4;k++){
  V p=pos(site.poly[k],roof),q=pos(site.poly[(k+1)%4],roof);
  V a(0.,0.,.96),v(0.,0.,1.32);
  b.face(Concrete,p,q,q+a,p+a);b.face(Concrete,q,p,p+a,q+a);
  b.ink(0x253e55);
  b.face(Heritage,p+a,q+a,q+v,p+v);b.face(Heritage,q+a,p+a,p+v,q+v);
  b.color=saved;
 }
 for(int i=0;i<18;i++){
  auto a=at(i/18.,0),c=at(i/18.,1),u=at((i+1.)/18.,0),v=at((i+1.)/18.,1);
  V cap(0.,0.,1.07);
  b.face(Concrete,a,c,v,u,P(0.,0.),P(10.,.55),false,true);
  b.face(Metal,a+cap,u+cap,v+cap,c+cap,P(0.,0.),P(7.,.75),false,true);
 }
 site.poly.Reset();site.ends.Reset();site.top=roof+1.32;site.datum=baseZ-.55;
 for(bool outbound:{false,true}){
  const P u=thirdFlow(outbound),across(-u.Y,u.X),origin=thirdGate(outbound);
  auto spot=[&](double x,double y){return origin+across*x+u*y;};
  auto piece=[&](int material,double x,double y,double h,double wide,double deep,double tall){
   b.beam(material,spot(x,y),across,baseZ+h,wide,deep,tall);
  };
  for(int index=-2;index<=2;index++){
   const double x=index*3.76;
   piece(Concrete,x,0.,-.42,.862,10.3,.74);
   piece(Gold,x,0.,.318,.86,3.25,1.1);
   piece(Glass,x,0.,1.39,.848,3.26,.90);
   piece(Metal,x,0.,2.28,.87,3.56,.23);
   piece(Slate,x,0.,.67,.862,3.3,.19);
   for(double sign:{-1.,1.}){
    piece(Metal,x+sign*.404,0.,1.35,.049,.083,.94);
    piece(Slate,x,sign*1.641,1.31,.84,.073,.094);
    piece(Metal,x,sign*2.39-.63,.24,.35,.43,5.10);
    piece(Concrete,x,sign*2.39-.63,.25,.44,.48,1.17);
    // The reflective black and yellow bands terminate at the island.
    piece(Gold,x,sign*5.04,.18,.86,.21,.54);
    for(int v=0;v<3;v++){
     auto corner=[&](double dx,double height){
      return pos(spot(x-.42+dx+.265*v,sign*5.152),baseZ+height);
     };
     V a=corner(.001,.19),b1=corner(.123,.19),c=corner(.263,.71),d=corner(.141,.71);
     b.face(Slate,a,b1,c,d);b.face(Slate,d,c,b1,a);
    }
    // Side rub strip, bright lid, sensor and small convex mirror support.
    piece(Rubber,x+.386*sign,0.,.132,.084,9.89,.16);
    piece(Gold,x+.38*sign,0.,.295,.066,9.89,.043);
    piece(Slate,x,sign*3.807,.30,.207,.4,.764);
    piece(Light,x,sign*4.012,.761,.14,.038,.073);
    piece(Metal,x,sign*3.041,.29,.082,.082,3.827);
    piece(Concrete,x,sign*3.041,3.81,.39,.105,.39);
    piece(Glass,x,sign*3.098,3.845,.322,.052,.32);
   }
   site.poly.Add(spot(x-.433,-5.16));site.poly.Add(spot(x+.433,-5.16));
   site.poly.Add(spot(x+.433,5.16));site.poly.Add(spot(x-.433,5.16));
   site.ends.Add(site.poly.Num());
  }
  // Green lane lamps, strip lamps and the lower sensor rail are separate
  // from traffic lights controlling the street intersections.
  for(int lane=-2;lane<2;lane++){
   double x=(lane+.5)*3.76;
   double face=(outbound?-5.88:-5.53)-.21;
   piece(Slate,x,face,4.99,1.03,.26,.51);
   piece(Metal,x,face+.16,5.385,.118,.47,.41);
   piece(Metal,x,face+.83,5.61,.133,1.47,.106);
   if(lane==-1){
    piece(Red,x,face,5.49,1.15,.29,.67);
    piece(Concrete,x,face-.085,5.541,1.012,.19,.566);
    sinwolText(b,spot(x,face-.199),across,baseZ+5.62,.75,.395,0x172432,{8,5});
   }
   piece(GreenLight,x+.199,face-.151,5.11,.223,.061,.235);
   piece(Rubber,x-.199,face-.151,5.11,.223,.061,.235);
   piece(Slate,x,face-.223,5.364,.831,.35,.05);
   piece(Metal,x,0.,5.11,.13,7.39,.24);
   for(double along:{-1.34,1.34})piece(Light,x,along,5.04,.3,1.42,.083);
   t.bulbs.Add(pos(spot(x,0.),baseZ+5.02));
  }
 }
 b.color=saved;
 return true;
}

// At the top of the common junction the open trench (801468099) and
// two lanes onto the Dongjak Bridge deck diverge at the same point.
// Compare the actual wheel contact with that deck before the lower road
// can claim it. The descending branch keeps its own surface and walls.
bool isuSupport(P p,double h,double radius,double& z,bool follow)const{
 if(!namsanActive||(p-P(685.,8226.)).GetAbsMax()>23.)return false;
 const P forkOrigin=pt(network.nodes[151949].p),tip=pt(network.nodes[152033].p);
 const P u=(tip-forkOrigin).GetSafeNormal();
 double d=(p-forkOrigin)|u;
 if(d<-.11||d>(tip-forkOrigin).Size()+.12||FMath::Abs(cross(u,p-forkOrigin))+radius>3.225)return false;
 if(follow&&FMath::Abs(u|P(cos(car.heading),sin(car.heading)))<.967)return false;
 for(int i=0;i<4;i++){
  int id=SeoulNamsan::deckIds[i];
  const auto& edge=network.links[id];
  if(i<3&&d>edge.len){d-=edge.len;continue;}
  z=network.zAt(id,FMath::Clamp(d,0.,edge.len))+.137;
  return FMath::Abs(h-z)<(follow?.5:.54);
 }
 return false;
}
// The graph and the visible surface use the same cross sections. Preserve
// the existing underpass (including the collision tests on its median).
void itaewonStreet(Tile& t,Builder& b,P a,P end,int sign,int limit,int mesh,int leg)const{
 using namespace SeoulRoads::ItaewonSplit;
 const FColor saved=b.color;
 const double length=(end-a).Size();
 const int pieces=FMath::Max(1,FMath::CeilToInt(length/1.4));
 auto sample=[&](int j){return section(xy(a+(end-a)*(double(j)/pieces)),sign);};
 auto at=[&](const Ribbon& r,double across,double rise){
  const P q=planar(r.p+r.outer*across);return pos(q,terrain(q)+.134+rise);
 };
 for(int j=0;j<pieces;j++){
  const auto from=sample(j),to=sample(j+1);
  const P p=planar(from.p),q=planar(to.p);
  const double low=from.half,high=to.half;
  if((q-p).Size()<.01)continue;
  t.roads.Add({p,q,(low+high)*.5,terrain(p),terrain(q),false,false,true,low+high>5.72?2:1,limit});
  auto stripe=[&](int material,double lo,double hi,double l2,double h2,double dz){
   b.face(material,at(from,lo,dz),at(to,l2,dz),at(to,h2,dz),at(from,hi,dz),
          P(length*j/pieces*.31,0.),P(length*(j+1)/pieces*.31,FMath::Max(.04,(hi-lo)*.31)),false,true);
  };
  // Roads 20 and 123 diverge from the same side of 16. Draw only the
  // outermost borders while this length of pavement is still shared.
  const bool stem=(mesh==20||mesh==123)&&leg==1;
  stripe(Road,-low,low,-high,high,stem&&mesh==20?.003:0.);
  if(mesh!=123||j*length/pieces>30.)stripe(Paint,-low+.04,-low+.16,-high+.04,-high+.16,.016);
  if(mesh!=20||j*length/pieces>42.)stripe(Gold,low-.19,low-.07,high-.19,high-.07,.018);
  if(low+high>5.72&&j%5<=1)stripe(Paint,-.055,.055,-.055,.055,.02);
  if((mesh==16||mesh==126)&&j%5==1){
   V post=at(from,-low+.043,.011);
   b.beam(Metal,P(post.X,post.Y),(q-p).GetSafeNormal(),post.Z,.064,.064,.42);
   b.beam(Gold,P(post.X,post.Y),(q-p).GetSafeNormal(),post.Z+.33,.073,.073,.052);
  }
 }
 b.color=saved;
}
// The two bores have tiled linings and individual roofs. Itaewon has
// one continuous deck on piers, with a median on both open approaches.
void thirdStrip(Builder& b,Tile& t,const RoadLevels::Strip& r,int k){
 const auto& a=r.samples[k-1];const auto& end=r.samples[k];
 const P p=planar(a.p),q=planar(end.p),u=(q-p).GetSafeNormal(),across(-u.Y,u.X);
 const P n=planar(a.n),m=planar(end.n);
 const double z=a.z+.137,h=end.z+.137,len=end.s-a.s;
 const bool bore=r.covered(),lower=SeoulNamsan::lower(r.way);
 const bool plaza=SeoulNamsan::plaza(r.way),wide=r.edge>8.;
 const FColor saved=b.color;
 // Apply the very same transition to the pavement, curb and wall as
 // cut_geometry applies to the excavation. Keep the through lanes fixed.
 auto lateral=[&](double x,double s){
  if(!wide||FMath::Abs(x)<=4.15)return x;
  switch(r.way){
   case 468186051:case 379943280:s=r.samples.back().s-s;break;
   case 468186048:case 383097721:break;
   default:return x;
  }
  const double duration=r.way==379943280?19.:28.;
  const double outer=4.6+(r.edge-4.6)*FMath::SmoothStep(0.,duration,s);
  // Preserve the actual width of each strip of paint and the curb.
  const double band=FMath::Min(1.,(FMath::Abs(x)-4.15)/(r.edge-4.53));
  return x+(x>0.?1.:-1.)*(outer-r.edge)*band;
 };
 auto A=[&](double x,double y){return pos(p+n*lateral(x,a.s),z+y);};
 auto B=[&](double x,double y){return pos(q+m*lateral(x,end.s),h+y);};
 auto sheet=[&](int material,double x,double y,double next,double dy,bool both=false){
  double span=FMath::Max(.04,FMath::Sqrt(FMath::Square(next-x)+FMath::Square(dy-y)));
  b.face(material,A(x,y),B(x,y),B(next,dy),A(next,dy),P(a.s*.41,0.),P(end.s*.41,span*.4));
  if(both)b.face(material,B(x,y),A(x,y),A(next,dy),B(next,dy),P(end.s*.41,0.),P(a.s*.41,span*.4));
 };
 auto line=[&](int slot,double x,double width,double bottom){
  sheet(slot,x-width*.5,bottom,x+width*.5,bottom);
 };
 auto beam=[&](int slot,double s,double x,double y,double depth,double width,double height){
  b.beam(slot,p+u*s+across*lateral(x,a.s+s),u,z+(h-z)*s/len+y,depth,width,height);
 };
 auto wall=[&](int mat,double x,double y,double tall){sheet(mat,x,y,x,y+tall,true);};
 const double half=r.half,edge=r.edge-.052;
 // Case the bottom of the rectangular pier in yellow, with four
 // diagonally striped faces. No panel can extend into a live lane.
 if(lower&&bore){
  const P centre=(p+q)*.5;
  const double bottom=.5*(z+h);
  b.beam(Concrete,centre,u,bottom+.181,.916,.39,4.69);
  b.beam(Gold,centre,u,bottom+.225,.942,.416,1.502);
  auto stripe=[&](P base,P dir,double size){
   const double pitch=.357,skew=.73;
   for(int i=-2;i<=5;i++){
    double start=i*pitch;
    double x0=FMath::Max(0.,-start/skew);
    double x1=FMath::Min(size,(1.502-start)/skew);
    if(x1<=x0)continue;
    // Clip each corner on the two horizontal seams of the casing.
    const auto vertex=[&](double d,double add){
     return pos(base+dir*d,bottom+.225+FMath::Clamp(start+d*skew+add,0.,1.502));
    };
    double xL=FMath::Max(0.,(-start-.177)/skew);
    double xR=FMath::Min(size,(1.502-start-.177)/skew);
    xR=FMath::Max(0.,xR);
    V v0=vertex(x0,0.),v1=vertex(x1,0.),v2=vertex(xR,.177),v3=vertex(xL,.177);
    b.face(Slate,v0,v1,v2,v3);b.face(Slate,v3,v2,v1,v0);
   }
  };
  for(double side:{-1.,1.}){
   stripe(centre+side*(.211*across-.471*u),side*u,.942);
   stripe(centre+side*(.474*u+.208*across),-side*across,.416);
  }
 }
 // Continuous at every shared vertex, including changes in road width.
 line(Road,0.,2.*r.edge,.0);
 if(!lower&&(bore||!plaza||!wide||FMath::Abs(p.Y-1934.)>15.)){
  if(bore||k%3==1)line(Paint,0.,.127,.015);
 }
 if(lower){
  line(Concrete,0.,.444,.205);
  if(!bore)line(Moss,0.,.264,.212);
 }
 for(double sign:{-1.,1.}){
  if(lower){
   const double x=.22*sign;
   line(Gold,.386*sign,.117,.017);
   if(bore||k%3==1)line(Paint,.5*sign*half,.119,.015);
   wall(Concrete,x,0.,.205);
   if(!bore){
    wall(Moss,x,.38,.185);
    beam(Metal,.04,sign*.123,.188,.101,.079,.378);
    beam(Paint,len*.16,x,.43,.169,.048,.095);
   }
  }
  const double rim=(wide?edge-.22:half-.079)*sign;
  line(Paint,rim,.114,.018);
  if(wide&&FMath::Abs(p.Y-1933.6)<21.){
   line(Gold,sign*half,.122,.017);
   if(FMath::Abs(p.Y-1933.6)<11.)line(Gold,sign*7.52,.112,.017);
   if(FMath::Abs(p.Y-1933.6)>8.)line(Paint,sign*5.64,.087,.016);
  }
  const double curb=(lower?half+.128:wide?edge-.11:half+.14)*sign;
  wall(Concrete,curb,0.,.181);
  line(Concrete,.5*(curb+edge*sign),edge-FMath::Abs(curb),.181);
  if(!bore){
   if(lower){
    for(int j=0;j<4;j++){
     beam((k*4+j)%2==0?Slate:Gold,(j+.5)*len*.25,curb-.012*sign,.026,len*.254,.043,.167);
    }
   }
   double x=sign*(edge-.039);
   double topA=FMath::Max(.182,terrain(p+lateral(x,a.s)*n)-z+.10);
   double topB=FMath::Max(.182,terrain(q+lateral(x,end.s)*m)-h+.10);
   if(FMath::Max(topA,topB)>.23){
    auto lining=[&](double lo,double hi,int mat,double dx){
     double t0=FMath::Min(topA,lo),t1=FMath::Min(topB,lo);
     double s0=FMath::Min(topA,hi),s1=FMath::Min(topB,hi);
     if(t0==s0&&t1==s1)return;
     double on=x-sign*dx;
     P uv(a.s*.37,lo*.37),uv2(end.s*.37,hi*.37);
     b.face(mat,A(on,t0),B(on,t1),B(on,s1),A(on,s0),uv,uv2);
     b.face(mat,B(on,t1),A(on,t0),A(on,s0),B(on,s1),uv2,uv);
    };
    lining(.18,16.2,Concrete,0.);
    for(double j=.5;j<FMath::Max(topA,topB);j+=.93)lining(j,j+.024,Metal,.02);
    beam(Metal,.012,x-sign*.016,.171,.032,.051,topA-.163);
    b.face(Concrete,A(x-sign*.082,topA),B(x-sign*.082,topB),B(x+sign*.193,topB),A(x+sign*.193,topA));
   }
   continue;
  }
  const double x=edge*sign;
  b.ink(lower?0xa3a49e:0xd1d4d5);
  wall(Heritage,x,.18,lower?4.64:2.64);
  b.color=saved;
  if(lower){
   for(double y:{.91,2.18})wall(Gold,x-sign*.025,y,.255);
  }else{
   for(int j=0;j<10;j++)wall(Cement,x-.013*sign,.31+.24*j,.012);
   wall(Metal,x-.05*sign,2.7,.074);
   wall(Slate,x,2.77,1.42);
   sheet(Slate,x,4.15,sign*3.35,5.11,true);
   if(k%6==2)beam(Paint,.73,sign*3.582,.33,.151,.043,.093);
  }
  double rail=(lower?5.94:3.61)*sign;
  const double y=lower?4.57:4.456;
  line(Metal,rail,.244,y+.091);
  if(k%2==0){
   beam(Slate,len*.5,rail,y-.086,1.59,.336,.138);
   beam(Light,len*.5,rail,y-.102,1.43,.244,.046);
  }
 }
 if(!bore){b.color=saved;return;}
 const double ceiling=lower?4.82:5.11;
 double radius=lower?edge:3.36;
 b.ink(lower?0x696c68:0x3e4144);
 sheet(Acrylic,-radius,ceiling,radius,ceiling,true);
 b.color=saved;
 if(k%2==0){
  const P at=(p+q)*.5;
  if(lower){
   for(double sign:{-1.,1.})t.tunnelLamps.Add(pos(at+across*(sign*3.31),(z+h)*.5+4.41));
  }else t.tunnelLamps.Add(pos(at,(z+h)*.5+4.57));
 }
 if(k%3==1)beam(Metal,len*.04,0.,ceiling-.04,.068,radius*2.,.068);
 const bool entry=k==1;
 if(entry||k+1==int(r.samples.size())){
  const P at=entry?p:q,dir=entry?u:-u,cross=entry?n:-m;
  const double level=entry?z:h;
  const double cap=FMath::Max(ceiling+1.12,terrain(at)-level+.25);
  // The face closes the hole only above the actual traffic envelope.
  b.beam(Concrete,at+dir*.13,cross,level+ceiling,2.*r.edge+.21,.51,cap-ceiling);
  b.beam(Metal,at-dir*.158,cross,level+ceiling,2.*r.edge+.23,.121,.102);
  for(double sign:{-1.,1.}){
   b.beam(Concrete,at+cross*(sign*(edge-.02)),cross,level+.163,.238,.57,ceiling-.12);
   if(!lower){
    V x1=pos(at+cross*(edge*sign),level+4.15);
    V x2=pos(at+cross*(edge*sign),level+ceiling+.03);
    V x3=pos(at+cross*(3.345*sign),level+ceiling+.03);
    b.face(Concrete,x1,x2,x3,x3);b.face(Concrete,x3,x2,x1,x1);
   }
  }
  if(lower)b.beam(Concrete,at,cross,level,.428,.706,ceiling+.09);
  if(lower||entry){
   b.ink(0x244761);
   b.beam(Heritage,at-dir*.218,cross,level+ceiling+.163,5.72,.09,.773);
   b.color=saved;
   if(lower)sinwolText(b,at-dir*.283,cross,level+ceiling+.25,4.91,.545,0xf9faf2,{1216,1556,1174,1316,1698,1374,405});
   else sinwolText(b,at-dir*.283,cross,level+ceiling+.25,4.39,.545,0xf9faf2,{267,871,8,1741,1564,292});
  }
 }
 b.color=saved;
}
// Keep UVs on the city mask. Subdivide just the terrace above the lower
// road. At the edge, interpolate on the untouched cell's original diagonal.
void nokCell(Builder& b,P cellOrigin,P uv,V a,V c,V d,V e,int stride=1){
 auto point=[&](int i,int j){
  const double x=.1*i,y=.1*j;
  const P p=cellOrigin+P(i,j);
  const double base=x>y?a.Z*(1.-x)+c.Z*(x-y)+d.Z*y:
                       a.Z*(1.-y)+e.Z*(y-x)+d.Z*x;
  return pos(p,base+spanGround.at(p.X,p.Y)+SeoulNamsan::bank(p.X,p.Y)+(gyoActive?SeoulGyo::lift(p.X,p.Y):0.));
 };
 for(int j=0;j<10;j+=stride){
  V front=point(0,j),rear=point(0,j+stride);
  for(int i=0;i<10;i+=stride){
   V f=point(i+stride,j),r=point(i+stride,j+stride);
   b.face(GroundField,front,f,r,rear,uv+P(i,j)/1024.,uv+P(i+stride,j+stride)/1024.);
   front=f;rear=r;
  }
 }
}

// A shared fork over Mokdongseo-ro. The road index has two different
// longitudinal profiles at the same point on the fan. Evaluate both from
// XY and use one deck across the mouth, including the car and bus wheels.
// The three arms return to their authored heights beyond the overlap.
double mokdongFork(P p,P a,P b,double base)const{
 const P origin(SeoulReturns::mx,SeoulReturns::my);
 const P r=p-origin;
 if(!namsanActive||r.GetAbsMax()>24.)return base;
 const P main=P(-9.35,3.49).GetSafeNormal();
 const P branch=P(-5.82,7.20).GetSafeNormal();
 const P east=P(9.14,-3.99).GetSafeNormal();
 // Require a segment of the actual elevated ways. Leave short connectors
 // and the street on the floor of the interchange entirely independent.
 auto arm=[&](P u){
  return FMath::Abs(cross(a-origin,u))<.07&&FMath::Abs(cross(b-origin,u))<.07&&
         FMath::Min((a-origin)|u,(b-origin)|u)>-.025;
 };
 if(!arm(main)&&!arm(branch)&&!arm(east))return base;
 const double core=r.Size();
 if(core>=29.88)return base;
 const double along=r|main;
 const double ramp=r|branch;
 const double edge=r|(main-branch).GetSafeNormal();
 // One continuous crown across the shared end. The arms regain their
 // own gradients only after the two inside kerbs have separated.
 const double bank=.169*edge+.037;
 const double west=FMath::Clamp(bank,-.091*FMath::Max(0.,ramp),.091*FMath::Max(0.,along));
 const double approach=FMath::Max(0.,r|east)*.079;
 const double legMix=FMath::SmoothStep(-1.4,1.4,along);
 const double z=SeoulReturns::mz+FMath::Lerp(approach,west,legMix);
 return FMath::Lerp(z,base,FMath::SmoothStep(14.9,29.88,core));
}
// Project the two inner kerbs to their first intersection. End only those
// two parapets at the triangular island and retain both outside guardrails.
static const SeoulDeckJoin::Edge* mokdongEdge(int i){
 static constexpr SeoulDeckJoin::Edge ramp={-9,3,205,6,5,9.6,-8110.28,3923.24,-8091.35,3899.77,
   SeoulReturns::rampStart,30.16,0.,0.};
 static constexpr SeoulDeckJoin::Edge west={-9,3,22,14,18,6.4,-8091.35,3899.77,-8247.78,3964.02,
   0.,SeoulReturns::throughEnd,0.,0.};
 return i==22?&west:i==205?&ramp:nullptr;
}
int cornerSeed(P p)const{
 if(!namsanActive||originalPoles)return -1;
 for(const auto& corner:SeoulReturns::poles)
  if(p.X==corner.x&&p.Y==corner.y)return corner.seed;
 return -1;
}
// Two rows of stripes sharing the same crossing. The signal and current
// pin come from OA-23081. Exact band widths are visual estimates.
void gayangZebra(Builder& b,const DistrictTile::Mark& mark){
 const P forward(SeoulReturns::ux,SeoulReturns::uy);
 for(double sign:{-1.,1.}){
  DistrictTile::Mark halfMark=mark;
  halfMark.p+=forward*(sign*(mark.width*.25+.13));
  halfMark.width=mark.width*.5-.26;
  districtPaint(b,halfMark,Paint);
 }
}

// Pedestrian-priority streets. The registry supplies the extent and limit.
// Independent observations guide the surface palette. Neither is permission
// to add traffic lanes, arrows, signs, speed humps or through movements.
const SeoulPriority::Zone* priorityStreet(FIntPoint key,int i)const{
 if(!namsanActive||oldPaint||priorSurvey||originalRoutes)return nullptr;
 const auto& rows=SeoulPriority::entries;
 int index=firstPaintRecord(rows,key,i);
 if(index>=int(UE_ARRAY_COUNT(rows)))return nullptr;
 const auto& e=rows[index];
 return paintReady(key,i,e.tx,e.ty,e.road)?&e:nullptr;
}
static int priorityLimit(const Tile& t,const Segment& seg,double at){
 if(!t.priority.IsEmpty()){
  const auto* range=t.priority.Find(int(&seg-t.roads.GetData()));
  if(range){
   const double s=range->start+at*(seg.b-seg.a).Size();
   if(s>=range->zone->lo&&s<=range->zone->hi)return range->zone->limit;
  }
 }
 return seg.posted;
}
template<class Vertex>
void priorityBand(const SeoulPriority::Zone& z,Builder& b,Vertex&& pt,double distance,double from,double to,double half,bool edge){
 using PavementStyle=SeoulPriority::Pattern;
 const PavementStyle style=z.style;
 FColor restore=b.color;
 const double start=z.start+z.sense*(distance-z.lo);
 const double s=start+z.sense*.5*(from+to);
 auto world=[&](double at){return z.sense*(at-start);};
 // Keep every face on the same sampled terrain and between the original
 // kerbs. Paint, crossings and measured humps remain above the finish.
 auto face=[&](double a,double c,double l0,double r0,double l1,double r1,int mat,uint32 color,double lift){
  if(c-a<.0008)return;
  auto guard=[&](double offset){return FMath::Clamp(offset,-half+.014,half-.014);};
  l0=guard(l0);l1=guard(l1);r0=guard(r0);r1=guard(r1);
  if(FMath::Max(r0-l0,r1-l1)<.0008)return;
  b.ink(color);
  b.face(mat,pt(a,l0,lift),pt(c,l1,lift),pt(c,r1,lift),pt(a,r0,lift),P((a+distance)*.31,l0*.31),P((c+distance)*.31,r1*.31),false,true);
 };
 auto band=[&](double l,double r,uint32 color,double lift=.008){
  face(from,to,l,r,l,r,CivicStone,color,lift);
 };
 auto tab=[&](double station,double length,double centre,double width,uint32 color,double lift){
  const double mid=world(station);
  face(FMath::Max(from,mid-length*.5),FMath::Min(to,mid+length*.5),centre-width*.5,centre+width*.5,centre-width*.5,centre+width*.5,CivicStone,color,lift);
 };
 // A stripe defined across the whole street is clipped to the current
 // surface segment. Splitting it at the two border intercepts avoids
 // stretches at corners and seams between adjacent road files.
 auto diagonal=[&](double station,double rate,double width,double l,double r,uint32 color,double lift){
  auto mid=[&](double u){return (start+z.sense*u-station)*rate;};
  double v0=mid(from),v1=mid(to);
  if(FMath::Max(v0,v1)<l-width*.5||FMath::Min(v0,v1)>r+width*.5)return;
  double knots[6]={from,to};int n=2;
  for(double bound:{l,r})for(double sign:{-.5,.5}){
   double pos=world(station+(bound+sign*width)/rate);
   if(pos>from&&pos<to)knots[n++]=pos;
  }
  for(int j=1;j<n;j++)for(int k=j;k>0&&knots[k]<knots[k-1];k--)Swap(knots[k],knots[k-1]);
  auto at=[&](double u,double side){return FMath::Clamp(mid(u)+side*.5*width,l,r);};
  for(int k=1;k<n;k++){
   double a=knots[k-1],c=knots[k];
   face(a,c,at(a,-1.),at(a,1.),at(c,-1.),at(c,1.),CivicStone,color,lift);
  }
 };
 const bool sinchon=style==PavementStyle::sinchon||style==PavementStyle::sinchonDark;
 const bool school=style==PavementStyle::school||style==PavementStyle::schoolRed||style==PavementStyle::schoolGold;
 const bool plain=style==PavementStyle::plain||style==PavementStyle::teheran||style==PavementStyle::verge;
 const double span=half-.08;
 if(!plain){
  uint32 base=0x888780;
  switch(style){
   case PavementStyle::slate:case PavementStyle::sinchonDark:base=0x716f6b;break;
   case PavementStyle::sinchon:base=z.id==124?0x99978e:0x85827a;break;
   case PavementStyle::grey:base=z.id==104?0x808890:0x898981;break;
   case PavementStyle::chevron:base=0x65676a;break;
   case PavementStyle::blue:base=z.id==58?0x577c91:0x62656a;break;
   case PavementStyle::red:case PavementStyle::rose:base=0x965852;break;
   case PavementStyle::brick:case PavementStyle::market:base=0xaa6753;break;
   case PavementStyle::green:base=z.id==95?0x5d8981:0x537864;break;
   case PavementStyle::ochre:case PavementStyle::diamond:base=0xac7951;break;
   default:break;
  }
  band(-half,half,base,.005);
  if(style==PavementStyle::green||style==PavementStyle::slate||style==PavementStyle::brick||sinchon){
   for(double side:{-1.,1.})band(side*span-.125,side*span+.125,0x787571);
  }
 }
 if(sinchon&&z.id!=124){
  // Two-by-two glazed insets. Their spacing and hues are visual estimates.
  constexpr uint32 insets[]={0xad523a,0xdc9e32,0x518a91,0x34729c,0xb06249};
  for(int k=FMath::FloorToInt(s/2.52)-1;k<=FMath::FloorToInt(s/2.52)+1;k++){
   unsigned seed=(unsigned(k+31)*97u+unsigned(z.id)*157u);
   int col=int((seed+seed/11)%7)-3;
   if(col==0)col=(seed%2)?1:-1;
   double centre=col*FMath::Min(.57,(span-.41)/3.);
   const double anchor=k*2.52+1.12;
   for(double x:{-.097,.097})for(double y:{-.097,.097})
    tab(anchor+x,.183,centre+y,.183,insets[seed%5],.009);
  }
 }
 if(style==PavementStyle::verge)band(-span+.14,-span+.94,0x507969);
 if(style==PavementStyle::market)band(span-.91,span-.15,0x39705a);
 if(style==PavementStyle::teheran){
  // No opposing line on this verified one-way. Worn crosses repeat
  // between the corners and a checker sits at the 96-gil mouth.
  const int firstGlyph=FMath::FloorToInt(s/2.14);
  for(int k=firstGlyph-1;k<=firstGlyph+1;k++)for(double v:{-.71,-.355,0.,.355,.71}){
   double at=2.14*k+1.1;
   if(!edge||FMath::Abs(s-228.2)<11.)continue;
   tab(at,.44,v*span,.087,0xd6a137,.007);
   tab(at,.085,v*span,.45,0xd6a137,.008);
  }
  for(double station:{219.6,236.8})if(FMath::Abs(s-station)<2.)for(int row=-1;row<=1;row++)
   for(int idx=-2;idx<=2;idx++)if((idx+row)%2==0)tab(station+row*.73,.72,idx*1.08,1.07,0xe1b12e,.011);
 }
 if(style==PavementStyle::circle||school||style==PavementStyle::market||style==PavementStyle::mint||style==PavementStyle::rose||style==PavementStyle::brick||style==PavementStyle::slate){
  double period=school?9.:style==PavementStyle::market?6.2:13.75;
  int nearest=FMath::RoundToInt(s/period);
  if(style==PavementStyle::circle&&FMath::Abs(s-154.)<4.){
   for(double r:{2.61,1.55,.84}){
    auto radius=[&](double t){double a=start+z.sense*t-154.;return FMath::Sqrt(FMath::Max(0.,r*r-a*a));};
    double l0=radius(from),l1=radius(to);
    face(from,to,-l0,l0,-l1,l1,CivicStone,r>2.?0x53856f:r>1.?0x9d9b86:0xaf6859,.008+(3.-r)*.001);
   }
  }else if(style==PavementStyle::market)tab(nearest*period,1.04,-.45,(span-.52)*2.,0x53748a,.009);
  else if(style==PavementStyle::mint)tab(nearest*period,4.95,0.,span*2.,0x558879,.008);
  else if(school){
   uint32 paint=style==PavementStyle::schoolRed?0xaa5a4d:0xbb8643;
   tab(nearest*period,4.1,0.,span*1.51,paint,.008);
   tab(nearest*period+2.4,.67,-span*.37,span*.77,paint,.008);
   if(z.id==78)tab(nearest*period-2.81,.54,0.,span*1.95,0x50789d,.008);
  }else tab(nearest*period,style==PavementStyle::brick?3.9:.75,0.,span*2.,style==PavementStyle::slate?0xb99159:0x80766f,.007);
 }
 if(style==PavementStyle::weave||style==PavementStyle::blue||style==PavementStyle::diamond||style==PavementStyle::chevron||style==PavementStyle::ochre||z.id==37||z.id==117){
  double period=style==PavementStyle::weave?12.6:9.4;
  for(int k=FMath::FloorToInt(s/period)-1;k<=FMath::FloorToInt(s/period)+1;k++){
   double at=period*(k+.5);
   if(style==PavementStyle::blue||style==PavementStyle::chevron){
    uint32 tint=z.id==118?0x3b85ae:0xaaaaa6;
    for(double dir:{-1.,1.})diagonal(at,dir*1.12,z.id==118?1.41:.43,dir>0.?0.:-span,dir>0.?span:0.,tint,.009);
   }else{
    uint32 t=style==PavementStyle::diamond?0x9b5245:style==PavementStyle::ochre?0x89766a:z.id==90?0x57876f:z.id==37||z.id==117?0x69686a:0xbc874f;
    diagonal(at,1.,1.03,-span,span,t,.008);
    diagonal(at,-1.,.8,-span,span,z.id==90?0xb28174:z.id==105?0x52806c:t,.009);
   }
  }
 }
 if(edge&&z.id!=128&&z.id!=100&&z.id!=119){
  double d=span-.10;
  if((z.id!=127&&z.id!=40)||FMath::Fmod(s+9.,3.)<2.08)for(double side:{-1.,1.}){
   double offset=d*side;
   face(from,to,offset-.052,offset+.052,offset-.052,offset+.052,Gold,0xffffff,.013);
  }
 }
 b.color=restore;
}
bool reviewPriority(){
 // Force the packaged loader, registered speed query and the dashboard
 // through every selected fragment and both edges of clipped intervals.
 int count=0,zoneProbes=0,issues=0,edges=0,shown=0;
 double total=0.;
 TSet<int> streets;
 const double oldX=car.x,oldY=car.y,oldZ=lastZ,oldHeading=car.heading;
 for(const auto& z:SeoulPriority::entries){
  FIntPoint key(z.tx,z.ty);
  for(auto it=tiles.CreateIterator();it;++it)if(it.Key()!=key){
   it.Value().clear();it.RemoveCurrent();
  }
  if(!build(key))return false;
  const Tile& t=tiles.FindChecked(key);
  const double length=t.paving.FindRef(z.road);
  if(FMath::Abs((z.hi-z.lo)-length)>.016||&z!=priorityStreet(key,z.road)){
   UE_LOG(LogTemp,Error,TEXT("PRIORITY_SPAN id=%d road=%d got=%.3f expected=%.3f"),z.id,z.road,length,z.hi-z.lo);return false;
  }
  total+=length;++count;streets.Add(z.id);
  double nearest=1.e6;
  int signs=0;
  for(const auto& item:t.priority){
   if(item.Value.zone!=&z)continue;
   const auto& seg=t.roads[item.Key];P d=seg.b-seg.a;
   const double len=d.Size();
   double station=item.Value.start;
   auto test=[&](double at,int target){
    if(at<0.||at>len)return;
    ++zoneProbes;
    if(priorityLimit(t,seg,at/len)!=target){++issues;return;}
    if(target==z.prior&&target!=z.limit)++edges;
   };
   test(z.lo-station-.02,z.prior);test(z.hi-station+.02,z.prior);
   double a=FMath::Max(z.lo-station,0.),b=FMath::Min(z.hi-station,len);
   if(b<=a)continue;
   ++signs;
   test(.5*(a+b),z.limit);
   if(b-a>.012){test(a+.005,z.limit);test(b-.005,z.limit);}
   const P eye(z.x,z.y);
   const double at=project(eye,seg.a,d);
   P point=seg.a+at*d;
   const double offset=(point-eye).Size();
   if(offset<nearest&&at*len>=a-.002&&at*len<=b+.002){
    nearest=offset;
    car.x=point.X;car.y=point.Y;car.heading=atan2(d.Y,d.X);
    lastZ=terrain(point)+.137;readLimit();
   }
  }
  if(!signs||nearest>.03||roadLimit!=z.limit){
   UE_LOG(LogTemp,Display,TEXT("PRIORITY_READ id=%d road=%d gap=%.4f shown=%d expected=%d"),z.id,z.road,nearest,roadLimit,z.limit);++issues;
  }else ++shown;
 }
 car.x=oldX;car.y=oldY;lastZ=oldZ;car.heading=oldHeading;
 UE_LOG(LogTemp,Display,TEXT("PRIORITY_CLEAR streets=%d fragments=%d length=%.3f probes=%d edges=%d shown=%d issues=%d"),streets.Num(),count,total,zoneProbes,edges,shown,issues);
 return streets.Num()==SeoulPriority::roads&&shown==count&&count==int(UE_ARRAY_COUNT(SeoulPriority::entries))&&issues==0&&edges>30;
}
// A link at ground level can be close to an expressway in plan view.
// Match the exact street, mesh, limits and end points before using a fit.
const SeoulAccess::Surface* accessSurface(FIntPoint key,int i)const{
 if(!namsanActive||oldPaint||priorSurvey||originalRoutes)return nullptr;
 const auto& rows=SeoulAccess::surfaces;
 int k=firstPaintRecord(rows,key,i);
 if(k>=int(UE_ARRAY_COUNT(rows)))return nullptr;
 const auto& q=rows[k];
 return paintReady(key,i,q.tx,q.ty,q.road)?&q:nullptr;
}
bool reviewAccess(){
 int parts=0,arcs=0,failures=0,parkedCount=0;
 for(const auto& m:SeoulAccess::surfaces){
  FIntPoint key(m.tx,m.ty);
  for(auto it=tiles.CreateIterator();it;++it)if(it.Key()!=key){
   it.Value().clear();it.RemoveCurrent();
  }
  if(!build(key))return false;
  const auto& t=tiles.FindChecked(key);
  double best=100.;
  for(const auto& road:t.roads){
   if(road.bridge||road.foot||road.count!=m.lanes||road.posted!=m.limit||FMath::Abs(road.w*2.-m.width)>.011)continue;
   const P eye(m.cx,m.cy);
   const P d=road.b-road.a;
   double miss=(road.a+project(eye,road.a,d)*d-eye).Size();
   best=FMath::Min(best,miss);
  }
  if(best>.018||accessSurface(key,m.road)!=&m){
   UE_LOG(LogTemp,Display,TEXT("ACCESS_SURFACE tile=%d_%d road=%d miss=%.3f"),m.tx,m.ty,m.road,best);++failures;
  }
  ++parts;
 }
 for(const auto& a:SeoulAccess::arcs){
  if(a.id>=int(network.links.size()))return false;
  const auto& e=network.links[a.id];
  if(a.way!=e.way||e.lanes!=a.lanes||FMath::Abs(e.width-a.width)>.013||(a.cap&&e.speed*3.6>a.cap+.02))++failures;
  if(e.way==255867474ULL||e.way==601312752ULL||e.way==601312755ULL){
   ++parkedCount;
   if(pilotRules.accepts(network,a.id))++failures;
  }
  ++arcs;
 }
 UE_LOG(LogTemp,Display,TEXT("ACCESS_CLEAR meshes=%d arcs=%d protected=%d failed=%d"),parts,arcs,parkedCount,failures);
 return parts==int(UE_ARRAY_COUNT(SeoulAccess::surfaces))&&arcs==int(UE_ARRAY_COUNT(SeoulAccess::arcs))&&parkedCount>0&&failures==0;
}
// West approach to Yangpyeong Bridge. Each outside shoulder meets the
// observed four-lane approach at its own corner. The original roadway
// directions, heights away from the overlap and lower roads are retained.
static bool forkGeometry(int i,int j,int flags,double width,int nodes,P a,P end){
 auto close=[](P p){return (p-P(SeoulReturns::mx,SeoulReturns::my)).Size()<.017;};
 if(i==22)return flags==14&&nodes==18&&FMath::Abs(width-6.4)<.012&&(j!=1||close(a));
 if(i==205)return flags==6&&nodes==5&&FMath::Abs(width-9.6)<.012&&(j!=4||close(end));
 return i==124&&flags==6&&nodes==11&&FMath::Abs(width-13.8)<.012&&(j!=10||close(end));
}
static P fanShift(int arm,double station,double fraction){
 const double right=FMath::Clamp(fraction,0.,1.);
 if(arm==22)return P(SeoulReturns::westDX,SeoulReturns::westDY)*(right*(1.-FMath::SmoothStep(0.,19.95,station)));
 if(arm==205)return P(SeoulReturns::rampDX,SeoulReturns::rampDY)*(right*FMath::SmoothStep(11.65,30.15,station));
 return P(0,0);
}
// The outermost few metres of the triangular shoulder still carry wheels.
// Evaluate the same sheared end profile for the extension only.
static bool forkSupport(P p,const Segment& s,int arm){
 if(!arm)return false;
 const P u=(s.b-s.a).GetSafeNormal(),v(-u.Y,u.X);
 double start=(s.a-P(SeoulReturns::mx,SeoulReturns::my)).Size();
 if(arm==205)start=30.15-start;
 const P r=p-s.a;
 const double offset=r|v;
 if(offset<=s.w||offset>s.w+4.05)return false;
 double along=r|u;
 for(int i=0;i<5;i++)along=(r|u)-(u|fanShift(arm,start+along,1.));
 return along>=-.13&&along<=(s.b-s.a).Size()+.13&&offset<s.w+(v|fanShift(arm,start+along,1.))+.28;
}
static P cushionAxis(){return (P(-.9369,.3495)+P(-.6286,.7777)).GetSafeNormal();}
bool forkCushion(P p,double r,double h)const{
 if(!namsanActive||FMath::Abs(h-SeoulReturns::mz)>1.6)return false;
 const P tip(SeoulReturns::tipX,SeoulReturns::tipY);
 const P v=p-tip;
 if(v.GetAbsMax()>6.)return false;
 const P u=cushionAxis();
 const double a=FMath::Max(0.,FMath::Abs((v|u)-1.10)-1.52);
 const double d=FMath::Max(0.,FMath::Abs(cross(u,v))-.342);
 return a*a+d*d<=r*r;
}
void splitterCap(Builder& b){
 const P nose(SeoulReturns::tipX,SeoulReturns::tipY);
 const P u=cushionAxis(),v(-u.Y,u.X);
 const P centre=nose+u*1.10;
 const P source(SeoulReturns::mx,SeoulReturns::my);
 const double z=mokdongFork(nose,source,source+P(-9.35,3.49),SeoulReturns::mz)+.102;
 const FColor save=b.color;
 b.beam(Slate,centre,u,z-.217,3.19,.84,.26);
 b.beam(Gold,centre,u,z+.041,3.04,.64,.761);
 for(double height:{.14,.38,.62}){
  b.beam(Gold,centre,u,z+height,2.97,.719,.132);
  b.beam(Metal,centre,u,z+height+.125,3.01,.676,.018);
 }
 for(int i=0;i<6;i++)b.beam(Slate,centre+u*(i*.491-1.167),u,z+.79,.022,.63,.019);
 for(double sign:{-1.,1.}){
  P base=centre+sign*1.531*u;
  for(int k=-2;k<=3;k++){
   auto diag=[&](double a,double ht){return pos(base+v*a,z+FMath::Clamp(.325*k+1.06*a+ht,.046,.807));};
   double lo=FMath::Max(-.327,(.046-.325*k-.15)/1.06),hi=FMath::Min(.327,(.807-.325*k)/1.06);
   if(hi-lo<.02)continue;
   V one=diag(lo,0.),two=diag(hi,0.),three=diag(hi,.155),four=diag(lo,.155);
   b.face(Rubber,one,two,three,four);b.face(Rubber,four,three,two,one);
  }
 }
 b.color=save;
}
template<class Vertex>
void forkDetails(Builder& b,int arm,double distance,double from,double to,double half,Vertex&& pt){
 FColor save=b.color;
 auto strip=[&](int mat,double l,double r,double a,double c,double z){
  if(c<=a)return;
  b.face(mat,pt(a,l,z),pt(c,l,z),pt(c,r,z),pt(a,r,z),P(0.,0.),P((c-a)/2.,r-l),false,true);
 };
 auto mark=[&](int mat,double off,double width,double z=.023){strip(mat,off-width*.5,off+width*.5,from,to,z);};
 auto dash=[&](double off){
  double origin=FMath::FloorToDouble((distance+from)/8.)*8.-distance;
  for(int j=0;j<2;j++){
   double a=origin+j*8.+.2;
   strip(Paint,off-.058,off+.058,FMath::Max(from,a),FMath::Min(to,a+3.7),.024);
  }
 };
 auto post=[&](double off,double phase,bool red){
  double p=red?3.52:2.72;
  double x=FMath::CeilToDouble((distance+from-phase)/p)*p+phase-distance;
  if(x<from||x>=to)return;
  V point=pt(x,off,0.);
  P here2(point.X,point.Y);
  if(!red){b.box(Metal,here2,point.Z+.49,.113,.109,.774);return;}
  b.ink(0xb9432d);
  b.box(Rubber,here2,point.Z+.035,.25,.25,.06);
  b.box(Heritage,here2,point.Z+.092,.108,.108,.735);
  for(double h:{.51,.611,.705})b.box(Paint,here2,point.Z+h,.115,.115,.045);
  b.color=save;
 };
 if(arm!=124){
  for(double low:{.65,.98,1.18}){
   V a=pt(from,half,low),c=pt(to,half,low),dz(0.,0.,.071);
   b.face(Metal,a,c,c+dz,a+dz);b.face(Metal,c,a,a+dz,c+dz);
  }
  post(half,.21,false);
 }
 const double mid=distance+.5*(from+to);
 if(arm==22){
  if(from==0.&&distance==0.)splitterCap(b);
  mark(Paint,half-.23,.119);
  // Carry the right-hand lane break off the approach instead of
  // running the white dashes into the flexible divider.
  auto laneAt=[&](double x){return 1.60*(1.-FMath::SmoothStep(0.,18.,distance+x));};
  if(FMath::Fmod(mid,8.)<3.8)b.face(Paint,pt(from,laneAt(from)-.058,.028),pt(to,laneAt(to)-.058,.028),
     pt(to,laneAt(to)+.058,.028),pt(from,laneAt(from)+.058,.028));
  if(mid>SeoulReturns::throughEnd)mark(Gold,-half+.21,.12);
 }else if(arm==124){
  mark(Paint,half-.26,.134);mark(Gold,-half+.29,.143);
  dash(-3.47);dash(3.47);
  mark(Gold,-.195,.113);mark(Gold,.195,.113);
  if(mid>68.2)post(.0,.17,true);
  if(mid>73.45){
   b.ink(0xa55560);mark(CivicStone,1.68,.266,.032);
  }
  if(mid>89.72){
   b.ink(0x984940);mark(CivicStone,.0,1.29,.016);
   mark(Gold,-.645,.098);mark(Gold,.645,.098);
  }
 }else{
  mark(Gold,half-.23,.119);
  dash(half/3.);
  if(mid<SeoulReturns::rampStart)mark(Gold,-half+.18,.12);
  auto medianAt=[&](double x){return -(half/3.)*FMath::SmoothStep(0.,9.,30.15-distance-x);};
  for(double k:{-.166,.166}){
   const double a=medianAt(from)+k,c=medianAt(to)+k;
   b.face(Gold,pt(from,a-.047,.035),pt(to,c-.047,.035),pt(to,c+.047,.035),pt(from,a+.047,.035));
  }
  if(mid>9.2){
   // Mark the merge only between the projected inside edges.
   // Bend the guide stripe into the inside lane on the approach.
   b.ink(0xa55560);
   auto laneAt=[&](double x){return -half*.63+1.52*FMath::SmoothStep(16.,30.15,distance+x);};
   b.face(CivicStone,pt(from,laneAt(from)-.133,.033),pt(to,laneAt(to)-.133,.033),pt(to,laneAt(to)+.133,.033),pt(from,laneAt(from)+.133,.033),P(0,0),P(1,1),false,true);
  }
 }
 b.color=save;
}
// Check each operating direction at 20 cm intervals with the last wheel
// height carried forward. Also probe the surface roads under the deck.
bool reviewFork(){
 double oldX=car.x,oldY=car.y,oldZ=lastZ,oldAngle=car.heading;
 const bool walker=car.walking;
 car.walking=false;
 int top=0,groundCount=0,underCount=0,issues=0,obstacles=0;
 double worst=0.,air=100.;
 auto failPoint=[&](int id,int lane,P p,double want,double h,int reason){
  if(++issues<=19)UE_LOG(LogTemp,Display,TEXT("FORK_HOLD link=%d lane=%d at=%.2f,%.2f z=%.3f wanted=%.3f why=%d"),id,lane,p.X,p.Y,h,want,reason);
 };
 auto track=[&](int id,int lane,bool upper){
  auto& road=network.links[id];
  int slices=FMath::Max(2,FMath::CeilToInt(road.len/.20));
  car.heading=atan2(network.dir(id).y,network.dir(id).x);
  for(int k=0;k<slices;k++){
   const double at=road.len*(k+.5)/slices;
   P p=pt(network.laneAt(id,at,lane));
   car.x=p.X;car.y=p.Y;
   if(!pilotStream(p))return false;
   double want=upper?network.zAt(id,at)+.137:terrain(p)+.137;
   if(k==0){
    // At a blend the road centre and the wheel do not lie at the same
    // station. Start on the physical surface, then require continuity.
    lastZ=want;
    if(upper){
     const P a=pt(network.nodes[road.a].p),b=pt(network.nodes[road.b].p);
     lastZ=mokdongFork(p,a,b,want-.137)+.137;
    }
   }
   bool deck=false;
   const double now=surface(p,deck);
   if(k)worst=FMath::Max(worst,FMath::Abs(now-lastZ));
   bool ok=roadClear(p,1.05,now,deck);
   int problem=0;
   if(deck!=upper)problem=1;
   else if(k&&FMath::Abs(now-lastZ)>.23)problem=2;
   else if(!ok)problem=3;
   if(!upper){
    ++groundCount;
    for(const auto& item:tiles){
     const Tile& t=item.Value;
     if(!t.bridgeBins.Contains(t.bin(p)))continue;
     for(int index:t.bridgeBins.FindChecked(t.bin(p))){
      const auto& viaduct=t.roads[index];
      const P span=viaduct.b-viaduct.a;
      double s=((p-viaduct.a)|span)/FMath::Max(1.e-8,span.SizeSquared());
      if(s<0.||s>1.||(viaduct.a+s*span-p).Size()>viaduct.w)continue;
      double h=deckProfile(terrain(p),viaduct.a,viaduct.b,viaduct.za,viaduct.zb,s,p);
      const double gap=h+.094-1.25-now;
      if(gap<2.12)problem=4;
      air=FMath::Min(air,gap);++underCount;
     }
    }
   }else ++top;
   if(problem)failPoint(id,lane,p,want,now,problem);
   lastZ=now;
  }
  return true;
 };
 for(int link:{275619,275622,275620,276139,276137,276138})for(int lane:{1,2})
  if(!track(link,lane,true))return false;
 for(int link:{275621,276321,276319,276320,276322})if(!track(link,1,true))return false;
 for(int link:{276227,276229,276230,276231,276232,276233,276234,276235,276236,276237})
  if(!track(link,1,false))return false;
 for(int link:{275717,276286,276287,276288,276289,276228,276290,276291,276292,276293})for(int lane:{1,2})
  if(!track(link,lane,false))return false;
 const P tip(SeoulReturns::tipX,SeoulReturns::tipY);
 for(double j:{-.31,.6,1.33,2.51}){
  P p=tip+cushionAxis()*j;
  if(!forkCushion(p,.18,SeoulReturns::mz)||forkCushion(p,.18,terrain(p)+.137))failPoint(0,0,p,SeoulReturns::mz,0.,5);
  ++obstacles;
 }
 car.x=oldX;car.y=oldY;car.heading=oldAngle;car.walking=walker;lastZ=oldZ;
 UE_LOG(LogTemp,Display,TEXT("FORK_CLEAR top=%d ground=%d under=%d clearance=%.3f step=%.3f cushion=%d failed=%d"),top,groundCount,underCount,air,worst,obstacles,issues);
 return !issues&&top>720&&groundCount>900&&underCount>60&&obstacles==4;
}
template<class Vertex>
void parkingPiers(Builder& b,Tile& tile,P u,double distance,double from,double to,Vertex&& pt){
 const P side(-u.Y,u.X);
 const FColor save=b.color;
 for(const auto& support:SeoulReturns::piers){
  const double k=support.station-distance;
  if(k<from||k>=to)continue;
  const V top=pt(k,0.,-1.21);
  const P deckAxis(top.X,top.Y);
  const P foot(support.x,support.y);
  const double base=terrain(foot)+.093,cap=top.Z;
  tile.streetPiers.Add(foot);
  b.ink(0x797a72);b.beam(Heritage,foot,side,base-.26,1.42,1.45,.54);
  b.beam(Concrete,foot,side,base+.28,1.19,1.22,cap-base-.49);
  b.ink(0x9e9d95);b.beam(Heritage,deckAxis,side,cap-.68,5.87,1.51,.55);
  b.beam(Slate,deckAxis,side,cap-.14,5.52,1.32,.18);
  // The actual turn has yellow and black diagonals at each concrete
  // crosshead. Keep them behind the fitted edges of the two lanes.
  auto stripe=[&](P c,P ax,double w,double d,double z,double h,double pitch){
   b.beam(Gold,c,ax,z,w,d,h);
   const P normal(-ax.Y,ax.X);
   for(double sideSign:{-1.,1.})for(int j=-14;j<15;j++){
    double rise=j*pitch;
    double lo=FMath::Max(-w*.5,-rise-.49*pitch),hi=FMath::Min(w*.5,h-rise);
    if(hi-lo<.007)continue;
    auto vertex=[&](double s,double dh){return pos(c+ax*s+normal*(sideSign*(.5*d+.007)),z+FMath::Clamp(rise+s+dh,0.,h));};
    V a=vertex(lo,0.),p=vertex(hi,0.),q=vertex(hi,pitch*.49),r=vertex(lo,pitch*.49);
    b.face(Rubber,a,p,q,r);b.face(Rubber,r,q,p,a);
   }
  };
  stripe(foot,side,1.221,1.235,base+.31,1.842,.463);
  stripe(foot,u,1.226,1.25,base+.31,1.842,.463);
  stripe(deckAxis,side,5.87,1.538,cap-.675,.463,.554);
 }
 b.color=save;
}
bool reviewKerbs(){
 int changed=0,held=0,columnsFound=0;
 for(const auto& m:SeoulReturns::changes){
  FIntPoint k(m.tx,m.ty);
  for(auto it=tiles.CreateIterator();it;++it)if(it.Key()!=k){it.Value().clear();it.RemoveCurrent();}
  if(!build(k))return false;
  const auto& t=tiles.FindChecked(k);
  int shown=0;
  for(const auto& hit:t.cityMarks)if(hit.pin==m.pin){
   if((hit.p-P(m.x,m.y)).Size()>.012||FMath::Abs(hit.length-m.span)>.012)return false;
   ++shown;
  }
  if(shown!=int(m.span>0.))return false;
  if(shown)++changed;else ++held;
  if(k==FIntPoint(-9,3))for(const auto& q:SeoulReturns::piers){
   const P p(q.x,q.y);
   if(!t.streetPiers.Contains(p)||free(p,.5,false))return false;
   ++columnsFound;
  }
 }
 UE_LOG(LogTemp,Display,TEXT("FORK_KERBS pillars=%d resized=%d retired=%d"),columnsFound,changed,held);
 return columnsFound==2&&changed==1&&held==4;
}

// Sample both the restored centerline and the through-lane offsets.
// The current elevation matters at an access road beside a tunnel.
bool reviewSlips(){
 if(!namsanActive)return false;
 const double was=lastZ;const auto heading=car.heading;
 int fail=0,seen=0,actors=0;double worst=0.;
 auto checkSlipLane=[&](int k){
  const auto& link=network.links[k];const auto forward=network.dir(k);
  car.heading=atan2(forward.y,forward.x);
  bool warned=false;
  for(int lane=1;lane<=link.lanes;lane++){
   int steps=FMath::Max(3,FMath::CeilToInt(link.len/.41));
   for(int j=0;j<steps;j++){
    const double at=link.len*(j+.5)/steps;
    const P q=pt(network.laneAt(k,at,lane));
    const double expected=network.zAt(k,at)+.137;
    if(!pilotStream(q))return false;
    lastZ=expected;bool deck=false;
    const double z=surface(q,deck);++seen;
    worst=FMath::Max(worst,FMath::Abs(z-expected));
    if(!within(q)||FMath::Abs(z-expected)>.95||!roadClear(q,1.12,z,deck)){
     ++fail;
     if(!warned){
      auto place=layerAt(q,z,1.12,.86);
      UE_LOG(LogTemp,Display,TEXT("SLIP_HOLD id=%d lane=%d s=%.2f xy=%.3f,%.3f z=%.3f ref=%.3f deck=%d free=%d cut=%d layer=%llu blocked=%d"),
        k,lane,at,q.X,q.Y,z,expected,int(deck),int(free(q,1.12,false)),int(levels.aboveCut({q.X,q.Y},z-.137,1.12)),
        (unsigned long long)(place.road?place.road->way:0),int(!roadClear(q,1.12,z,deck)));
      warned=true;
     }
    }
   }
  }
  return true;
 };
 for(int i=SeoulNodeul::first;i<SeoulSlips::first+SeoulSlips::count;++i){
  if(!checkSlipLane(i))return false;
  ++actors;
 }
 lastZ=was;car.heading=heading;
 UE_LOG(LogTemp,Display,TEXT("SLIP_CLEAR links=%d probes=%d highest_gap=%.3f failed=%d"),actors,seen,worst,fail);
 return !fail&&seen>=3400&&actors==92;
}

// Test every through lane and the diverging left pair under the railway.
// A visually wider surface must also be driveable at each lane centre.
bool reviewOlympic(){
 const double prior=lastZ,heading=car.heading;
 int count=0,blocked=0;
 for(const auto& m:SeoulOlympic::lanes){
  const auto& link=network.links[m.id];
  const auto origin=network.nodes[link.a].p,u=network.dir(m.id);
  car.heading=atan2(u.y,u.x);
  if(link.lanes!=m.count||FMath::Abs(link.width-3.2*m.count)>.008)return false;
  for(int i=0;i<m.count;i++){
   bool seen=false;
   const int n=FMath::CeilToInt(link.len/.73);
   for(int j=0;j<n;j++){
    const double f=(j+.5)/n;
    const double offset=network.centreShift(m.id,f)+3.2*(i+.5)-link.width*.5;
    const P p=pt(origin+u*(f*link.len)+u.right()*offset);
    if(!pilotStream(p))return false;
    ++count;lastZ=terrain(p)+.137;
    bool deck=false;
    const double h=surface(p,deck);
    if(!roadClear(p,1.13,h,deck)||FMath::Abs(h-lastZ)>.38){
     ++blocked;
     if(!seen)UE_LOG(LogTemp,Display,TEXT("OLYMPIC_HOLD id=%d lane=%d xy=%.3f,%.3f"),m.id,i,p.X,p.Y);
     seen=true;
    }
   }
  }
 }
 car.heading=heading;lastZ=prior;
 UE_LOG(LogTemp,Display,TEXT("OLYMPIC_CLEAR probes=%d blocked=%d"),count,blocked);
 return count>=4100&&blocked==0;
}
// Test every through lane, the central islands, and the actual bridge
// surface in the rendered city. The tests never suspend collision rules.
bool thirdReview(){
 if(!namsanActive||!pilotLoad())return false;
 int attempts=0,blocked=0,overhead=0,low=0,piers=0,deckProbes=0;
 auto markBlocked=[&](int id,int lane,double station,P p,double z,int reason){
  if(++blocked<=28)UE_LOG(LogTemp,Display,TEXT("NAMSAN_HOLD link=%d lane=%d s=%.3f xy=%.3f,%.3f z=%.3f reason=%d"),id,lane,station,p.X,p.Y,z,reason);
 };
 auto probeLink=[&](int id){
  auto& link=network.links[id];int steps=FMath::Max(3,FMath::CeilToInt(link.len/.43));
  for(int j=0;j<steps;j++)for(int lane=1;lane<=2;lane++){
   double s=link.len*(j+.5)/steps;
   P p=pt(network.laneAt(id,s,lane));
   const double z=network.zAt(id,s)+.137;
   if(!pilotStream(p)){
    UE_LOG(LogTemp,Error,TEXT("NAMSAN_STREAM at=%.2f,%.2f"),p.X,p.Y);return false;
   }
   const auto layer=layerAt(p,z,1.18,.62);
   ++attempts;
   // The original end planes overlap by 24 cm. A sample in that
   // overlap may be assigned to either of the two adjoining strips.
   bool onExpectedLane=layer.road&&layer.road->way==link.way;
   if(!onExpectedLane&&layer.road&&SeoulNamsan::part(layer.road->way)){
    auto& strip=*layer.road;
    auto sameEnd=[&](const RoadLevels::Station& v,int node){
     return (v.p-network.nodes[node].p).length()<.026&&FMath::Abs(v.z-network.nodes[node].z)<.017;
    };
    onExpectedLane=(s<.24&&sameEnd(strip.samples.back(),link.a))||
            (link.len-s<.24&&sameEnd(strip.samples.front(),link.b));
   }
   if(!onExpectedLane||!layer.inside(1.12)||!within(p)){markBlocked(id,lane,s,p,z,1);continue;}
   if(!roadClear(p,1.12,z,true)){markBlocked(id,lane,s,p,z,2);continue;}
   if(layer.road->covered())overhead++;
   if(SeoulNamsan::lower(link.way)){
    ++low;
    if(roadClear(pt(network.nodes[link.a].p+network.dir(id)*s),.38,z,true))markBlocked(id,lane,s,p,z,3);
   }
  }
  return true;
 };
 for(int i=SeoulNamsan::first;i<SeoulNamsan::first+SeoulNamsan::count;i++)if(!probeLink(i))return false;
 for(int i:SeoulNamsan::revised)if(!probeLink(i))return false;
 for(bool out:{false,true}){
  const P u=thirdFlow(out),w(-u.Y,u.X);
  for(int j=-2;j<=2;j++){
   const P p=thirdGate(out)+w*(3.76*j);
   if(!pilotStream(p)){
    UE_LOG(LogTemp,Error,TEXT("NAMSAN_STREAM at=%.2f,%.2f"),p.X,p.Y);return false;
   }
   if(roadClear(p,.56,21.55,true))markBlocked(-1,j,0.,p,21.55,4);
   ++piers;
  }
 }
 double savedZ=lastZ,savedHeading=car.heading;
 for(int lane:{1,2})for(int id:SeoulNamsan::deckIds){
  auto& link=network.links[id];
  int steps=FMath::CeilToInt(link.len/.28);
  auto dir=network.dir(id);car.heading=atan2(dir.y,dir.x);
  for(int i=0;i<steps;i++){
   const double s=link.len*(i+.5)/steps;
   const P p=pt(network.laneAt(id,s,lane));
   if(!pilotStream(p)){
    UE_LOG(LogTemp,Error,TEXT("NAMSAN_STREAM at=%.2f,%.2f"),p.X,p.Y);return false;
   }
   lastZ=network.zAt(id,s)+.137;bool onDeck=false;
   const double z=surface(p,onDeck);
   if(!onDeck||FMath::Abs(z-lastZ)>.48||!roadClear(p,1.12,z,onDeck))markBlocked(id,lane,s,p,z,onDeck?6:5);
   ++deckProbes;
  }
 }
 lastZ=savedZ;car.heading=savedHeading;
 UE_LOG(LogTemp,Display,TEXT("NAMSAN_CLEAR total=%d covered=%d lower=%d piers=%d deck=%d failed=%d"),attempts,overhead,low,piers,deckProbes,blocked);
 return attempts>16000&&overhead>11500&&low>4200&&piers==10&&deckProbes>1300&&!blocked&&reviewOverpasses()&&reviewFork()&&reviewAccess()&&reviewKerbs()&&reviewSlips()&&reviewOlympic()&&railwayReview()&&checkCourtyards()&&checkMarket()&&reviewPriority();
}
