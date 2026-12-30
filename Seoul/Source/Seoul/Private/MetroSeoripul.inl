// Three through lanes each way below Seoripul Park. The separated
// shared path is on the south side, to the right of eastbound traffic.
bool seoripulActive=false;
static bool nearSeori(P p){
 return p.X>=1673.&&p.X<=2436.&&p.Y>=9240.&&p.Y<=9542.;
}
RoadLevels::Hit seoriLayer(P p,double h)const{
 if(!seoripulActive||!nearSeori(p))return {};
 auto result=layerAt(p,h,3.08,1.02);
 if(!result.road||!SeoulSeoripul::part(result.road->way))return {};
 return result;
}
static bool gallery(const RoadLevels::Hit& hit,double radius){
 return hit.road&&hit.lateral>=9.88+radius&&hit.lateral<=12.28-radius;
}
// A solid median through the two chambers and the approach rails stops
// a player cutting through the opposite carriageway or the shared path.
static bool seoriClear(const RoadLevels::Hit& hit,double radius){
 if(radius<.5&&gallery(hit,radius))return true;
 return FMath::Abs(hit.lateral)>=.245+radius&&FMath::Abs(hit.lateral)+radius<=9.67;
}
void seoriStreet(Tile& t,Builder& b,int sign,int limit)const{
 using namespace SeoulRoads::SeochoSplit;
 const FColor saved=b.color;
 const auto n=axis().right();
 // Both travel directions meet the through street before the cut.
 // Connect the original arm endpoints without filling the shared path
 // or moving the surveyed deck, footway, portal or retaining walls.
 const double length=extent(sign);
 const double approach=beginStation(sign);
 const int pieces=FMath::CeilToInt((length-approach)/(sign<0?.86:1.8));
 for(int j=0;j<pieces;j++){
  double a=approach+(length-approach)*j/pieces,e=approach+(length-approach)*(j+1)/pieces;
  const P from=planar(centre(a,sign)),to=planar(centre(e,sign));
  const double w=radius(a,sign),v=radius(e,sign);
  if(sign>0)t.roads.Add({from,to,(v+w)*.5,terrain(from),terrain(to),false,false,true,1,limit});
  else t.roads.Add({to,from,(v+w)*.5,terrain(to),terrain(from),false,false,true,1,limit});
  auto at=[&](double x,double side,double height){
   const auto p=planar(centre(x,sign)+n*(side*sign));
   return pos(p,terrain(p)+.133+height);
  };
  auto paint=[&](int slot,double l,double r,double d,double f,double z){
   b.face(slot,at(a,l,z),at(e,d,z),at(e,f,z),at(a,r,z),P(a*.29,0.),P(e*.29,1.),false,true);
  };
  paint(Road,-w,w,-v,v,0.);
  if(sign<0&&a>=-37.&&e<=45.){
   // The tree verge separates the red approach from the frontage
   // access. Keep the existing tree pits and their measured spacing.
   auto planter=[&](double s,double d,double dz){
    P q=planar(SeoulRoads::SeochoSplit::fork+axis()*s-n*d);
    return pos(q,terrain(q)+.139+dz);
   };
   const double farA=-offset(a,sign)-w-.11,farB=-offset(e,sign)-v-.11;
   double edgeA=FMath::Min(13.24,farA-.12),edgeB=FMath::Min(13.24,farB-.12);
   b.ink(0x6b614a);
   b.face(Heritage,planter(a,edgeA,.014),planter(e,edgeB,.014),planter(e,farB,.014),planter(a,farA,.014),P(a*.24,0.),P(e*.24,1.),false,true);
   for(int rim=0;rim<2;++rim){
    double s=rim?farA:edgeA,t1=rim?farB:edgeB;
    railBeam(b,Concrete,planter(a,s,.048),planter(e,t1,.048),.15,.146);
   }
   b.color=saved;
  }
  if(a> (sign<0?-39.:-29.))paint(Gold,w-.21,w-.092,v-.21,v-.092,.012);
  if(a> -19.)paint(Paint,-w+.092,-w+.21,-v+.092,-v+.21,.014);
  // Zinc rails along the upper lip, leaving the painted taper open.
  if(a>=(sign<0?-38.:0.)&&e<length-4.){
   b.ink(0x989fa0);
   for(double rise:{.39,.68})railBeam(b,MetalTint,at(a,-w+.015,rise),at(e,-v+.015,rise),.093,.11);
   if(j%2==0){V p=at(a,-w+.015,0.);b.box(Metal,P(p.X,p.Y),p.Z-.07,.088,.088,.88);}
   b.color=saved;
  }
 }
}
bool splitCheck(){
 if(!network.separateSeocho||!namsanActive)return false;
 const std::vector<std::vector<int>> routes={
  {402032,402036,402382,402384,402302},
  {401969,402402,402380,402035},
  {126124,125994},
  {126124,719057}
 };
 int failures=0,traces=0;
 for(auto& ids:routes)for(int lane=0;lane<4;lane++){
  auto path=pilotRules.trace(network,ids,0.,network.links[ids.back()].len,lane);
  if(path.length()<30.)return false;
  for(double d=.1;d<path.length();d+=.32){
   const auto hit=path.at(d);
   const auto q=planar(hit.p);
   if(!pilotStream(q))return false;
   ++traces;
   double z=terrain(q)+.137;
   if(!roadClear(q,1.025,z,false)){
    if(++failures<=8)UE_LOG(LogTemp,Display,TEXT("FORK_BLOCK id=%d lane=%d s=%.2f x=%.3f y=%.3f z=%.3f edge=%d cut=%d"),hit.id,lane,d,q.X,q.Y,z,int(edgeHit(q,1.025,z)),int(levels.aboveCut(hit.p,z-.137,1.025)));
   }
  }
 }
 UE_LOG(LogTemp,Display,TEXT("FORK_CLEAR traces=%d failed=%d"),traces,failures);
 return !failures;
}
bool seoriReview(){
 if(!seoripulActive||!pilotLoad()||!splitCheck())return false;
 int seoriSamples=0,failed=0,cuts=0,covered=0,footSamples=0,barriers=0;
 auto carLane=[&](int id){
  const auto& link=network.links[id];
  const int steps=FMath::Max(2,FMath::CeilToInt(link.len/.42));
  for(int j=0;j<steps;j++)for(int lane=1;lane<=3;lane++){
   const double s=link.len*(j+.5)/steps;
   const P p=pt(network.laneAt(id,s,lane));
   const double z=network.zAt(id,s)+.137;
   if(!pilotStream(p))return false;
   const auto layer=seoriLayer(p,z);
   ++seoriSamples;
   if(!layer.road||!layer.inside(1.12)||layer.road->way!=link.way||
      !within(p)||!roadClear(p,1.12,z,true)){
    if(++failed<9)UE_LOG(LogTemp,Display,TEXT("SEORI_HOLD edge=%d lane=%d s=%.3f xy=%.3f,%.3f elevation=%.3f"),id,lane,s,p.X,p.Y,z);
    continue;
   }
   if(layer.road->covered())covered++;else cuts++;
  }
  return true;
 };
 for(int i=SeoulSeoripul::first;i<SeoulSeoripul::first+SeoulSeoripul::count;i++)if(!carLane(i))return false;
 for(int i:{402381,402383,429869,430697})if(!carLane(i))return false;
 const double priorLevel=lastZ;
 const bool wasWalking=car.walking;
 car.walking=true;int stepsOnPath=0,openings=0;
 for(const auto& r:levels.strips)if(SeoulSeoripul::part(r.way)){
  for(int i=1;i<int(r.samples.size());i++){
   const auto& a=r.samples[i-1];const auto& v=r.samples[i];
   for(int j=0;j<10;j++){
    const double f=(j+.5)*.1;
    P p=FMath::Lerp(planar(a.p),planar(v.p),f),normal=FMath::Lerp(planar(a.n),planar(v.n),f);
    const double h=FMath::Lerp(a.z,v.z,f)+.137;
    if(!pilotStream(p))return false;
    // Test both directions of the new surface opening independently
    // of the old closed barriers. Keep the full barrier suite upstream.
    const bool open=SeoulSeoripul::eastJunction(r,i);
    if(open){
     for(double side:{-11.08,-9.85,0.,9.85,11.08}){
      P check=p+normal*side;
      if(!roadClear(check,.89,h,true)){
       UE_LOG(LogTemp,Error,TEXT("SEORI_OPENING_HOLD joint=%d side=%.2f"),i,side);return false;
      }
      ++openings;
     }
    }else{
    if(roadClear(p,.9,h,true)||roadClear(p+normal*9.85,.24,h,true)||
       roadClear(p+normal*11.08,.89,h,true)){
     UE_LOG(LogTemp,Error,TEXT("SEORI_CLOSED way=%llu joint=%d j=%d"),(unsigned long long)r.way,i,j);return false;
    }
    barriers+=3;
    }
    // Test the same height-selection logic as the walking player. Move
    // from one grade to the next without snapping to the park above.
    if(!stepsOnPath)lastZ=h+.21;
    const P at=p+normal*11.08;
    bool onPath=false;
    const double nextHeight=surface(at,onPath);
    const double rise=open?0.:.21*(SeoulSeoripul::eastJunction(r,i+1)?1.-f:1.);
    if(!onPath||!within(at)||FMath::Abs(nextHeight-lastZ)>.12||
       FMath::Abs(nextHeight-h-rise)>.065||!roadClear(at,.24,nextHeight,true)){
     UE_LOG(LogTemp,Error,TEXT("SEORI_RAMP way=%llu joint=%d j=%d hold=%d deck=%d prev=%.3f next=%.3f want=%.3f"),
       (unsigned long long)r.way,i,j,!roadClear(at,.24,nextHeight,true),onPath,lastZ,nextHeight,h+rise);return false;
    }
    lastZ=nextHeight;stepsOnPath++;
    for(double x:{10.32,11.08,11.81}){
     P q=p+normal*x;
     if(!gallery(seoriLayer(q,h+rise),.24)||!roadClear(q,.24,h+rise,true)){
      UE_LOG(LogTemp,Error,TEXT("SEORI_GALLERY joint=%d j=%d side=%.2f"),i,j,x);return false;
     }
     footSamples++;
    }
   }
  }
 }
 lastZ=priorLevel;car.walking=wasWalking;
 for(int i:SeoulSeoripul::isu)if(!pilotRules.accepts(network,i))return false;
 UE_LOG(LogTemp,Display,TEXT("SEORI_CLEAR total=%d covered=%d cut=%d pedestrian=%d barriers=%d failed=%d path=%d"),seoriSamples,covered,cuts,footSamples,barriers,failed,stepsOnPath);
 UE_LOG(LogTemp,Display,TEXT("SEORI_EAST open=%d"),openings);
 return !failed&&openings==150&&covered>5500&&cuts>5100&&footSamples>6300&&stepsOnPath*3==footSamples;
}

