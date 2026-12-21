// The eight sites are independently identified by the source block and
// vertices. The reference branch still consumes exactly the same mesh bytes.
using StreetShelter=SeoulShelter::Site;
int shelterMask=0;
const StreetShelter* localShelter(FIntPoint key,int blockId)const{
 if(!samilActive)return nullptr;
 for(auto& row:SeoulShelter::sites)if(row.x==key.X&&row.y==key.Y&&row.block==blockId)return &row;
 return nullptr;
}
static P shelterVertex(const StreetShelter& shell,int j){
 const auto& sample=SeoulShelter::outline[shell.corner+j];
 return P(sample.x,sample.y);
}
// Extrude a rectangular steel section along an arbitrary span. This also
// allows the slim glazing bars to follow the measured slope and curvature.
static void shelterStrut(Builder& spec,V a,V b2,double width,double depth,V hint,int material=MetalTint){
 const V delta=b2-a;
 if(delta.SizeSquared()<.000004)return;
 const V d=delta.GetSafeNormal();
 V side=(hint-d*(hint|d)).GetSafeNormal();
 if(side.IsNearlyZero())side=(d^V(0.,1.,0.)).GetSafeNormal();
 V out=(d^side)*(.5*depth);side*=.5*width;
 const V section[4]={side+out,-side+out,-side-out,side-out};
 for(int j=0;j<4;j++){
  const int i=(j+1)%4;
  spec.face(material,a+section[j],a+section[i],b2+section[i],b2+section[j],P(0.,0.),P(1.,delta.Size()));
 }
}
// 2-001 to 2-003. Profile at the median is 10 m above the road.
// The 150 m radius roof is tangent to the 5 m radius outer corner.
static P sinnaeSide(){return P(-.97258768,.23253645);}
static P sinnaeAxis(){return P(.23253645,.97258768);}
// The local 50 m DEM represents the hillside beside the motorway.
// Estimate the deck from smoothed longitudinal samples on the divider.
// Carry it across both carriageways, then feather into the untouched DEM.
// This is a local crossfall estimate, not surveyed vertical alignment.
static P sinnaeOrigin(){return P(12025.8238,-4672.3048);}
static bool sinnaeEnclosed(P p){
 const P offset=p-sinnaeOrigin();
 const double lateral=offset|sinnaeSide();
 return FMath::Abs(offset|sinnaeAxis())<=87.&&lateral> -13.&&lateral<18.;
}
double sinnaeGrade(P p,double z)const{
 const P offset=p-sinnaeOrigin();
 const P u=sinnaeAxis(),side=sinnaeSide();
 const double along=offset|u, width=offset|side;
 if(FMath::Abs(along)>=246.||width< -75.||width>58.)return z;
 // Follow the western ramp and the diverging opposite lanes at the north end.
 const double shift=-.166*FMath::Max(0.,-along-75.);
 const double cross=width-shift;
 const double bedFactor=1.-FMath::SmoothStep(100.,246.,FMath::Abs(along));
 const double edgeFactor=1.-FMath::SmoothStep(0.,21.,FMath::Max(-29.-cross,cross-21.));
 if(edgeFactor<=0.)return z;
 const P basePt=sinnaeOrigin()+u*along+side*(-4.+shift*.50);
 const double mean=(sampledTerrain(basePt-u*54.)+2.*sampledTerrain(basePt-u*24.)+3.*sampledTerrain(basePt)
   +2.*sampledTerrain(basePt+u*24.)+sampledTerrain(basePt+u*54.))/9.;
 return FMath::Lerp(z,mean-(width+4.-shift*.5)*.015,bedFactor*edgeFactor);
}
struct ScreenSection {
 P centre;
 double w,bed,edge;
 V at(double x,double dz)const{
  return pos(centre+sinnaeSide()*x,FMath::Lerp(bed,edge,x/w)+dz);
 }
 V piece(int index)const{
  const double radius=150.,small=5.,join=w-small;
  const double a=asin(join/(radius-small)),z=10.-radius;
  if(index<=12){
   const double angle=a*index/12.;
   return at(radius*sin(angle),z+radius*cos(angle));
  }
  const double knee=z+(radius-small)*cos(a);
  if(index<=20){
   const double angle=a+(.5*PI-a)*(index-12)/8.;
   return at(join+small*sin(angle),knee+small*cos(angle));
  }
  return at(w,index==21?.5*(knee+1.):1.);
 }
};
ScreenSection sinnaeStation(int stepNo)const{
 const auto& portalFrame=SeoulShelter::frames[stepNo];
 const P centre(portalFrame.x,portalFrame.y),side=sinnaeSide();
 // The 50 m DEM is the source for the adjacent game road as well.
 return {centre,portalFrame.w,terrain(centre+side*3.)+.137,terrain(centre+side*(portalFrame.w-4.))+.137};
}
// The survey records divider lines separately from the lane axes.
// Mate the measured surface to the adjoining game tiles at both ends.
// The road graph, turn rules and expressway access are unchanged.
void sinnaeSurface(Builder& spec){
 const P across=sinnaeSide(),along=sinnaeAxis();
 const V side3=pos(across,0.);
 using FSection=SeoulShelter::Frame;
 const auto& group=SeoulShelter::frames;
 auto point=[&](const FSection& row,double x,double h=0.){
  P p=P(row.x,row.y)+across*x;
  return pos(p,terrain(p)+.137+h);
 };
 auto span=[&](int i,const FSection& a,const FSection& b2,bool through){
  const double from=3.*(i-1),to=3.*i;
  auto strip=[&](int material,double x0,double x1,double y0,double y1,double dz=0.){
   spec.face(material,point(a,x0,dz),point(b2,y0,dz),point(b2,y1,dz),point(a,x1,dz),
             P(from/4.,x0/4.),P(to/4.,y1/4.),false,true);
  };
  auto white=[&](double x,double y,double w=.15){
   strip(Paint,x-.5*w,x+.5*w,y-.5*w,y+.5*w,.017);
  };
  if(through){
   // Asphalt reaches the base of both posts. The raised kerb separates
   // through traffic from the entry ramp. Bollards are local to this site.
   for(int j=0;j<6;j++)strip(Road,a.w*j/6.,a.w*(j+1)/6.,b2.w*j/6.,b2.w*(j+1)/6.);
   white(a.left,b2.left);white(a.right,b2.right);
   if((i+1)%6<3){white(a.d1,b2.d1);white(a.d2,b2.d2);}
   spec.ink(i%2?0xe6b229:0xe7e6da);
   V l0=point(a,a.divider,.091),l1=point(b2,b2.divider,.091);
   shelterStrut(spec,l0,l1,.36,.19,side3);
   spec.ink(0x413d37);
   shelterStrut(spec,l0+side3*.181,l1+side3*.181,.014,.07,side3);
   if(i%2==1){
    const P post(l0.X,l0.Y);
    spec.ink(0xa83e25);
    spec.beam(MetalTint,post,along,l0.Z+.095,.077,.078,.69);
    for(double h:{.60,.687}){
     spec.ink(0xe4dfd1);
     spec.beam(Acrylic,post,along,l0.Z+h,.081,.082,.044);
    }
   }
  }else{
   strip(Road,a.inside-2.37,a.outer+2.39,b2.inside-2.37,b2.outer+2.39);
  }
  white(a.inside-1.86,b2.inside-1.86);
  white(a.outer+1.86,b2.outer+1.86);
  if(a.outer-a.inside>=3.&&(i+1)%6<3)white((a.inside+a.outer)*.5,(b2.inside+b2.outer)*.5);
 };
 for(int i=1;i<UE_ARRAY_COUNT(SeoulShelter::frames);i++)span(i,group[i-1],group[i],true);
 // The road polylines reach half a metre past either edge of the roof.
 // Fill the survey-to-game seams without relying on a ground texture.
 for(int end:{0,50}){
  const auto& edge=group[end];
  const P shift=along*(end?.613:-.613);
  for(int i=0;i<6;i++){
   V a=point(edge,edge.w*i/6.),b2=point(edge,edge.w*(i+1)/6.);
   const P pa=P(a.X,a.Y)+shift,pb=P(b2.X,b2.Y)+shift;
   spec.face(Road,a,pos(pa,terrain(pa)+.136),pos(pb,terrain(pb)+.136),b2,P(0.,0.),P(.15,1.),false,true);
  }
 }
 FSection prev=group[50];int k=51;
 for(const auto& r:SeoulShelter::forkLane){
  FSection node{};node.x=r.x;node.y=r.y;node.inside=r.inside;node.outer=r.outer;
  span(k++,prev,node,false);
  prev=node;
 }
}
void drawSinnae(Builder& spec){
 sinnaeSurface(spec);
 constexpr int spanCount=UE_ARRAY_COUNT(SeoulShelter::frames);
 static_assert(spanCount==51);
 const P n=sinnaeSide(),u=sinnaeAxis();
 const V travel=pos(u,0.),outward=pos(n,0.);
 ScreenSection prev{};
 for(int i=0;i<spanCount;++i){
  ScreenSection cur=sinnaeStation(i);
  // Main ribs at 3 m pitch with distinct flanges and webs.
  auto rib=[&](V a,V b2){
   const V r=((b2-a)^travel).GetSafeNormal()*.16;
   spec.ink(0x475151);
   shelterStrut(spec,a,b2,.08,.31,travel);
   spec.ink(0x596364);
   for(double s:{-1.,1.})shelterStrut(spec,a+r*s,b2+r*s,.346,.033,travel);
  };
  rib(cur.at(0.,1.),cur.at(0.,10.));
  for(int j=0;j<22;j++){
   const V a=cur.piece(j),b2=cur.piece(j+1);
   rib(a,b2);
   if(!i)continue;
   const V c=prev.piece(j),d=prev.piece(j+1);
   // The multiwall panels transmit sky colour. Separate thin sills
   // keep the original light through the three main traffic lanes.
   spec.ink(j<12?0xc6ddda:0x9cb8b7);
   spec.face(AtriumPane,c,a,b2,d);
   spec.ink(0x677275);
   if(j<=12||j==14||j==16||j==18||j>=20)shelterStrut(spec,a,c,.136,.148,outward);
   if(j==21)shelterStrut(spec,b2,d,.15,.18,outward);
  }
  // Keep the median side open beneath its posts.
  if(i){
   spec.ink(0x60727a);
   V left=cur.at(0.,10.),last=prev.at(0.,10.);
   shelterStrut(spec,left,last,.21,.23,outward);
   for(int side=0;side<2;++side){
    double sign=side==0?1.:-1.;
    V a=prev.at(side?prev.w:0.,1.02),b2=cur.at(side?cur.w:0.,1.02);
    // Bases descend to the verge even on a cross slope.
    const P av(a.X,a.Y),bv(b2.X,b2.Y);
    V loA=pos(av,FMath::Min(a.Z-1.33,terrain(av)-.13));
    V loB=pos(bv,FMath::Min(b2.Z-1.33,terrain(bv)-.13));
    const V s=outward*(.22*sign);
    spec.face(Cement,loA+s,loB+s,b2+s,a+s);
    spec.face(Cement,loB-s,loA-s,a-s,b2-s);
    spec.face(Cement,a+s,b2+s,b2-s,a-s,P(0.,0.),P(1.,1.),false,true);
    if(i==1)spec.face(Cement,loA-s,loA+s,a+s,a-s);
    if(i==spanCount-1)spec.face(Cement,loB+s,loB-s,b2-s,b2+s);
    spec.ink(0x374247);
    shelterStrut(spec,a,b2,.42,.044,outward);
   }
   if(i%3==1)for(int lamp:{3,8}){
    const V fix=.5*(cur.piece(lamp)+prev.piece(lamp))-V(0.,0.,.27);
    spec.ink(0x454f52);
    spec.beam(MetalTint,P(fix.X,fix.Y),u,fix.Z,1.15,.32,.15);
    spec.ink(0xd6dcca);
    spec.beam(Acrylic,P(fix.X,fix.Y),u,fix.Z-.035,.97,.24,.046);
   }
  }
  prev=cur;
 }
}

