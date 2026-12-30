// Observed form, Seoulgyo. The beams and railings are a model, not
// dimensions read from imagery. All road clearances use the same frame.
static P underGyo(P p){
 const P d=p-P(-5458.558,5981.549);
 return P(d|P(.49025696,.87157795),d|P(-.87157795,.49025696));
}
static bool gyoShoulder(P p){
 if(p.X< -5511.||p.X> -5471.||p.Y<5906.||p.Y>5956.)return false;
 const P joint=p-P(-5508.22,5909.41);
 const P u=P(33.49,43.39).GetSafeNormal();
 return (joint|u)>=-.05&&FMath::Abs(cross(u,joint))<2.88;
}
// Curve the luminaire over the outside lane. Keep the existing game
// pole position, shadow, occlusion and contact proxy on the same deck.
void gyoLamp(Builder& b,P at,P dir,P in,double z)const{
 const auto saved=b.color;
 b.ink(0xb6b8b2);
 spun(b,MetalTint,at,z,.125,.072,7.87);
 b.ink(0x767876);
 spun(b,MetalTint,at,z,.193,.146,.83);
 b.ink(0xb6aa82);
 spun(b,MetalTint,at,z+7.26,.072,.225,.24);
 auto stem=[&](double t,double side){
  return pos(at+in*(2.37*t)+dir*side,z+7.28+1.49*t-.67*t*t);
 };
 for(double side:{-.10,.10}){
  b.ink(0x858887);
  V point=pos(at+dir*side,z+5.22);
  for(int i=1;i<=10;i++){
   double t=.1*i;
   V next=pos(at+dir*side+in*(1.45*t),z+5.22+.48*t+2.26*t*t);
   railBeam(b,MetalTint,point,next,.026,.029);
   point=next;
  }
 }
 for(int i=0;i<10;++i)railBeam(b,MetalTint,stem(.1*i,0.),stem(.1*(i+1),0.),.085,.08);
 b.beam(Slate,at+in*2.36,in,z+7.96,.82,.36,.16);
 b.beam(Light,at+in*2.36,in,z+7.885,.73,.31,.092);
 // Open circular fan on the mast. Reuse steel and warm metal details.
 const P axis=(in*.85+dir*.527).GetSafeNormal();
 const V ring=pos(at,z+7.99);
 auto radial=[&](double theta,double r){return ring+V(axis.X*cos(theta),axis.Y*cos(theta),sin(theta))*r;};
 b.ink(0x848478);
 for(int i=0;i<20;++i){
  double a=UE_TWO_PI*i/20.;
  railBeam(b,MetalTint,radial(a,.512),radial(a+UE_TWO_PI/20.,.512),.034,.034);
  if(i%4==0){
   b.ink(0xb79959);
   railBeam(b,MetalTint,radial(a,.01),radial(a+.52,.325),.079,.124);
   b.ink(0x848478);
  }
 }
 b.color=saved;
}
// Keep the rail on the outside of the merge. Its longitudinal cut is
// shared by the mesh and the rail audit on the two adjoining road tiles.
static bool gyoOuterRail(FIntPoint key,int mesh,int leg,double u,double& v){
 if(key==FIntPoint(-6,6)){
  if(mesh==64)return false;
  if(mesh==7&&leg==5)v=FMath::Min(v,31.58);
 }
 return v>u+.008;
}
static V gyoEdge(int k,double lateral){
 auto centre=[](int j){const auto& p=SeoulGyo::entry[j];return P(p.x,p.y);};
 const P here=centre(k);
 const P d=k?(here-centre(k-1)).GetSafeNormal():(centre(1)-here).GetSafeNormal();
 const P e=k<8?(centre(k+1)-here).GetSafeNormal():d;
 const P normal=P(-d.Y-e.Y,d.X+e.X)/(1.+(d|e));
 const P at=here+normal*lateral;
 return pos(at,SeoulGyo::entry[k].z+.117);
}
static V gyoWall(int k){
 // Edge of the six lane carriageway at the expansion joint.
 if(k==6)return pos(P(-5440.447,6008.192),-25.633);
 return gyoEdge(k,2.12);
}
static bool gyoOuterHit(P p,double radius,double z){
 if(p.X< -5468.||p.X> -5437.||p.Y<6005.||p.Y>6050.)return false;
 for(int i=0;i<6;++i){
  V a=gyoWall(i),e=gyoWall(i+1);
  P edge(a.X,a.Y),run(e.X-a.X,e.Y-a.Y);
  const double u=project(p,edge,run);
  if(FMath::Abs(z-FMath::Lerp(a.Z,e.Z,u))<1.25&&
     (p-edge-run*u).SizeSquared()<FMath::Square(radius+.137))return true;
 }
 return false;
}
static void gyoGuide(Builder& b){
 const V mast=gyoWall(1);
 const P axis(-.0913029,-.9958232),across(-axis.Y,axis.X),origin(mast.X,mast.Y);
 const double z=mast.Z;
 b.ink(0xb1b2a9);
 spun(b,MetalTint,origin,z+.09,.131,.079,8.08);
 const V joint=pos(origin,z+7.75),far=joint-V(across.X,across.Y,0.)*6.56;
 railBeam(b,MetalTint,joint,far,.121,.11);
 railBeam(b,MetalTint,joint-V(0.,0.,1.5),FMath::Lerp(joint,far,.235),.064,.064);
 auto board=[&](double off,double up,double wide,double tall){
  P anchor=origin-across*off;
  railBeam(b,MetalTint,pos(anchor,z+up),pos(anchor,z+7.84),.067,.054);
  P centre=anchor-axis*.154;
  b.ink(0xd5dabf);b.beam(MetalTint,centre,across,z+up-.038,wide+.074,.107,tall+.076);
  b.ink(0x115946);b.beam(Heritage,centre-axis*.064,across,z+up,wide,.063,tall);
  return centre-axis*.106;
 };
 const P via=board(5.036,7.99,2.28,.71);
 const P loop=board(5.036,5.47,2.907,2.011);
 const P road=board(2.077,5.47,2.863,2.011);
 sinwolText(b,via,across,z+8.08,1.928,.511,0xffffff,{899,1166,144});
 sinwolText(b,loop,across,z+6.66,2.626,.517,0xffffff,{1122,448,1660,570,1564,618});
 sinwolText(b,road,across,z+6.86,2.505,.383,0xffffff,{627,1660,376,144});
 sinwolText(b,road,across,z+6.345,2.11,.389,0xffffff,{1113,1213,405});
 auto point=[&](P p,double x,double y){return pos(p-axis*.075+across*x,z+5.47+y);};
 auto line=[&](P at,double x,double y,double x2,double y2){
  railBeam(b,Paint,point(at,x,y),point(at,x2,y2),.088,.084);
 };
 line(road,-.92,.444,.855,.444);
 for(double a:{-.87,.12}){
  line(road,a,.184,a,.444);
  line(road,.875,.444,.602,.444+(a<0.?-.237:.237));
 }
 line(loop,.332,.108,.332,.69);
 for(int i=0;i<12;++i){
  const double a=PI*i/12.,t=PI*(i+1)/12.;
  line(loop,.332*cos(a),.69+.332*sin(a),.332*cos(t),.69+.332*sin(t));
 }
 line(loop,-.332,.69,-.332,.312);
 for(double s:{-.171,.171})line(loop,-.332,.312,-.332+s,.504);
}
void gyoEntrySlab(Builder& b,FIntPoint key,int mesh,int leg,int k,double phase,const PaintPlan& design){
 const FColor saved=b.color;
 const V up(0,0,1.);
 const V a=gyoEdge(k,-1.6),c=gyoEdge(k+1,-1.6),d=gyoEdge(k+1,1.6),e=gyoEdge(k,1.6);
 const double length=(gyoEdge(k+1,0.)-gyoEdge(k,0.)).Size2D();
 applyLane(b,a,c,d,e,phase,phase+length,-1.6,1.6,P(0.,0.),design,3.2,1,true,false,true);
 if(barrierReview)recordSlab(key,mesh,leg,true,0.,length,a,c,d,e);
 auto panel=[&](int material,V x,V y,V v,V w){
  const P uv((y-x).Size()*.337,(w-x).Size()*.337);
  if(material==Road){b.face(material,x,y,v,w,P(0.,0.),uv,false,true);return;}
  b.face(material,x,y,v,w,P(0.,0.),uv);
  b.face(material,w,v,y,x,P(0.,0.),uv);
 };
 auto mark=[&](int material,V from,V to,double width){
  V n=V(from.Y-to.Y,to.X-from.X,0.).GetSafeNormal()*(width*.5);
  from.Z+=.018;to.Z+=.018;
  b.face(material,from-n,to-n,to+n,from+n);
 };
 // Close the underside across all the joints, including the tile cut.
 panel(Concrete,a-up*.83,c-up*.83,d-up*.83,e-up*.83);
 if(k<5){
  V left=gyoWall(k),right=gyoWall(k+1);
  panel(Cement,e,d,right,left);
  panel(Concrete,e-up*.83,d-up*.83,right-up*.83,left-up*.83);
  mark(Gold,gyoEdge(k,1.507),gyoEdge(k+1,1.507),.138);
  mark(Paint,gyoEdge(k,-1.49),gyoEdge(k+1,-1.49),.115);
  const int drains=FMath::Max(1,FMath::RoundToInt(length/1.472));
  for(int h=0;h<drains;h++){
   const V f=gyoEdge(k,1.777),g=gyoEdge(k+1,1.777);
   auto tip=[&](double at){return FMath::Lerp(f,g,(h+at)/drains)+up*.012;};
   railBeam(b,Slate,tip(.087),tip(.893),.246,.018);
   b.ink(0x727472);
   for(int slot=0;slot<12;++slot){
    double t=.114+.067*slot;
    railBeam(b,MetalTint,tip(t)+up*.012,tip(t+.018)+up*.012,.236,.012);
   }
  }
  // The pavement inside the fork meets the measured alignment of
  // the existing elevated main road. The hatching is a visual estimate.
  auto joint=[&](int index){
   constexpr double stations[]={16.91,21.89,24.08,27.31,32.802,43.735};
   const P start(-5491.32,6038.39),v=P(33.42,-30.77).GetSafeNormal();
   double s=stations[index];
   return pos(start+v*s+P(-v.Y,v.X)*6.36,-30.685+.117+4.185*s/P(33.42,-30.77).Size());
  };
  const V p=joint(k),q=joint(k+1);
  // Keep each hatched strip planar across the skew. The two
  // centrelines overlap beyond the point of the chevron. Finish the
  // triangular strip there instead of folding its surface inside out.
  if(k<4){
   for(int span=0;span<16;++span){
    const double f=span/16.,g=(span+1)/16.;
    const V isleFrom=FMath::Lerp(p,q,f),isleTo=FMath::Lerp(p,q,g);
    const V jointFrom=FMath::Lerp(a,c,f),jointTo=FMath::Lerp(a,c,g);
    b.face(Road,isleFrom,isleTo,jointTo,jointFrom,P(f*length/3.,0.),P(g*length/3.,(isleFrom-jointFrom).Size()/3.),false,true);
   }
  }else{
   const V jointTip=FMath::Lerp(a,c,.674);
   b.face(Road,p,jointTip,a,a,P(0.,0.),P(2.5,.63),true,true);
  }
  panel(Concrete,p-up*.83,q-up*.83,c-up*.83,a-up*.83);
  if(!k)panel(Concrete,p,a,a-up*3.1,p-up*3.1);
  if(k<4){
   const int bands=FMath::Max(1,FMath::RoundToInt(length/2.55));
   for(int band=0;band<bands;band++){
    double f=(band+.12)/bands,g=(band+.87)/bands;
    V tip=FMath::Lerp(a,c,f)+up*.021,inside=FMath::Lerp(a,c,g)+up*.021;
    mark(Paint,tip,FMath::Lerp(inside,FMath::Lerp(p,q,g)+up*.021,FMath::Min(.858,3.1/(inside-FMath::Lerp(p,q,g)).Size())),.145);
   }
  }
  if(k==1){
   // Seoul 06-0000038994, fitted to the traversable lane width at
   // the original district pin. The adjacent stop bar is independently sourced.
   for(int index=-3;index<=3;index++){
    const V opening=gyoEdge(1,.401*index),exitPoint=gyoEdge(2,.401*index);
    mark(Paint,FMath::Lerp(opening,exitPoint,.064),FMath::Lerp(opening,exitPoint,.923),.245);
   }
   gyoGuide(b);
  }
 }
 if(k==5){
  const V p=gyoWall(5),q=gyoWall(6),edge=pos(P(-5442.12,6005.46),-25.637);
  panel(Road,e,d,q,p);
  panel(Road,d,gyoEdge(7,1.60),edge,q);
  mark(Gold,p-up*.002+V(-.405,-.591,0.),q-up*.002+V(-.405,-.591,0.),.135);
 }
 if(k<6){
  const V p=gyoWall(k),q=gyoWall(k+1);
  const double deep=k<3?5.35:.84;
  panel(Concrete,p-up*deep,q-up*deep,q+up*.66,p+up*.66);
  b.ink(0xc1bcad);
  railBeam(b,Heritage,p+up*.343,q+up*.343,.264,.71);
  railBeam(b,Concrete,p+up*.69,q+up*.69,.309,.074);
  b.ink(0xa1a59f);
  const int count=FMath::Max(1,FMath::RoundToInt((q-p).Size()/1.809));
  for(int post=0;post<count;post++){
   V at=FMath::Lerp(p,q,post/double(count));
   railBeam(b,MetalTint,at+up*.71,at+up*1.146,.074,.074);
   if(!(post%2))railBeam(b,Paint,at+up*.53,at+up*.625,.297,.108);
  }
  for(double z:{.89,1.14})railBeam(b,MetalTint,p+up*z,q+up*z,.072,.057);
 }
 b.color=saved;
}
static bool gyoBarrier(P p,double radius,double z){
 if(gyoOuterHit(p,radius,z))return true;
 if(z> -28.||z< -35.||(p-P(-5458.558,5981.549)).GetAbsMax()>52.)return false;
 const auto q=underGyo(p);
 const double side=FMath::Abs(q.Y);
 // Leave the lateral vehicle envelope clear on the outside lanes.
 return (q.X>=-30.-radius&&q.X<=36.+radius&&FMath::Abs(side-8.87)<radius+.11)||
        (q.X>=-9.1-radius&&q.X<=32.+radius&&FMath::Abs(side-9.78)<radius+.55);
}
void gyoStructure(Builder& b,TArray<FTransform>& herbs){
 const auto saved=b.color;
 const P mid(-5458.558,5981.549),u(.49025696,.87157795),n(-.87157795,.49025696);
 auto base=[&](double s,double x){return mid+u*s+n*x;};
 auto top=[](double s){return -27.32+.016*(s+6.);};
 auto soffit=[&](double s,double x,double dz=0.){return pos(base(s+x*.145,x),top(s)+dz);};
 auto line=[&](double s0,double s1,double x,double h,double thick,double wide){
  railBeam(b,MetalTint,soffit(s0,x,h),soffit(s1,x,h),thick,wide);
 };
 // The bottom of the deck is continuous across the tile boundary.
 // Webs, flanges, end plates and the fascia use the overpass skew.
 for(int j=0;j<27;++j){
  double a=-6.38+j*1.346,bottom=a+1.347;
  b.ink(j%2?0x525454:0x55585a);
  const V p=soffit(a,-10.),q=soffit(a,10.),r=soffit(bottom,10.),s=soffit(bottom,-10.);
  b.face(Heritage,p,q,r,s,P(0.,0.),P(5.,.5));
  b.face(Heritage,s,r,q,p,P(0.,0.),P(5.,.5));
  b.ink(0x464849);
  railBeam(b,MetalTint,p,q,.092,.334);
  b.ink(0x565a59);
  railBeam(b,MetalTint,p-V(0,0,.169),q-V(0,0,.169),.217,.043);
 }
 for(double offset:{-8.8,-5.9,-2.9,0.,2.9,5.9,8.8}){
  b.ink(0x585c5b);line(-6.25,29.73,offset,-.165,.194,.102);
 }
 // Cast concrete openings on the river side. Backing the arch with
 // a full wall would close the sightlines through to the grass.
 // Grassed bank at the northern portal. Real foliage sits on the
 // outside of the guard rail and grows over the retaining structure.
 // Use the local ground and cap at each end to fit the actual slope.
 auto bank=[&](double s,double f){
  const double shift=2.*FMath::SmoothStep(56.,90.,-s);
  const double low=terrain(base(s,7.4))-.39;
  const double high=terrain(base(s,10.86+shift))+.085;
  const double x=9.002+shift+(f>.90?(f-.9)*19.11:f*.174);
  return pos(base(s,x),FMath::Lerp(low,high,f));
 };
 int sequence=0;
 for(int j=0;j<74;++j){
  const double s=-80.+j;
  for(int span=0;span<2;span++){
   const double f0=span?.90:0.,f1=span?1.:.90;
   V a=bank(s,f0),c=bank(s+1.,f0),d=bank(s+1.,f1),e=bank(s,f1);
   b.face(Park,a,c,d,e,P(s*.26,f0*1.45),P((s+1.)*.26,f1*1.45));
   b.face(Park,c,a,e,d,P((s+1.)*.26,f0*1.45),P(s*.26,f1*1.45));
  }
  const int steps=FMath::CeilToInt((bank(s,1.)-bank(s,.0)).Z*1.7);
  for(int i=1;i<steps;++i){
   const uint32 seed=uint32(++sequence)*2654435761u;
   const double t=(i+.18*(int(seed%5)-2))/double(steps);
   const V root=bank(s+.08+.105*((seed>>13)%9),t);
   const P v=-(n*.93+u*(.003*double(int(seed%127)-63)));
   const auto turn=FQuat::FindBetweenNormals(V::UpVector,V(v.X,v.Y,.45).GetSafeNormal())*FQuat(V::UpVector,seed%360*PI/180.);
   const double scale=.52+.0026*((seed>>8)%128);
   herbs.Emplace(turn,root*100.,V(scale,scale,scale*.47));
  }
 }
 const double apron=-34.1;
 auto wall=[&](double s,double x,double width,double depth,double start,double end){
  if(end>start)b.beam(Heritage,base(s,x),u,start,width,depth,end-start);
 };
 b.ink(0xa9a79c);
 wall(11.4,9.84,36.6,1.07,apron,-26.27);
 for(int i=0;i<6;++i){
  const double s=-7.83+i*7.31;
  b.ink(0xa4a497);
  wall(s,-9.86,1.57,1.08,apron,-26.09);
  if(i==5)break;
  auto arch=[&](double theta,double x){
   return pos(base(s+3.655-2.936*std::cos(theta),x),-31.2+3.27*std::sin(theta));
  };
  for(int k=0;k<14;++k){
   double a=k*PI/14.,c=(k+1)*PI/14.;
   V l=arch(a,-9.30),r=arch(c,-9.30),e=arch(a,-10.41),f=arch(c,-10.41);
   auto high=[](V p){p.Z=-26.24;return p;};
   auto panel=[&](V v,V w,V j,V h){
    b.face(Heritage,v,w,j,h);b.face(Heritage,h,j,w,v);
   };
   b.ink(0xb3b2a7);panel(l,r,high(r),high(l));panel(e,f,high(f),high(e));
   b.ink(0x89897d);panel(l,e,f,r);
   b.ink(0xbbb9af);railBeam(b,Heritage,l,r,.074,.124);
  }
 }
 for(int j=0;j<23;++j){
  double d=-6.3+j*1.56;
  b.ink(0x777871);wall(d,9.288,.032,.03,apron,-27.14);
  if(!(j%2)){
   b.ink(0x464747);wall(d,9.117,.061,.274,-28.74,-27.39);
  }
 }
 for(int i=0;i<4;++i){
  b.ink(i?0x686968:0x36393a);
  line(-6.3,28.27,9.07-i*.1,-.76,.085,.074);
 }
 // Portal lintel, mounting shoes and a bilingual bridge name in the
 // existing Hangul atlas. No speed or clearance value is inferred.
 const P v=(n+u*.145).GetSafeNormal(),outward(-v.Y,v.X);
 const P brow=base(-6.63,0.);
 b.ink(0x9c9c91);b.beam(Heritage,brow,v,-27.49,21.48,.48,1.46);
 b.ink(0x797b74);b.beam(MetalTint,brow,v,-27.49,21.67,.64,.112);
 b.ink(0xc6c8bc);b.beam(Heritage,brow,v,-26.20,21.62,.68,.207);
 for(double offset:{-9.83,9.83}){
  const P at=brow+v*offset;
  b.ink(0xb8b7ae);b.beam(Heritage,at,v,apron,1.65,1.46,7.91);
  b.ink(0x777971);b.beam(Heritage,at,v,-27.83,1.82,1.53,.22);
 }
 const P sign=brow+outward*.526;
 b.ink(0xcccac3);b.beam(MetalTint,sign,v,-27.115,3.52,.138,1.687);
 b.ink(0x104487);b.beam(Heritage,sign+outward*.075,v,-27.074,3.445,.058,1.605);
 const P type=sign+outward*.113;
 sinwolText(b,type,v,-26.322,2.69,.682,0xffffff,{899,1166,144});
 sinwolText(b,type,v,-26.964,3.28,.374,0xffffff,{33,45,55,61,52,47,65,55,16,58,4});
 // Steel safety rails continue past both mouths. Keep the beam on
 // the lower profile regardless of the elevation of the upper road.
 for(double side:{-1.,1.}){
  const double x=side*8.87;
  for(int i=0;i<=22;++i){
   double s=-30.+i*3.;
   P a=base(s,x);
   double z=terrain(base(s,side*7.3));
   b.ink(0x747977);b.beam(MetalTint,a,u,z-.37,.153,.132,1.34);
   b.ink(0xd9d1ae);b.beam(MetalTint,a-n*side*.087,u,z+.75,.104,.045,.113);
   if(!i)continue;
   double prev=terrain(base(s-3.,side*7.3));
   for(double h:{.59,.77}){
    b.ink(h>.7?0xb2b7b3:0x8d9291);
    railBeam(b,MetalTint,pos(base(s-3.,x),prev+h),pos(a,z+h),.153,.153);
   }
  }
 }
 for(int i=0;i<=13;++i){
  P at=base(-30.8+i*3.12,4.8);double z=terrain(at)+.129;
  b.ink(0x3b3938);spun(b,MetalTint,at,z,.142,.125,.051);
  b.ink(0xdc6134);spun(b,MetalTint,at,z+.051,.054,.044,.694);
  b.ink(0xf6f0da);for(int k=0;k<2;++k)spun(b,MetalTint,at,z+.48+k*.114,.055,.055,.065);
 }
 b.color=saved;
}