// June 2026 street observations show a pale ribbed vault, linear lamp
// rails, a low yellow band and a screened path on the eastbound side.
// Heights, ribs, intervals, colour and lighting intensity are estimates.
void seoriStrip(Builder& b,Tile& t,const RoadLevels::Strip& r,int k){
 const auto& a=r.samples[k-1];const auto& v=r.samples[k];
 const P p=planar(a.p),q=planar(v.p),u=(q-p).GetSafeNormal();
 const P n=planar(a.n),m=planar(v.n),side(-u.Y,u.X);
 const bool tube=r.way==SeoulSeoripul::tunnel,west=r.way==523141749ULL;
 const double z=a.z+.137,h=v.z+.137,len=v.s-a.s;
 const FColor saved=b.color;
 auto A=[&](double x,double dz){return pos(p+n*x,z+dz);};
 auto B=[&](double x,double dz){return pos(q+m*x,h+dz);};
 auto sheet=[&](int slot,double x,double y,double dx,double dy,bool reverse=false){
  V c=A(x,y),d=B(x,y),e=B(dx,dy),f=A(dx,dy);
  double span=FMath::Max(.03,FMath::Sqrt(FMath::Square(dx-x)+FMath::Square(dy-y)));
  b.face(slot,c,d,e,f,P(a.s*.32,0),P(v.s*.32,span*.32));
  if(reverse)b.face(slot,d,c,f,e,P(v.s*.32,0),P(a.s*.32,span*.32));
 };
 auto band=[&](int slot,double at,double breadth,double dz){
  sheet(slot,at-breadth*.5,dz,at+breadth*.5,dz);
 };
 auto fixture=[&](int slot,double along,double lateral,double y,double size,double deep,double tall){
  b.beam(slot,p+u*along+side*lateral,u,z+(h-z)*along/len+y,size,deep,tall);
 };
 auto skin=[&](double x,double y,double ht,uint32 tone){
  b.ink(tone);sheet(Heritage,x,y,x,y+ht,true);b.color=saved;
 };
 auto kerb=[&](double x,double dz,double dh){
  sheet(Concrete,x,dz,x,dz+dh,true);
 };
 // The road is always six lanes. Keep transverse seams level with
 // the native driving surfaces at both original approach intersections.
 if(SeoulSeoripul::eastJunction(r,k)){
  // Flush asphalt across the cut in the four-way junction. No transverse
  // rails or painted median across the turns, and no holes beside the cut.
  band(Road,0.,25.,0.);b.color=saved;return;
 }
 band(Road,0.,19.47,0.);
 for(double sign:{-1.,1.}){
  band(Paint,9.46*sign,.124,.015);
  band(Gold,.393*sign,.127,.016);
  for(double on:{3.2,6.4}){
   if(tube)band(Paint,on*sign,.113,.016);
   else if(k%3==1)band(Paint,on*sign,.124,.016);
  }
  kerb(sign*9.66,0.,.24);
  kerb(sign*.227,0.,.57);
  sheet(Metal,sign*.241,.43,sign*.241,.558,true);
  if(k%3==1)fixture(Paint,.14,sign*.245,.234,.236,.021,.103);
  if(!tube){
   sheet(Metal,.192*sign,.61,.192*sign,.72,true);
   sheet(Metal,.192*sign,.91,.192*sign,1.056,true);
   fixture(Metal,.055,.149*sign,.56,.072,.078,.48);
  }
 }
 band(Concrete,0.,.46,.57);
 band(Concrete,-11.074,2.83,.239);
 band(Concrete,9.776,.232,.24);
 // Bring the footway flush with the intersection over the last span.
 const bool slope=SeoulSeoripul::eastJunction(r,k+1);
 auto galleryBand=[&](int slot,double x,double w,double height){
  if(!slope){band(slot,x,w,height);return;}
  const double end=height-.21;
  b.face(slot,A(x-w*.5,height),B(x-w*.5,end),B(x+w*.5,end),A(x+w*.5,height),
   P(a.s*.32,0),P(v.s*.32,w*.32),false,true);
 };
 galleryBand(ParkTrail,11.08,2.4,.21);
 band(Concrete,12.386,.212,.236);
 galleryBand(Paint,10.035,.054,.218);
 galleryBand(Paint,12.13,.054,.218);
 // The gallery is on the south side only. Its rail and the vehicle
 // stop use the same local transverse positions in seoriClear.
 if(tube){
  b.ink(0xa1c2c4);sheet(DeckGlass,9.778,.45,9.778,3.86);
  b.color=saved;
  skin(9.74,.22,.26,0x4e565c);
  for(double rail:{.51,1.13,3.73})sheet(Metal,9.739,rail,9.739,rail+.06,true);
  fixture(Slate,.05,9.778,.23,.078,.139,3.67);
  fixture(Metal,.05,9.864,.23,.043,.045,3.67);
  if(k%3==0)fixture(Light,len*.5,10.97,4.12,1.32,.146,.053);
 }else{
  for(double x:{-9.80,9.80}){
   fixture(Metal,.06,x,.224,.087,.121,.84);
   for(double y:{.564,.905})sheet(Metal,x,y,x,y+.111,true);
  }
 }
 if(!tube){
  // Taper the cut lining into the actual terrain. The ramp
  // cuts stop at the original horizontal edges of the tunnel.
  for(double sign:{-1.,1.}){
   const double x=sign*12.423;
   const double ya=FMath::Max(.255,terrain(p+n*x)-z+.18);
   const double yb=FMath::Max(.255,terrain(q+m*x)-h+.18);
   auto wall=[&](int slot,double bottom,double limit,double inset){
    if(bottom>=FMath::Max(ya,yb))return;
    double at=x-inset*sign;
    V t1=A(at,FMath::Min(ya,bottom)),t2=B(at,FMath::Min(yb,bottom));
    V t3=B(at,FMath::Min(yb,limit)),t4=A(at,FMath::Min(ya,limit));
    P uv(a.s*.32,bottom*.32),end(v.s*.32,FMath::Min(FMath::Max(ya,yb),limit)*.32);
    b.face(slot,t1,t2,t3,t4,uv,end);b.face(slot,t2,t1,t4,t3,end,uv);
   };
   wall(Concrete,.19,.66,0.);
   b.ink(west?0xd4d5cf:0xbab7ac);
   wall(Heritage,.66,22.,.017);b.color=saved;
   wall(Metal,.645,.71,.026);
   for(double level=1.6;level<FMath::Max(ya,yb);level+=.93)wall(Metal,level,level+.019,.031);
   fixture(Metal,.05,x-sign*.04,.21,.035,.051,ya-.17);
   b.face(Concrete,A(x-.05*sign,ya),B(x-.05*sign,yb),B(x+.13*sign,yb),A(x+.13*sign,ya));
   if(west&&FMath::Min(ya,yb)>1.8){
    // Small ceramic panels along the retaining walls. The leaves use
    // simple geometry in place of the decorative wall painting.
    for(int j=0;j<3;j++){
     const double dz=.72+.32*((k+3*j)%5)*.4;
     const double along=len*(.245+.273*j),lat=x-.069*sign;
     b.ink(j==0?0x527a68:j==1?0x839b61:0x4e807d);
     auto vec=[&](double alongM,double top){
      return pos(p+u*(along+alongM)+side*lat,z+(along+alongM)*(h-z)/len+dz+top);
     };
     const double dir=j%2?1.:-1.;
     V c=vec(.0,0.),d=vec(.09*dir,.29),e=vec(.34*dir,.52),f=vec(.29*dir,.16);
     b.face(Heritage,c,d,e,f);b.face(Heritage,d,c,f,e);
    }
    b.color=saved;
   }
  }
  b.color=saved;
  return;
 }
 // Two separate vaults. The index of each arc runs left to right in
 // travel-independent space so that the lamps also follow the grade.
 const bool firstSpan=k==1,lastSpan=k+1==int(r.samples.size());
 auto soffit=[&](double d){
  const double w=FMath::Clamp((FMath::Abs(d)-6.29)/6.077,-1.,1.);
  return 3.92+2.28*FMath::Sqrt(FMath::Max(0.,1.-w*w));
 };
 for(double sign:{-1.,1.}){
  const double x=sign*.22,outside=12.36*sign;
  auto lineWall=[&](double dx,double bleed){
   sheet(Concrete,dx,.15,dx,1.06,true);
   skin(dx+bleed*.007,1.04,2.965,0xb8b8ae);
   skin(dx+bleed*.015,.925,.357,0x867d7b);
   skin(dx+bleed*.023,1.282,.125,0xe6c25b);
   sheet(Slate,dx+bleed*.018,.756,dx+bleed*.018,.804,true);
   sheet(Metal,dx+bleed*.024,3.869,dx+bleed*.024,3.96,true);
   if(k%4==0)fixture(Metal,.032,dx+bleed*.035,.804,.022,.027,3.031);
  };
  lineWall(x,sign);lineWall(outside,-sign);
  if(sign<0.){
   sheet(Concrete,-9.786,.184,-9.786,3.98,true);
   lineWall(-9.757,1.);
   sheet(Concrete,-12.362,3.937,-9.758,3.937,true);
  }
  // Seams, conduits and two longitudinal tracks per direction.
  const int archSegments=22;
  for(int j=0;j<archSegments;j++){
   const double l=sign*(.22+12.14*j/archSegments),y=sign*(.22+12.14*(j+1)/archSegments);
   const double cl=soffit(l),cy=soffit(y);
   b.ink(k%6==1?0x88847d:0x949089);
   sheet(Acrylic,l,cl,y,cy,true);b.color=saved;
   if(k%3==1){
    V t0=A(l,cl-.016),t1=A(y,cy-.016),seamDepth=V(u.X,u.Y,(h-z)/len)*.034;
    b.face(Slate,t0,t1,t1+seamDepth,t0+seamDepth);b.face(Slate,t1,t0,t0+seamDepth,t1+seamDepth);
   }
   if(firstSpan||lastSpan){
    // Visible entrance headwall connects to the same cut at either end.
    const V low1=firstSpan?A(l,cl):B(l,cl),low2=firstSpan?A(y,cy):B(y,cy);
    const double level0=firstSpan?z:h;
    V cap1=low1,cap2=low2;
    cap1.Z=cap2.Z=level0+7.91;
    b.face(Concrete,low1,low2,cap2,cap1);
    b.face(Concrete,low2,low1,cap1,cap2);
    const V ahead=V(u.X,u.Y,0.)*(firstSpan?-.079:.079);
    V lower1=low1+ahead,lower2=low2+ahead;
    const V dh(0,0,.36);
    b.face(Cement,lower1,lower2,lower2+dh,lower1+dh);
    b.face(Cement,lower2,lower1,lower1+dh,lower2+dh);
   }
  }
  for(double lat:{2.18,7.73}){
   const double bandZ=soffit(lat)-.176;
   sheet(Slate,sign*lat-.144,bandZ,sign*lat+.144,bandZ,true);
   for(double offset:{-.129,.129})
    sheet(Metal,sign*lat+offset,bandZ,sign*lat+offset,bandZ+.19,true);
   if(k%2==0){
    fixture(Metal,.5*len,sign*lat,bandZ-.105,1.46,.39,.105);
    fixture(Light,.5*len,sign*lat,bandZ-.136,1.29,.273,.033);
   }
  }
  if(k%2==0)t.tunnelLamps.Add(pos((p+q)*.5+side*(4.93*sign),(z+h)*.5+5.118));
  if(k%16==3){
   fixture(Slate,1.06,.263*sign,.36,.81,.121,1.61);
   fixture(Red,1.06,.338*sign,.54,.612,.041,1.17);
   fixture(RedLight,1.06,.363*sign,1.75,.35,.05,.141);
  }
 }
 if(firstSpan||lastSpan){
  const P at=firstSpan?p:q,dir=firstSpan?u:-u,across=firstSpan?n:-m;
  const double surfaceZ=firstSpan?z:h;
  b.beam(Concrete,at,across,surfaceZ+.22,.45,.49,7.732);
  for(double sign:{-1.,1.})b.beam(Concrete,at+across*(12.42*sign),across,surfaceZ,.214,.51,8.);
  // The low fascia carries the tunnel's Hangul name on both portals.
  const double capHeight=FMath::Max(8.45,terrain(at)-surfaceZ+.18);
  b.ink(0xb1b3ac);b.beam(Heritage,at+dir*.382,across,surfaceZ+7.84,25.,.843,capHeight-7.84);
  b.color=saved;
  b.beam(Metal,at-dir*.038,across,surfaceZ+7.74,25.02,.242,.17);
  b.ink(0xdddcd2);b.beam(Heritage,at-dir*.023,across,surfaceZ+6.59,9.1,.121,1.072);
  sinwolText(b,at-dir*.096,across,surfaceZ+6.738,5.19,.802,0x252d33,{899,618,1673,1564,292});
  b.color=saved;
  // Portal reflector and horizontal ribbing at the retaining face.
  for(double sign:{-1.,1.})for(double y=8.67;y+.2<capHeight;y+=1.04){
   b.beam(Concrete,at-dir*.062+across*(sign*6.215),across,surfaceZ+y,12.36,.05,.052);
  }
  for(double y=.94;y<3.63;y+=.39)b.beam(Gold,at-dir*.273,across,surfaceZ+y,.35,.105,.157);
 }
 b.color=saved;
}