// Existing transit exit numbers only. The plates, ribs and handrails are
// procedural and do not use any imagery from the street-view provider.
static void exitPlate(Builder& spec,P originPt,P along,P facing,double z,int number,uint32 tint){
 spec.ink(tint);
 spec.beam(Acrylic,originPt,along,z-.44,.74,.06,.88);
 spec.ink(0xffe14d);
 auto stroke=[&](double x1,double z1,double x2,double z2){
  P mount=originPt+facing*.05;
  shelterStrut(spec,pos(mount+along*x1,z+z1),pos(mount+along*x2,z+z2),.045,.068,pos(facing,0.),Acrylic);
 };
 if(number==1){
  stroke(0.,.29,0.,-.28);stroke(-.135,.14,0.,.29);stroke(-.125,-.28,.125,-.28);
 }else{
  for(double h:{-.27,0.,.27})stroke(-.17,h,.17,h);
  stroke(.17,.27,.17,0.);
  if(number==9)stroke(-.17,.27,-.17,0.);
  double low=number==2?-.17:.17;
  stroke(low,0.,low,-.27);
 }
}
void stationEntrance(Builder& spec,const StreetShelter& site){
 P a=shelterVertex(site,0),b2=shelterVertex(site,1),d=shelterVertex(site,3);
 P u=(d-a).GetSafeNormal(),across=(b2-a).GetSafeNormal();
 const double len=(d-a).Size(),width=(b2-a).Size();
 const double z0=terrain((a+b2)*.5)+.135;
 const double z1=terrain((a+b2)*.5+u*len)+.135;
 const int bays=FMath::Max(4,FMath::RoundToInt(len/2.09));
 const int id=site.code;
 const uint32 baseColor=id==0?0x3a665e:0x377568;
 auto at=[&](double s,double t,double h){
  return pos(a+u*(s*len)+across*(t*width),FMath::Lerp(z0,z1,s)+h);
 };
 auto crown=[](double t){return 1.-FMath::Square(2.*t-1.);};
 auto top=[&](double s,double t){
  return at(s,t,(id==0?2.81:3.28)-(id==0?.28:.81)*s+.29*crown(t));
 };
 auto bottom=[&](double s,double t){
  P p=a+u*(s*len)+across*(t*width);
  return pos(p,FMath::Min(terrain(p)-.03,FMath::Lerp(z0,z1,s)-.24));
 };
 auto bar=[&](V p,V q,double thick,uint32 color){
  spec.ink(color);shelterStrut(spec,p,q,thick,thick,pos(u,0.));
 };
 for(int i=0;i<=bays;i++){
  double s=double(i)/bays,prev=double(i-1)/bays;
  for(double t:{0.,1.}){
   V topPt=top(s,t);
   bar(at(s,t,.55),topPt,.107,0x5b7374);
   if(!i)continue;
   V low1=at(prev,t,.62),low2=at(s,t,.62);
   spec.face(Cement,bottom(prev,t),low1,low2,bottom(s,t));
   spec.face(Cement,bottom(s,t),low2,low1,bottom(prev,t));
   spec.ink(0x79aba6);
   spec.face(AtriumPane,low1,top(prev,t),topPt,low2);
   bar(low1,low2,.17,0x465458);
   bar(top(prev,t),topPt,.18,0xbec7c6);
   double inside=t==0?.073:.927;
   bar(at(prev,inside,1.04-.55*prev),at(s,inside,1.04-.55*s),.081,0xb4bfc0);
   bar(at(s,inside,.05),at(s,inside,1.04-.55*s),.056,0x565d5e);
  }
  for(int j=0;j<6;j++){
   double t1=j/6.,t2=(j+1)/6.;
   V p=top(s,t1),q=top(s,t2);
   bar(p,q,i==0?.17:.092,0x7a8989);
   if(!i)continue;
   spec.ink(id?0xafd9df:0x839eac);
   spec.face(AtriumPane,top(prev,t1),p,q,top(prev,t2));
   if(j==2||j==4)bar(top(prev,t1),p,.075,0x889496);
  }
 }
 spec.ink(0x65908e);
 spec.face(AtriumPane,at(1.,0.,.04),at(1.,1.,.04),top(1.,1.),top(1.,0.));
 const int number=id==0?9:id==1?2:1;
 // Every in-game sign is placed at a validated side of the same shelter.
 P wallSign=a+u*1.12-across*.118;
 exitPlate(spec,wallSign,P(-across.Y,across.X),-across,z0+1.77,number,baseColor);
 P start=.5*(a+b2)-u*.15;
 exitPlate(spec,start,P(-u.Y,u.X),-u,z0+2.57,number,baseColor);
}
static P collegeAxis(){return P(.81,-.586).GetSafeNormal();}
static P collegeOrigin(){return P(-4629.,-1135.);}
static P collegePlan(double s,double lateral){
 const P u=collegeAxis();
 return collegeOrigin()+u*s+P(-u.Y,u.X)*lateral;
}
// A004_A polygon for 06-0000019144, corroborated by B3. Keep its
// trapezoid. Fitting it to the old one-lane width cut off both banks.
P campusCrossing(double along,double side)const{
 auto xyAt=[](int k){const auto& a=SeoulShelter::campus[k];return P(a.x,a.y);};
 return FMath::Lerp(FMath::Lerp(xyAt(0),xyAt(1),side),FMath::Lerp(xyAt(3),xyAt(2),side),along);
}
void campusMark(Builder& spec){
 constexpr int bars=15;
 auto at=[&](double s,double j){
  P pt=campusCrossing(s,j/bars);return pos(pt,terrain(pt)+.166);
 };
 for(int j=0;j<bars;j++)for(int k=0;k<3;k++){
  double a=k/3.,b2=(k+1.)/3.;
  spec.face(Paint,at(a,j+.21),at(b2,j+.21),at(b2,j+.79),at(a,j+.79),P(0.,0.),P(1.,1.),false,true);
 }
}
void campusApron(Builder& spec,double high){
 const P axis=collegeAxis();
 auto at=[&](double s,double offset,double rise=.121){
  P p=collegePlan(s,offset);
  return pos(p,terrain(p)+rise);
 };
 // Keep footways on both sides. Join the narrower unchanged campus
 // drive and leave its first right-hand junction open.
 auto sideAt=[](double s,double sign){
  const double apron=1.-FMath::SmoothStep(-3.82,.63,s);
  const double lane=1.-FMath::SmoothStep(.63,17.,s);
  const double end=FMath::SmoothStep(30.,49.28,s);
  double left=-3.92-1.64*lane-1.78*apron;
  double right=3.67+2.9*lane+2.03*apron;
  return FMath::Lerp(sign<0.?left:right,sign<0.?-2.47:1.43,end);
 };
 auto mark=[&](double s,double t,double side0,double side1,double w,int material){
  spec.face(material,at(s,side0-w*.5,.153),at(t,side1-w*.5,.153),
            at(t,side1+w*.5,.153),at(s,side0+w*.5,.153),P(0.,0.),P(1.,1.),false,true);
 };
 const int sections=64;
 for(int j=0;j<sections;j++){
  const double s=-12.35+61.91*j/sections,t=-12.35+61.91*(j+1)/sections;
  for(int k=0;k<4;k++){
   auto nearPt=[&](double d,int e){return FMath::Lerp(sideAt(d,-1.),sideAt(d,1.),e*.25);};
   spec.face(Road,at(s,nearPt(s,k)),at(t,nearPt(t,k)),at(t,nearPt(t,k+1)),at(s,nearPt(s,k+1)),
        P(s*.25,k*.77),P(t*.25,(k+1)*.77),false,true);
  }
  if(s>=.63&&t<39.){
   const double x=1.1-1.57*FMath::SmoothStep(3.,21.,s);
   const double y=1.1-1.57*FMath::SmoothStep(3.,21.,t);
   if(t<18.)for(double sign:{-1.,1.})mark(s,t,x+sign*.123,y+sign*.123,.092,Gold);
   else if(s>24.)mark(s,t,x,y,.122,Gold);
   for(double sign:{-1.,1.}){
    if(sign>0.&&t>19.&&s<26.)continue;
    mark(s,t,sideAt(s,sign)-sign*.166,sideAt(t,sign)-sign*.166,.118,Paint);
   }
  }
 }
 // Alternating flexible bollards at the end of the double line.
 // Their measured position is unavailable, so they are visual only.
 for(double s:{1.15,3.28,5.41}){
  const double x=1.1-1.57*FMath::SmoothStep(3.,21.,s);
  const P p=collegePlan(s,x);
  const double z=terrain(p)+.138;
  spec.ink(0x45352a);spec.beam(MetalTint,p,axis,z,.28,.24,.048);
  spec.ink(0xd34e24);spec.beam(MetalTint,p,axis,z+.04,.134,.122,.655);
  for(double a:{.41,.53}){
   spec.ink(0xf5dfd5);spec.beam(Acrylic,p,axis,z+a,.14,.127,.071);
  }
 }
 // Clad the narrow fascia and return at the right hand pier. The
 // signed outline remains the actual source for the cantilever above.
 for(int k=0;k<16;k++){
  const double v=-8.1+k*1.43;
  spec.ink(k%2?0xd0d1c7:0xd6d6cc);
  const P start=collegePlan(-2.94+.055*(v+8.1),v);
  const P end=collegePlan(-2.94+.055*(v+9.53),v+1.43);
  spec.beam(Acrylic,.5*(start+end),(end-start).GetSafeNormal(),high-.13,1.42,.16,.88);
 }
 spec.ink(0x86887b);
 spec.beam(MetalTint,collegePlan(-2.31,3.34),P(-axis.Y,axis.X)+axis*.055,high+.74,22.93,.259,.06);

 // Side wall and soffit, separate from the vehicular opening.
 auto wall=[&](double bankL,double bankR,double s,double deep,uint32 tint){
  P a=collegePlan(s,bankL),b2=collegePlan(s,bankR);
  P n=(b2-a).GetSafeNormal();
  double bottom=FMath::Min(terrain(a),terrain(b2))-.12;
  spec.ink(tint);
  spec.beam(MetalTint,.5*(a+b2),n,bottom,(b2-a).Size(),deep,high-bottom);
 };
 wall(9.65,15.,1.43,4.89,0xd8d5c9);
 wall(8.7,9.66,1.53,4.8,0x939996);
 for(int row=0;row<4;row++){
  const double z=high-.77-1.15*row;
  spec.ink(0xa6a69c);
  spec.beam(MetalTint,collegePlan(-1.025,12.275),P(-axis.Y,axis.X),z,5.47,.055,.025);
 }
}
void coveredWalk(Builder& spec,const StreetShelter& site){
 const bool gate=site.code==6,station=site.code==3;
 double high=-10000.;
 for(int i=0;i<site.corners;i++)high=FMath::Max(high,terrain(shelterVertex(site,i)));
 const double baseZ=high+(gate?5.8:3.3);
 if(gate)campusApron(spec,baseZ);
 const double depth=gate?.72:station?.18:.24;
 const int finish=gate?MetalTint:station?AtriumPane:MetalTint;
 for(int i=0;i<site.indices;i+=3){
  auto at=[&](int j,double rise){
   const auto& sample=SeoulShelter::outline[SeoulShelter::indices[site.face+i+j]];
   return V(sample.x,sample.y,baseZ+rise);
  };
  spec.ink(gate?0xc8c7b9:station?0x79b2b2:0x76868b);
  V p=at(0,0.),q=at(1,0.),r=at(2,0.);
  if(((q-p)^(r-p)).Z>0.)Swap(q,r);
  spec.face(finish,p,q,r,r,P(0.,0.),P(1.,1.),true);
  if(!station)spec.tri(finish,at(0,depth),at(1,depth),at(2,depth));
 }
 for(int j=0;j<site.corners;j++){
  P p=shelterVertex(site,j),q=shelterVertex(site,(j+1)%site.corners);
  const P u=(q-p).GetSafeNormal();
  spec.ink(gate?0xa8a29b:station?0x5c797a:0x647374);
  spec.beam(MetalTint,.5*(p+q),u,baseZ-.09,(q-p).Size()+.04,.16,.09+depth);
  if(SeoulShelter::outline[site.corner+j].post){
   double low=terrain(p)-.1;
   const double post=gate?.53:.128;
   if(gate)spec.ink(0x646a6b);
   spec.beam(MetalTint,p,u,low,post,post,baseZ-low);
   spec.beam(Cement,p,u,low,post+.14,post+.14,.36);
  }
  if(station&&(q-p).Size()>6.&&!(p.X>880.&&q.X>880.)){
   const int bays=FMath::CeilToInt((q-p).Size()/2.2);
   for(int r=1;r<bays;r++){
    P foot=FMath::Lerp(p,q,double(r)/bays);
    double low=terrain(foot)-.065;
    spec.beam(MetalTint,foot,u,low,.076,.078,baseZ-low);
   }
   spec.ink(0x78ada8);
   spec.face(AtriumPane,pos(p,terrain(p)+.33),pos(q,terrain(q)+.33),pos(q,baseZ),pos(p,baseZ));
  }
 }
 if(station){
  // Gubanpo exits 2 and 3 share one concourse roof. Mark the two
  // street openings identified at its opposite ends.
  for(int entrance=0;entrance<2;entrance++){
   const int j=entrance?9:1;
   const P p=shelterVertex(site,j),q=shelterVertex(site,j+1);
   const P dir=(q-p).GetSafeNormal(),n=P(-dir.Y,dir.X);
   const P mid=entrance?.5*(p+q):shelterVertex(site,2);
   for(double sign:{-1.,1.}){
    const P face=entrance?n*sign:P(-.496,.868)*sign;
    exitPlate(spec,mid+face*.228,P(face.Y,-face.X),face,baseZ-.533,2+entrance,0x63572f);
   }
  }
 }
}

