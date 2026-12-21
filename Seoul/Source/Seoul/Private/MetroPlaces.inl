// The main entrance, Yeonse-ro and restored Sejong-daero frontages.
// See Reference/Pilot/Landmarks.json for observations and source identities.
// Only the small named sites use these meshes, built once per streamed tile.
bool beforePlaces=false;
static P mapPin(SeoulPlaces::Pin q){return P(q.x,q.y);}
static void caption(Builder& b,SeoulPlaces::Caption id,P centre,P right,double base,
                    double width,double height,int ink,int material=Heritage){
 const auto range=SeoulPlaces::words[int(id)];
 const auto saved=b.color;b.ink(ink);
 auto at=[&](double x,double y){return pos(centre+right*((x-.5)*width),base+y*height);};
 for(int j=0;j<range.count;j++){
  const auto& t=SeoulPlaces::strokes[range.index+j];
  // Read from left to right facing the facade.
  auto a=at(t.ax,t.ay),d=at(t.bx,t.by),e=at(t.cx,t.cy);
  b.face(material,a,e,d,d,P(0,0),P(1,1),true);
 }
 b.color=saved;
}
static P outward(P right){return P(-right.Y,right.X);}
static bool sameSite(const SeoulPlaces::Site& row,FIntPoint key,int index){
 return row.id==index&&row.tx==key.X&&row.ty==key.Y;
}
bool identifyPlace(Block& block,FIntPoint key,int index)const{
 if(beforePlaces||!((key.X==-4&&key.Y>=0&&key.Y<=2)||key==FIntPoint(0,0)))return true;
 for(const auto& row:SeoulPlaces::sites)if(sameSite(row,key,index)){
  if(block.poly.Num()!=row.n||(block.lo-P(row.x0,row.y0)).GetAbsMax()>.026||
     (block.hi-P(row.x1,row.y1)).GetAbsMax()>.026||block.districtModel>=0||block.special){
   UE_LOG(LogTemp,Error,TEXT("SITE_SOURCE_CHANGED %d_%d %d"),row.tx,row.ty,row.id);return false;
  }
  block.place=row.model;
  return true;
 }
 return true;
}
// In front of the five registered trees, kept clear of the gate and
// the angled pedestrian exit. The setback within the plaza is estimated.
static P inscriptionWall(){
 const P a=mapPin(SeoulPlaces::EastBank[2]),d=mapPin(SeoulPlaces::EastBank[7]);
 P u=(d-a).GetSafeNormal();
 return (a+d)*.5+outward(u)*5.71-u*.784;
}
// Use actual wall and plinth extents for the player and walking agents.
// These are street furnishings. They never close the centre of a public path.
bool siteObstacle(P p,double r)const{
 if(!beforePlaces&&p.X< -9555.&&p.X> -9645.&&p.Y>8690&&p.Y<8760){
  for(auto q:guilBases)if((p-mapPin(q)).SizeSquared()<FMath::Square(1.31+r))return true;
 }
 if(!beforePlaces&&p.Y<1210.+r&&p.X< -3480.&&p.X> -3510.)return (p-mapPin(SeoulPlaces::EaglePoint[0])).SizeSquared()<FMath::Square(3.7+r);
 if(beforePlaces||p.X< -3591.-r||p.X> -3510.+r||p.Y<1480.-r||p.Y>1900.+r)return false;
 using namespace SeoulPlaces;
 auto hit=[&](P a,P end,double rad){
  P d=end-a;
  return (p-a-d*project(p,a,d)).SizeSquared()<FMath::Square(rad+r);
 };
 if(p.Y>1780.)return (p-mapPin(Periscope[0])).SizeSquared()<FMath::Square(1.48+r);
 if(p.Y>1540.+r)return false;
 for(auto* pier:{WestPier,EastPier})
  if(hit(mapPin(pier[0]),mapPin(pier[2]),.77))return true;
 for(int j=7;j<=10;j++)if(hit(mapPin(WestBank[j-1]),mapPin(WestBank[j]),.43))return true;
 for(int j=1;j<8;j++)if(hit(mapPin(EastBank[j-1]),mapPin(EastBank[j]),.39))return true;
 P u=(mapPin(EastBank[7])-mapPin(EastBank[2])).GetSafeNormal();
 P c=inscriptionWall()+outward(u)*.44;
 if(hit(c-u*6.65,c+u*6.65,.821))return true;
 return (p-mapPin(GateMarker[0])).SizeSquared()<FMath::Square(.89+r);
}
// A terrain-following bed of alternating granite courses. Each horizontal
// piece is tied to the projected wall. The joints sit behind the faces.
void facedBank(Builder& b,P a,P d,P toward,double low,double height,int courses,int seed){
 double length=(d-a).Size();if(length<.08)return;
 P along=(d-a)/length;
 b.ink(0x615e59);b.beam(PalaceStone,(a+d)*.5,along,low-.38,length+.032,.58,height+.36);
 int columns=FMath::Max(1,FMath::RoundToInt(length/.81));
 double pitch=length/columns;double dy=height/courses;
 for(int j=0;j<courses;j++)for(int i=0;i<=columns;i++){
  double edge0=FMath::Max(0.,i-(j%2?.5:0.))*pitch,x1=FMath::Min(length,edge0+(i==0&&j%2?.5:1.)*pitch);
  if(x1-edge0<.039)continue;
  constexpr int stone[]={0x96928b,0xa3a099,0x958f87,0x898883,0x999894,0xa6a39a,0x87857e,0xa09d97};
  b.ink(stone[(i*5+j*3+i*j+seed)%8]);
  b.beam(PalaceStone,a+along*((edge0+x1)*.5)+toward*.301,along,low+j*dy,x1-edge0-.016,.07,dy-.016);
 }
 b.ink(0x7b7a75);b.beam(PalaceStone,(a+d)*.5,along,low+height-.031,length+.12,.8,.092);
 b.ink(0xbcb9b0);b.beam(PalaceStone,(a+d)*.5,along,low+height+.052,length+.134,.816,.098);
}
void layStone(Builder& b,const SeoulPlaces::Slab* stones,int count){
 for(int j=0;j<count;j++){
  const auto& face=stones[j].face;
  b.ink(stones[j].shade);
  auto at=[&](double x,double y){
   P p(x,y);return pos(p,publicLevel(p)+.073);
  };
  b.tri(CivicStone,at(face.ax,face.ay),at(face.bx,face.by),at(face.cx,face.cy));
 }
 b.color=FColor::White;
}
// Rings are used for the granite plinths, bronze medallion and the
// curved periscope. Use an orthonormal frame for both end sections.
static void roundPiece(Builder& b,int mat,int ink,V a,V d,V u,V v,V u1,V v1,double r,double r1,int nd=24){
 b.ink(ink);
 auto section=[](V o,V dx,V dy,double size,double t){
  return o+(dx*FMath::Cos(t)+dy*FMath::Sin(t))*size;
 };
 for(int k=0;k<nd;k++){
  double lo=(2.*UE_DOUBLE_PI/nd)*k,hi=(2.*UE_DOUBLE_PI/nd)*(k+1);
  V a0=section(a,u,v,r,lo),a1=section(a,u,v,r,hi);
  V d0=section(d,u1,v1,r1,lo),d1=section(d,u1,v1,r1,hi);
  b.face(mat,a0,a1,d1,d0);
 }
}
static void roundBase(Builder& b,P p,double z,double height,double r0,double r1,int rgb,int mat=Heritage,int n=28){
 V u(1,0,0),v(0,1,0);roundPiece(b,mat,rgb,pos(p,z),pos(p,z+height),u,v,u,v,r0,r1,n);
 auto point=[&](int j){double t=2.*UE_DOUBLE_PI*j/n;return pos(p+P(FMath::Cos(t),FMath::Sin(t))*r1,z+height);};
 for(int j=0;j<n;j++)b.tri(mat,pos(p,z+height),point(j),point(j+1));
}
void campusEagle(Builder& b){
 using namespace SeoulPlaces;
 P p=mapPin(EaglePoint[0]);double z=publicLevel(p);
 // The measured base has a nine metre outer diameter.
 for(int j=0;j<5;j++){
  double r=4.33-j*.355;
  roundBase(b,p,z+j*.16-.16,.335,r,r,j%2?0xaca69a:0xc1bcb1,Heritage,40);
 }
 roundBase(b,p,z+.8,.92,2.69,2.41,0x999890);
 roundBase(b,p,z+1.7,.33,2.48,2.44,0xcac5b9);
 roundBase(b,p,z+2.,.61,1.41,1.14,0x8d8d85);
 roundBase(b,p,z+2.6,9.62,1.13,.82,0xdeddd3,Heritage,16);
 for(int k=0;k<4;k++){
  double t=k*.5*UE_DOUBLE_PI;
  P u(FMath::Cos(t),FMath::Sin(t)),v(-u.Y,u.X);
  b.ink(0x909183);b.beam(Heritage,p+u*1.47,v,z+2.04,.85,.59,1.28);
  b.ink(0x365855);b.beam(MetalTint,p+u*1.47,v,z+3.32,.71,.53,.14);
 }
 roundBase(b,p,z+12.16,.6,.87,1.14,0xc6c3b3);
 roundBase(b,p,z+12.72,.42,1.02,.88,0x344e4b,MetalTint);
 P u(.971,.239),v=outward(u);
 auto at=[&](double along,double depth,double up){return pos(p+u*along+v*depth,z+13.08+up);};
 // Cast bronze. Tapered sections keep the underside visible from the court.
 const V cross=pos(u,0),forward=pos(v,0),up(0,0,1);
 auto cast=[&](int tint,V a,V d,double r0,double r1,V wide,double thick,int n=10){
  V along=(d-a).GetSafeNormal(),thin=(along^wide).GetSafeNormal();
  V major=(thin^along).GetSafeNormal();
  roundPiece(b,MetalTint,tint,a,d,major,thin*thick,major,thin*thick,r0,r1,n);
 };
 // The breast leans forward while the tail fans out behind the plinth.
 cast(0x375749,at(0,-.24,.02),at(0,.16,.68),.24,.51,cross,1.05,18);
 cast(0x415d51,at(0,.16,.68),at(0,.53,1.14),.51,.29,cross,1.05,18);
 cast(0x507062,at(0,.5,1.07),at(-.04,.57,1.41),.29,.255,cross,1.18,14);
 cast(0x446455,at(-.04,.57,1.41),at(-.071,.61,1.52),.255,.014,cross,1.18,14);
 for(int j=-4;j<=4;j++){
  cast(j%2?0x375446:0x2e4b40,at(.048*j,-.21,.52),at(.148*j,-1.57+.039*FMath::Abs(j),.061),
       .069,.125,cross,.36,6);
 }
 for(double side:{-1.,1.}){
  // Lower cheeks, eyes and projecting brow.
  cast(0x20312d,at(.144*side-.047,.747,1.292),at(.201*side-.047,.787,1.295),.056,.037,up,1.);
  cast(0x678274,at(.22*side-.045,.53,1.376),at(.168*side-.065,.883,1.345),.062,.021,up,.97);
  V root=at(.21*side,.005,.767),elbow=at(1.291*side,-.183,1.64),wrist=at(2.114*side,.132,1.54);
  cast(0x37574b,root,elbow,.424,.423,forward,.581,14);
  cast(0x446455,elbow,wrist,.423,.31,forward,.532,14);
  for(int j=0;j<10;j++){
   const double f=j/9.;
   V joint=f<.69?FMath::Lerp(root,elbow,f/.69):FMath::Lerp(elbow,wrist,(f-.69)/.31);
   V tip=at(side*(.491+1.754*f),-1.06+f*.135,.326+f+FMath::Sin(f*UE_DOUBLE_PI)*.283);
   cast(j%3?0x305045:0x3e6454,joint,tip,.236,.164,cross,.45,8);
   cast(0x375a4b,tip,tip+V(0,0,-.085)-forward*.233,.164,.016,cross,.39,8);
  }
  // A visible separation between the longest flight feathers.
  for(int j=0;j<7;j++){
   const double f=j/6.;
   const V tip=at(side*(2.49+1.18*f-.441*f*f),-1.336+1.701*f,1.326+.633*f+.061*FMath::Cos(f*3.14));
   const V mid=FMath::Lerp(wrist,tip,.55)+up*.057;
   cast(j%2?0x38604e:0x456858,wrist,mid,.287,.167,forward,.45,9);
   cast(j%2?0x345247:0x3f6056,mid,tip,.167,.009,forward,.42,9);
  }
 }
 V hook=at(-.178,1.052,1.248);
 cast(0x796446,at(-.068,.731,1.252),hook,.175,.105,cross,.85);
 cast(0x675238,hook,at(-.191,1.107,1.069),.109,.013,cross,.92);
 b.color=FColor::White;
}
void gateCourt(Builder& b){
 using namespace SeoulPlaces;
 layStone(b,CourtSlabs,UE_ARRAY_COUNT(CourtSlabs));
 // The pair of stone cheeks run BACK into campus. Putting the beams
 // across the line connecting them would close the entrance.
 for(const auto* cheek:{WestPier,EastPier}){
  const P a=mapPin(cheek[0]),d=mapPin(cheek[2]),u=(d-a).GetSafeNormal(),v=outward(u);
  const P mid=(a+d)*.5;
  const double len=(d-a).Size(),z=terrain(mid);
  b.ink(0x434341);b.beam(PalaceStone,mid,u,z-.58,len,1.22,3.88);
  for(int course=0;course<8;course++){
   double bot=z+course*.423;
   b.ink(course<2?0x7a7771:0xaaa8a2);
   b.beam(PalaceStone,mid,u,bot,len+.038,1.28,.405);
   for(double s:{-1.,1.}){
    for(int j=0;j<6;j++){
     constexpr int tint[]={0xbab9b3,0xaaa89f,0xadaca3,0xbbb7ac,0xa9a49b};
     b.ink(tint[(j*3+course*2+(course*j)%3)%5]);
     b.beam(PalaceStone,mid+u*((j-2.5)*len/6.)+v*s*.654,u,bot,len/6.-.012,.038,.404);
    }
   }
  }
  for(double side:{-1.,1.}){
   b.ink(0x625f56);b.beam(MetalTint,mid+v*(side*.697),u,z+.24,len-.38,.06,.071);
   for(double f:{.1,.5,.91})b.beam(MetalTint,a+(d-a)*f+v*(side*.706),u,z+.21,.075,.079,3.14);
  }
  b.ink(0x84847c);b.beam(PalaceStone,mid,u,z+3.37,len+.18,1.53,.154);
  b.ink(0xd0cbc0);b.beam(PalaceStone,mid,u,z+3.52,len+.083,1.44,.06);
  b.ink(0x423e34);b.beam(MetalTint,d+u*.052,v,z+.48,.8,.057,2.62);
  for(int j=-3;j<=3;j++){b.ink(0xae8e55);b.beam(MetalTint,d+u*.091+v*(j*.094),v,z+.58,.028,.048,2.4);}
 }
 // Curved abutments follow the open-air paths along the two banks.
 for(int j=7;j<=10;j++){
  P a=mapPin(WestBank[j-1]),d=mapPin(WestBank[j]),v=-outward((d-a).GetSafeNormal());
  facedBank(b,a,d,v,terrain((a+d)*.5)-.22,2.59,7,j);
 }
 for(int j=1;j<=7;j++){
  P a=mapPin(EastBank[j-1]),d=mapPin(EastBank[j]),v=outward((d-a).GetSafeNormal());
  facedBank(b,a,d,v,terrain((a+d)*.5)-.2,2.89,8,j);
 }
 // Free-standing monument west of the pedestrian channel.
 const P monument=mapPin(GateMarker[0]),right(.974,.226);
 const double baseZ=terrain(monument);
 b.ink(0x6e716d);b.beam(PalaceStone,monument,right,baseZ-.24,1.72,1.18,.68);
 b.ink(0xaaa698);b.beam(PalaceStone,monument,right,baseZ+.44,1.37,.89,1.46);
 b.ink(0x454e49);b.beam(MetalTint,monument+outward(right)*.47,right,baseZ+.77,.98,.071,.69);
 b.ink(0xb6b1a6);b.beam(PalaceStone,monument,right,baseZ+1.89,1.48,.95,.18);
 // Entrance lettering and a raised, original bronze relief on the stone
 // bank east of the gate. The inset field conceals the retaining joints.
 P a=mapPin(EastBank[2]),d=mapPin(EastBank[7]);
 P u=(d-a).GetSafeNormal(),v=outward(u);
 P p=inscriptionWall();
 const double z=publicLevel(p)+.397;
 for(int k=0;k<3;k++){
  double stepZ=z-.5+k*.135;
  b.ink(k==0?0x716d65:0x97948c);
  b.beam(PalaceStone,p+v*(.426-.15*k),u,stepZ-.3,14.36-.157*k,1.762-.294*k,.42);
  b.ink(k==0?0xaca99f:0xb7b5ae);
  b.beam(PalaceStone,p+v*(1.257-k*.302),u,stepZ+.063,14.41-.157*k,.158,.065);
 }
 b.ink(0x474641);b.beam(PalaceStone,p,u,z-.138,13.83,.68,3.02);
 for(int row=0;row<5;row++)for(int j=0;j<10;j++){
  constexpr int grey[]={0x90928f,0x9d9b93,0x999993,0x92918a,0x8e908d};
  b.ink(grey[(j*3+row*2)%5]);
  b.beam(PalaceStone,p+u*((j-4.5)*1.382)+v*.351,u,z-.21+row*.614,1.37,.061,.6);
 }
 b.ink(0x6c6d69);b.beam(PalaceStone,p,u,z+2.852,14.,.95,.14);
 b.ink(0xb3b3aa);b.beam(PalaceStone,p,u,z+2.977,13.92,.86,.087);
 for(int i=0;i<2;i++){
  int tint=i?0xffcf62:0x463115;
  auto line=p+v*(.397+i*.055)+u*(1.267-i*.027);
  caption(b,Yonsei,line,u,z+1.186+i*.035,8.23,1.17,tint,i?MetalTint:Heritage);
  caption(b,University,line,u,z+.586+i*.036,8.14,.391,tint,i?MetalTint:Heritage);
 }
 auto disk=p-u*4.592+v*.422;
 auto face=[&](double at,double t,double r){return pos(disk+u*(FMath::Cos(t)*r)+v*at,z+1.49+r*FMath::Sin(t));};
 for(int j=0;j<48;j++){
  double t0=j*UE_DOUBLE_PI/24.,t1=(j+1)*UE_DOUBLE_PI/24.;
  b.ink(0x594b36);b.tri(Heritage,pos(disk,z+1.49),face(0,t1,1.026),face(0,t0,1.026));
  b.ink(0xe6b85e);
  for(double r:{.74,.965})b.face(MetalTint,face(.052,t0,r),face(.052,t1,r),face(.052,t1,r+.059),face(.052,t0,r+.059));
 }
 for(int s:{-1,1})for(int k=0;k<3;k++){
  auto leaf=[&](double x,double h){return pos(disk+u*(s*x)+v*(.071+k*.014),z+1.5+h+k*.043);};
  b.ink(0xe2b159);
  double lower=-.365+k*.042,upper=.226+k*.038;
  if(s<0)b.face(MetalTint,leaf(.012,lower),leaf(.508,-.22),leaf(.508,upper),leaf(.012,.087));
  else b.face(MetalTint,leaf(.012,.087),leaf(.508,upper),leaf(.508,-.22),leaf(.012,lower));
 }
 b.ink(0xf5cd76);b.beam(MetalTint,disk+v*.119,u,z+1.19,.026,.027,.789);
 for(int s:{-1,1}){
  for(int j=0;j<14;j++){
   double angle=UE_DOUBLE_PI*(.29+.049*j);
   P seed=disk+u*(.842*s*FMath::Sin(angle))+v*.094;
   b.beam(MetalTint,seed,u,z+1.49+FMath::Cos(angle)*.842,.048,.052,.046);
  }
 }
 caption(b,Year,disk+v*.12,u,z+.853,.438,.119,0xf4d899);
 b.color=FColor::White;
 campusEagle(b);
}
void sinchonPlaza(Builder& b){
 using namespace SeoulPlaces;
 layStone(b,SquareSlabs,UE_ARRAY_COUNT(SquareSlabs));
 P p=mapPin(Periscope[0]);
 const double z=publicLevel(p);
 roundBase(b,p,z-.28,.59,1.53,1.51,0x555551,Heritage,36);
 roundBase(b,p,z+.302,.17,1.47,1.46,0x862a24,MetalTint,36);
 // Elbow and bell of Sinchon's red periscope. Follow the same section
 // through the bend, including the dark recess inside its flared end.
 V axis(.29,.957,0.);axis.Normalize();
 V across(-axis.Y,axis.X,0.),up(0,0,1);
 V joint=pos(p,z+5.86);
 const double r=1.312,bend=2.29;
 auto pipe=[&](V a,V c,V u,V v,double r0,double r1,int tint){
  roundPiece(b,MetalTint,tint,a,c,u,across,v,across,r0,r1,36);
 };
 pipe(pos(p,z+.44),joint,axis,axis,r,r,0xce211a);
 for(int j=1;j<=4;j++)pipe(pos(p,z+.46+j*1.14),pos(p,z+.49+j*1.14),axis,axis,r+.008,r+.008,0x9f1f1b);
 auto elbowAxis=[&](int j){double t=UE_DOUBLE_PI*j/44.;return axis*FMath::Cos(t)-up*FMath::Sin(t);};
 for(int j=0;j<22;j++){
  V a=elbowAxis(j),c=elbowAxis(j+1);
  pipe(joint+(axis-a)*bend,joint+(axis-c)*bend,a,c,r,r,0xcd211a);
 }
 V head=joint+(axis+up)*bend;
 pipe(head,head+axis*.91,-up,-up,r,1.435,0xd42920);
 pipe(head+axis*.83,head+axis*1.01,-up,-up,1.464,1.454,0xe03e2a);
 pipe(head+axis*1.012,head+axis*.998,-up,-up,1.455,1.259,0xdb321c);
 pipe(head+axis*.998,head-axis*.55,-up,-up,1.26,1.06,0x751e1a);
 pipe(head-axis*.55,head-axis*.63,-up,-up,1.07,.001,0x23191a);
 b.color=FColor::White;
}
void placeGround(FIntPoint key,Builder& b){
 if(!beforePlaces&&key==FIntPoint(-4,1)){gateCourt(b);sinchonPlaza(b);}
}
bool placeTest(){
 int count=0;
 for(const auto& row:SeoulPlaces::sites){
  FIntPoint key(row.tx,row.ty);
  if(!tiles.Contains(key)){
   for(auto& entry:tiles)entry.Value.clear();
   tiles.Empty();
   if(!build(key))return false;
  }
  const auto& t=tiles.FindChecked(key);
  if(!t.blocks.IsValidIndex(row.id))return false;
  const auto& block=t.blocks[row.id];
  if(block.place!=row.model||block.overStreet||(block.hip&&!college(block))||block.poly.Num()!=row.n){
   UE_LOG(LogTemp,Error,TEXT("PLACE_MISMATCH %d_%d %d model=%d hip=%d n=%d"),row.tx,row.ty,row.id,int(block.place),int(block.hip),block.poly.Num());return false;
  }
  UE_LOG(LogTemp,Display,TEXT("PLACE_CHECK %d_%d %d model=%d height=%.2f"),row.tx,row.ty,row.id,int(row.model),block.top-block.datum);
  count++;
  if(block.place==SeoulPlaces::Uplex){
   if(!t.blocks.IsValidIndex(141)||!t.blocks[141].overStreet)return false;
   const auto& upper=t.blocks[141];
   if(FMath::Abs(upper.top-upper.datum-16.)>.02)return false;
  }
 }
 for(const auto& r:SeoulHeights::fixes){
  const FIntPoint key(r.tx,r.ty);
  if(!tiles.Contains(key)){
   for(auto& entry:tiles)entry.Value.clear();
   tiles.Empty();
   if(!build(key))return false;
  }
  const auto& t=tiles.FindChecked(key);
  if(!t.blocks.IsValidIndex(r.id))return false;
  const auto& block=t.blocks[r.id];
  if(block.overStreet||block.special||block.hip||FMath::Abs(block.top-block.datum-r.after)>.016||
     block.reported!=r.levels||(r.before>=3.5&&FMath::Abs(boxRise(P(r.cx,r.cy),r.before)-r.after)>.005)){
   UE_LOG(LogTemp,Error,TEXT("ELEVATION_TEST_FAIL %d_%d %d height=%.2f levels=%d"),r.tx,r.ty,r.id,block.top-block.datum,block.reported);
   return false;
  }
 }
 UE_LOG(LogTemp,Display,TEXT("ELEVATIONS_OK changes=%d"),int(UE_ARRAY_COUNT(SeoulHeights::fixes)));
 if(siteObstacle(mapPin(SeoulPlaces::Gate[1]),2.6)||
    !siteObstacle(inscriptionWall(),.16)||
    !siteObstacle(mapPin(SeoulPlaces::Gate[0]),.16)||
    !siteObstacle(mapPin(SeoulPlaces::Gate[2]),.16)||
    !siteObstacle(mapPin(SeoulPlaces::Periscope[0]),.12)||
    !siteObstacle(mapPin(SeoulPlaces::EaglePoint[0]),.18)||
    siteObstacle(yonseiGate(),3.2))return false;
 for(int i=0;i<=25;i++)if(siteObstacle(mapPin(SeoulPlaces::Gate[1])+P(-.225,.974)*(i-.5),.75))return false;
 UE_LOG(LogTemp,Display,TEXT("PLACE_REVIEW_OK facades=%d gate=1 plazas=2 stone_halls=3"),count);
 return true;
}