bool replaceShelter(Builder& spec,const Block& sourceBlock,const StreetShelter& cover){
 if(sourceBlock.poly.Num()!=cover.n)return false;
 for(int i=0;i<cover.n;i++){
  const auto& point=SeoulShelter::original[cover.source+i];
  if((sourceBlock.poly[i]-P(point.x,point.y)).Size()>.003)return false;
 }
 const FColor save=spec.color;
 if(cover.code==7)drawSinnae(spec);
 else if(cover.code<=2)stationEntrance(spec,cover);
 else coveredWalk(spec,cover);
 spec.color=save;
 shelterMask|=1<<cover.code;
 return true;
}
// Only the posts, masonry and glazed edges are solid at street level.
// Leave the front of each stair and the gate open for pedestrians.
bool shelterHit(P p,double pad)const{
 const double d=38.+pad;
 if(!((p.X< -4550.&&p.X> -5600.&&p.Y> -1190.&&p.Y<2050.)||
      (p.X>2125.&&p.X<2240.&&p.Y>355.&&p.Y<520.)||
      (p.X>810.&&p.X<933.&&p.Y>8010.&&p.Y<8130.)))return false;
 for(const auto& site:SeoulShelter::sites){
  if(site.code==7||(shelterVertex(site,0)-p).GetAbsMax()>d)continue;
  if(site.code==6){
   const P u=collegeAxis(),v(-u.Y,u.X),q=p-collegeOrigin();
   if(FMath::Abs((q|u)-1.45)<2.45+pad&&(q|v)>8.7-pad&&(q|v)<15.+pad)return true;
  }
  for(int i=0;i<site.corners;i++){
   const P a=shelterVertex(site,i),end=shelterVertex(site,(i+1)%site.corners);
   if(SeoulShelter::outline[site.corner+i].post&&(a-p).SizeSquared()<FMath::Square(pad+(site.code==6?.34:.127)))return true;
   const bool glass=(site.code<=2&&i!=0)||(site.code==3&&(end-a).Size()>6.&&!(a.X>880.&&end.X>880.));
   if(glass){
    const P delta=end-a;
    const double t=FMath::Clamp(((p-a)|delta)/FMath::Max(.001,delta.SizeSquared()),0.,1.);
    if((p-a-t*delta).SizeSquared()<FMath::Square(pad+.069))return true;
   }
  }
 }
 return false;
}
bool nearScreen(P p,double radius,bool divider=true)const{
 if(p.X<11972.||p.X>12097.||p.Y< -4777.||p.Y> -4570.)return false;
 const auto* frames=SeoulShelter::frames;
 const P basePt(frames[0].x,frames[0].y);
 double along=(p-basePt)|sinnaeAxis();
 if(along< -radius||along>150.+radius)return false;
 double station=FMath::Clamp(along/3.,0.,50.);
 int i=FMath::Min(49,int(station));
 const auto& a=frames[i];const auto& b2=frames[i+1];
 double s=station-i;
 double t=(p-FMath::Lerp(P(a.x,a.y),P(b2.x,b2.y),s))|sinnaeSide();
 return (divider&&FMath::Abs(t-FMath::Lerp(a.divider,b2.divider,s))<radius+.18)||FMath::Abs(t)<radius+.236||FMath::Abs(t-FMath::Lerp(a.w,b2.w,s))<radius+.236;
}
bool shelterReview(){
 if(!samilActive)return false;
 if(!seongsuReview())return false;
 if(!pilotStream(P(2894.,951.))||!madeDdp)return false;
 constexpr int nFrames=UE_ARRAY_COUNT(SeoulShelter::frames);
 for(const StreetShelter& site:SeoulShelter::sites){
  const P spot=site.code==7?sinnaeStation(21).centre:shelterVertex(site,0);
  if(!pilotStream(spot))return false;
  if(!(shelterMask&(1<<site.code))){
   UE_LOG(LogTemp,Display,TEXT("SHELTER_UNLOADED %d"),site.code);return false;
  }
 }
 if(!pilotStream(collegeOrigin()))return false;
 int steps=0,wheels=0;
 for(int row=0;row<=4;row++)for(int stepIndex=0;stepIndex<=80;stepIndex++){
  P spot=campusCrossing(.14+.18*row,stepIndex/80.);
  if(!free(spot,.28,false)){UE_LOG(LogTemp,Error,TEXT("CAMPUS_CROSSING_FAIL %.2f %.2f"),spot.X,spot.Y);return false;}
  ++steps;
 }
 for(double side:{-3.2,-.5,3.42})for(int k=0;k<28;k++){
  P spot=collegePlan(-4.+k*.40,side);
  if(!roadClear(spot,.94,terrain(spot)+.137,false)){UE_LOG(LogTemp,Error,TEXT("CAMPUS_EDGE_FAIL %.2f %.2f"),spot.X,spot.Y);return false;}
  ++wheels;
 }
 UE_LOG(LogTemp,Display,TEXT("CAMPUS_APRON walks=%d wheels=%d"),steps,wheels);
 if(!pilotStream(sinnaeOrigin()))return false;
 double minRoof=999.,maxBank=0.;
 int samples=0,clipped=0,laneProbes=0;
 for(int i=0;i<nFrames;i++){
  auto slice=sinnaeStation(i);
  const P side=sinnaeSide();
  const double slope=FMath::Abs(terrain(slice.centre)-terrain(slice.centre+side*slice.w))/slice.w;
  maxBank=FMath::Max(maxBank,slope);
  if(!nearScreen(slice.centre,.1)||!nearScreen(slice.centre+side*slice.w,.1))return false;
  const auto& road=SeoulShelter::frames[i];
  if(!nearScreen(slice.centre+side*road.divider,.1))return false;
  const int lanes=4+(road.outer-road.inside>=3.);
  const double axis[5]={.5*(road.left+road.d1),.5*(road.d1+road.d2),.5*(road.d2+road.right),
                       lanes==4?.5*(road.inside+road.outer):road.inside,road.outer};
  for(int j=0;j<lanes;j++){
   const P at=slice.centre+side*axis[j];
   if(!roadClear(at,1.,terrain(at)+.137,false)){
    UE_LOG(LogTemp,Error,TEXT("SHELTER_CONFLICT station=%d lane=%d"),i,j);return false;
   }
   ++laneProbes;
  }
  for(int j=0;j<=120;j++){
   double lateral=1.18+(slice.w-2.36)*j/120.;
   const P at=slice.centre+side*lateral;
   if(!within(at)||nearScreen(at,.9,false))++clipped;
   double roofZ=0.;
   for(int k=0;k<20;k++){
    V a=slice.piece(k),q=slice.piece(k+1);
    const double left=(P(a.X,a.Y)-slice.centre)|side;
    const double right=(P(q.X,q.Y)-slice.centre)|side;
    if(lateral<left||lateral>right)continue;
    roofZ=FMath::Lerp(a.Z,q.Z,(lateral-left)/(right-left))-.39;
    break;
   }
   const double gap=roofZ-terrain(at)-.137;
   if(!FMath::IsFinite(gap)||gap<4.5)++clipped;
   minRoof=FMath::Min(minRoof,gap);
   samples++;
  }
 }
 UE_LOG(LogTemp,Display,TEXT("SHELTER_SPANS mask=%x frames=%d samples=%d conflicts=%d minimum=%.3f max_crossfall=%.5f lanes=%d"),shelterMask,nFrames,samples,clipped,minRoof,maxBank,laneProbes);
 return laneProbes==213&&maxBank<.016&&shelterMask==255&&clipped==0&&samples==6171;
}

