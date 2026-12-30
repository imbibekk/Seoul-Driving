// Near-field details, in metres. Included in the metropolitan scene.
 bool heritage(){
  Bytes f;if(!f.load(TEXT("Landmarks.bin")))return false;
  P centres[]={P(0,0),P(11086.765,6841.645),P(992.27,2525.45),P(-3242.255,6028.14)};
  for(auto p:centres){
   double z=terrain(p);
   Builder b(pos(p,z));int triangles=f.i();if(triangles<=0||triangles>200000)return false;
   auto point=[&](){P a=f.point();double h=f.f();return pos(a,z+h);};
   for(int j=0;j<triangles;j++){
    uint32 rgb=f.i();V a=point(),c=point(),d=point();
    if(p.X< -3000.)continue;
    if(!priorSurvey&&p.X==0.&&triangles==63304&&j>=61556)continue;
    int mat=(rgb==0x16c98a7||rgb==0x1b9a16d)?TowerGlass:rgb>>24?MetalTint:Heritage;
    if(mat!=TowerGlass&&(p.X!=0.||FMath::Max3(a.Z,c.Z,d.Z)>z+.78))mat=Floodlit;
    if(!originalCorner&&p.X==0.&&a.Y< -201.&&a.Y> -227.&&a.Z<8.1&&(rgb&0xff)>140)mat=PalaceStone;
    b.ink(rgb);b.face(mat,a,c,d,d,P(0,0),P(1,1),true);
   }
   if(p.X< -3000.)towerModel(b);
   if(!priorSurvey&&p.X==0.&&(triangles!=63304||!buildSquare(b)))return false;
   b.finish(owner);
  }
  return f.n==f.b.Num();
 }
 bool readShops(Tile& t,FIntPoint key){
  Bytes f;if(!f.load(FString::Printf(TEXT("Frontages/%d_%d.bin"),key.X,key.Y)))return false;
  int n=f.i(),st=f.i();if(n<0||n>50000||st<0||st>2000)return false;
  auto letters=[&](Sign& s){
   int count=f.get<uint8>();if(count>14)return false;
   for(int j=0;j<count;j++){int ch=f.get<uint16>();if(ch>=4096)return false;s.ids.Add(ch);}
   return true;
  };
  for(int i=0;i<n;i++){
   int block=f.i();if(!t.blocks.IsValidIndex(block))return false;
   Sign s;s.p=f.point();s.axis=f.point();s.width=f.f();s.level=f.get<uint8>();s.type=f.get<uint8>();
   if(namsanActive)if(const auto* recess=StreetRecess::at(key,block)){
    s.p=recess->transform(s.p);
    const auto facing=recess->vector(s.axis);
    s.width*=facing.Size();s.axis=facing.GetSafeNormal();
   }
   s.parcel=block;s.top=t.blocks[block].top;if(s.level==1)t.blocks[block].retail=true;
   if(s.width<.6||s.width>10||s.level<1||s.level>7||s.type>=17||!letters(s))return false;
   // An overhead station has its own upper facade. It has no shop
   // frontage or ground-level lintel on the road below it.
   if(t.blocks[block].tech||t.blocks[block].place!=SeoulPlaces::Generic||t.blocks[block].overStreet||t.blocks[block].underGarage||t.blocks[block].onRailDeck)continue;
   if(t.blocks[block].coveredAccess&&s.level==1&&
      SeoulRoads::Venezia::frontage({s.p.X,s.p.Y},{s.axis.X,s.axis.Y},s.width,namsanActive))continue;
   auto* room=t.blocks[block].coffee;
   if(room&&room->sign==i){
    if(s.level!=1||s.type!=1||(room->origin()-s.p).Size()>.012)return false;
    s.coffee=room;
   }
   if((room||t.blocks[block].districtModel<0)&&!t.blocks[block].special&&!t.blocks[block].palace){
    auto& building=t.blocks[block];building.highestSign=FMath::Max(building.highestSign,uint8(s.level));
    t.signs.Add(MoveTemp(s));
   }
  }
  for(auto& sign:t.signs){
   if(sign.coffee||!sign.level)continue;
   const auto& building=t.blocks[sign.parcel];
   double curb=publicLevel(sign.p+P(sign.axis.Y,-sign.axis.X)*.164);
   sign.fit=Front::store(building.skin,building.datum,building.top,building.reported,
    building.usage==1||building.usage==2,sign.level,curb,building.highestSign);
  }
  for(int i=0;i<st;i++){
   Sign s;s.p=f.point();s.type=f.get<uint8>();s.level=0;
   if(!letters(s))return false;
   t.signs.Add(MoveTemp(s));
  }
  return f.n==f.b.Num();
 }
 static void letter(Builder& b,P at,P u,double z,double w,double h,int code){
  P l=at-u*(w*.5),r=at+u*(w*.5);
  double x=(code%64)/64.,y=(code/64)/64.;
  b.face(Hangul,pos(l,z),pos(r,z),pos(r,z+h),pos(l,z+h),P(x+.01549,y+.01549),P(x+.00012,y+.00012));
 }
 static void words(Builder& b,const Sign& s,P centre,P u,double z,double width,double height,uint32 color,bool vertical=false){
  int n=s.ids.Num();if(!n)return;
  double pitch=vertical?FMath::Min(width,height/n):FMath::Min(height,width/n);
  double h=FMath::Min(height,pitch*1.18);
  b.ink(color);
  for(int i=0;i<n;i++){
   double dx=vertical?0:((n-1)*.5-i)*pitch;
   double dz=vertical?height*.5+((n-1)*.5-i)*pitch-pitch*.48:(height-h)*.5;
   letter(b,centre+u*dx,u,z+dz,pitch,vertical?pitch:h,s.ids[i]);
  }
 }
 void storefront(Builder& b,const Sign& s,const Tile& t,P eye){
  P u=s.axis,v(u.Y,-u.X),p=s.p;double w=s.width;
  double base=publicLevel(p+v*.164),z=s.fit.sill;
  double height=s.fit.ceiling-z;if(!s.fit.fits())return;
  const auto& facadeOwner=t.blocks[s.parcel];
  auto finish=Front::finish(facadeOwner.yearStamp,facadeOwner.structure);
  const bool nearShop=(p-eye).SizeSquared()<69.*69.;
  uint32 palette[]={0xa33524,0x203e36,0x222731,0x14569a,0x09885e,0x256078,0x13416c,0x252629,0x79485c,0x233e68,0xa13c1f,0x3c4042,0x3b4674,0x492f26,0xc9531c,0x373448,0x1b5564};
  int seed=FMath::Abs(FMath::FloorToInt(p.X*23.+p.Y*7.));
  uint32 bg=palette[s.type];bool paper=(seed%5==1||s.type==5||s.type==4);
  uint32 fg=paper?bg:seed%9==0?0xffc562:0xfff5df;
  if(paper)bg=0xe9e7de;
  if(!paper&&seed%5==2)bg=0x202426;
  double band=FMath::Min(s.level==1?.81:1.03,height*.36);
  double head=z+height-band;
  auto trim=[&](int mat,uint32 paint,double x,double dep,double low,double wide,double deep,double tall){
   b.ink(paint);b.beam(mat,p+u*x+v*dep,u,low,wide,deep,tall);
  };
  if(s.level==1&&height>2.35){
   double bottom=FMath::Min3(base,publicLevel(p+v*.16+u*w*.5),publicLevel(p+v*.16-u*w*.5))-.15;
   P a=p-u*w*.5+v*.05,d=p+u*w*.5+v*.05;
   // Link each bay to one of the original retail interiors by its registry category.
   const int looks[]={2,1,8,0,4,4,4,3,3,8,8,8,6,2,0,1,4};
   int id=looks[s.type];
   if(s.type==0&&seed%2)id=5;
   if(s.type==1&&seed%2)id=7;
   if(s.type==2)id=(seed%2)?3:8;
   if(s.type==8)id=seed%2?1:3;
   bool display=s.type!=5&&s.type!=6&&s.type!=10&&s.type!=15&&s.type!=16;
   b.axis(u,seed%10);
   if(display)b.color.B=uint8(FMath::RoundToInt(id*25.5));
   b.face(display?Displays:Retail,pos(a,bottom),pos(d,bottom),pos(d,head),pos(a,head),P(0,1),P(1,0));
   if(display&&w>=3.){
    b.color=FColor::White;
    b.beam(PanelGlass,p+v*.151,u,base+.17,w-.13,.014,head-base-.24);
   }
   trim(Heritage,0x353942,0,.125,bottom,w,.19,.37);
   int bays=FMath::Clamp(int(w/1.22),2,8);
   for(int i=0;i<=bays;i++){
    double x=w*(double(i)/bays-.5);
    trim(MetalTint,0x494e51,x,.112,bottom,.072,.135,head-bottom);
   }
   trim(MetalTint,0x555b59,0,.10,head-.39,w,.13,.055);
   double door=w*(seed%2?-.5+.2/bays:.5-.2/bays);
   double pavement=publicLevel(p+u*door+v*.26);
   if(nearShop&&head-pavement>1.95&&w>=2.42){
    double leaf=FMath::Min(1.29,w/bays),mid=w*(seed%2?-.5+.5/bays:.5-.5/bays);
    trim(MetalTint,finish.edge,mid,.254,pavement+.057,leaf,.131,.053);
    trim(MetalTint,0x33383b,mid,.249,pavement+.109,leaf,.026,.118);
    trim(MetalTint,0x9c9e9d,mid,.246,head-.394,leaf,.05,.056);
    for(int side:{-1,1}){
     double x=mid+side*(leaf*.5-.027);
     trim(MetalTint,0x393f41,x,.207,pavement+.077,.05,.1,head-pavement-.417);
     trim(MetalTint,0xbfc0ba,x+.011,.26,pavement+.078,.008,.012,head-pavement-.421);
    }
   }
   if(head-pavement>1.69)trim(MetalTint,0xaaa998,door,.265,pavement+.77,.036,.058,.63);
   if(w>3.8){
    trim(Heritage,0xeee7d6,door,.206,base+1.49,.22,.021,.28);
    trim(Heritage,0x393c45,door,.226,base+1.64,.17,.016,.022);
    trim(Heritage,0x393c45,door,.226,base+1.58,.13,.016,.018);
   }
   if((seed%4==0||s.type==1)&&head-base>2.51&&canProject(t,s,0,w,1.12,head-.43,head)){
    double drop=.28;
    P a0=p-u*w*.5+v*.18,a1=p+u*w*.5+v*.18;
    b.ink(paper?fg:bg);
    b.face(Heritage,pos(a0+v*.86,head-drop),pos(a1+v*.86,head-drop),pos(a1,head),pos(a0,head));
    trim(Heritage,paper?fg:bg,0,1.02,head-.43,w,.07,.16);
    trim(Acrylic,0xe7cfa2,0,1.06,head-.391,w,.03,.027);
    if(nearShop)awningEdges(b,p,u,v,w,head,paper?fg:bg);
   }
  }
  trim(Acrylic,bg,0,.131,head,w,.235,band);
  if(nearShop)boxLetters(b,s,u,v,head,band,fg,finish);
  trim(MetalTint,0x363b3b,0,.15,head+band-.032,w,.265,.045);
  words(b,s,p+v*.265,u,head+.065,w*.90,band-.125,fg);
  if((s.level==1&&seed%5==0&&s.top>base+6.7)||(s.level==2&&seed%3==0)){
   P at=p+u*(w*.5-.34)+v*.76;
   double lo=base+3.75,dh=FMath::Min(3.8,s.top-lo-.1);
   if(dh>1.2&&canProject(t,s,w*.5-.34,.28,1.12,lo,lo+dh)){
    trim(Heritage,0x34373a,w*.5-.34,.38,lo+.09,.106,.84,.091);
    trim(Heritage,0x34373a,w*.5-.34,.38,lo+dh-.18,.106,.84,.091);
    b.ink(bg);b.beam(Acrylic,at,v,lo,.63,.2,dh);
    trim(MetalTint,finish.edge,w*.5-.34,1.084,lo,.214,.025,dh);
    for(double side:{-1.,1.})words(b,s,at-u*(side*.118),v*side,lo+.06,.55,dh-.12,fg,true);
   }
  }
  b.color=FColor::White;
 }
 void shelter(Builder& b,const Sign& s,const Tile& t){
  double best=23.;P u(1,0),mid=s.p;double width=0;
  for(auto& road:t.roads){
   if(road.foot||road.w<2.2)continue;
   P d=road.b-road.a,c=road.a+d*project(s.p,road.a,d);
   double r=(c-s.p).Size();if(r<best){best=r;mid=c;u=d.GetSafeNormal();width=road.w;}
  }
  if(!width)return;
  P v(u.Y,-u.X);if(((mid-s.p)|v)<0){u=-u;v=-v;}
  P p=mid-v*(width+1.43);double z=terrain(p)+.12;
  auto* observed=stopLookup.Find(stopKey(s.p));
  bool island=observed&&stopStats[*observed].median;
  // A bus assignment changes boarding behaviour, never the location of
  // the concrete island. Keep the collision surface identical in all runs.
  if(service>=0&&!island){
   const auto& l=lines[service];
   for(double along:{l.a,l.b}){
    P entry=l.landing(along);
    bool selected=observed?stopStats[*observed].node==(along==l.a?l.from:l.to):(entry-s.p).Size()<8.;
    if(selected&&(entry-s.p).Size()<13.){
     u=-l.axis(along);v=P(-u.Y,u.X);
     p=entry+u*2.19-v*1.39;z=terrain(p)+.12;break;
    }
   }
  }
  const BusSurvey* facility=nullptr;
  double tolerance=12.;FIntPoint hashKey=sampleBin(s.p);
  if(nativeSites)for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
   if(auto* list=surveyedStops.Find(hashKey+FIntPoint(i,j)))for(const auto& obs:*list){
    P d=obs.p-s.p;
    if(d.Size()>=tolerance||FMath::Abs(d|v)>4.5)continue;
    tolerance=d.Size();facility=&obs;
   }
  }
  if(island){
   const auto* fit=platformFits.Find(stopStats[*observed].node);
   if(fit){
    const int stopNode=stopStats[*observed].node;
    const bool westbound=samilActive&&(stopNode==100000385||stopNode==100000387);
    u=!westbound&&(fit->axis|u)<0.?-fit->axis:fit->axis;v=P(u.Y,-u.X);
    p=fit->point-v*.58;
   }
   buildIsland(b,p,u,v,fit?fit->along:8.5,fit?fit->across:1.53);
   z=terrain(p)+.29;
  }
  if(facility)++checkedShelters;
  bool covered=facility&&facility->roof?facility->roof>0:s.type!=0;
  bool seat=facility&&facility->bench?facility->bench>0:covered;
  double w=covered?4.65:1.35;
  auto part=[&](uint32 rgb,double x,double y,double h,double a,double d,double rise){
   b.ink(rgb);b.beam(Heritage,p+u*x+v*y,u,z+h,a,d,rise);};
  for(double side:{-.45,.45})part(0x384553,w*side,0,-.22,.096,.093,3.04);
  if(covered){
   part(0x324355,0,.25,2.61,w+.24,1.7,.155);
   part(0xacc5cd,0,.35,2.77,w,1.2,.042);
   if(facility&&facility->lit>0)b.beam(Light,p+v*.53,u,z+2.58,3.65,.13,.04);
   b.color=FColor::White;b.beam(PanelGlass,p-v*.05,u,z+.22,w-.19,.052,2.19);
  }
  if(seat){
   double offset=covered?0.:1.78,widthSeat=covered?3.55:1.76;
   part(0x8c6953,offset,.14,.43,widthSeat,.45,.09);
   for(double x:{-.38,.38})part(0x424345,offset+x*widthSeat,.14,-.07,.14,.35,.5);
  }
  if(facility&&facility->tactile>0)for(int n=-2;n<=2;n++)part(0xe9b749,n*.303,1.07,.026,.296,.308,.019);
  part(0x14619c,0,.13,2.29,w,.18,.43);
  words(b,s,p+v*.237,u,z+2.325,w*.9,.33,0xfcfdf7);
  part(0xe8ebe2,.31*w,.15,.88,.47,.08,1.15);
  timetables(b,s,p,u,v,z,covered,w,island);
  for(int k=0;k<15;k++)part(k%3?0x273645:0x279674,.31*w,.203,.98+k*.061,.36,.02,k%3?.014:.04);
  b.color=FColor::White;
 }
#include "MetroArchitecture.inl"
#include "MetroUnderstorey.inl"
 P focus=P(1.e7,1.e7);UProceduralMeshComponent* shops=nullptr;
 #include "MetroFlotsam.inl"
 void details(P p){
  if((focus-p).SizeSquared()<38.*38.&&groundStage==growthStage())return;
  localStops.Reset();focus=p;detailsDrawn=0;wellsDrawn=0;foundScraps=0;meterBoxes=intakes=0;verandas=compressors=0;localPoles=localSpans=localDrops=localLamps=0;
  if(shops){shops->ClearAllMeshSections();shops->DestroyComponent();shops=nullptr;}
  Builder b(pos(p,0));int count=0;
  // A facade 20 m from the car can be 58 m from the last refresh.
  // Spend the finite trim budget near the player before fitting distant blocks.
  struct CandidateWall{const Block* block;double distance;};
  TArray<CandidateWall> nearbyWalls;
  for(auto& item:tiles){
   auto& t=item.Value;
   if((t.origin+P(500,500)-p).GetAbsMax()>820)continue;
   scraps(b,t,p);treeGrilles(b,t,p);
   for(const auto& plaque:t.plates)numberPlate(b,plaque,p);
   for(const auto& pole:t.alley)alleyDetail(b,pole,p);
   for(const auto& block:t.blocks)if((block.lo-P(165,165)).X<=p.X&&block.hi.X+165>=p.X&&block.lo.Y-165<=p.Y&&block.hi.Y+165>=p.Y){
    P closest(FMath::Clamp(p.X,block.lo.X,block.hi.X),FMath::Clamp(p.Y,block.lo.Y,block.hi.Y));
    nearbyWalls.Add({&block,(closest-p).SizeSquared()});
   }
   if(oldPaint)for(const auto& road:t.roads)grates(b,road,p);
   for(auto& s:t.signs){
    if((s.p-p).SizeSquared()>182.*182.)continue;
    if(s.coffee)coffeeRoom(b,*s.coffee,s);else if(s.level)storefront(b,s,t,p);else shelter(b,s,t);
    if(s.level==1&&(s.coffee||s.fit.fits()))shopKit(b,s,p);
    count++;
   }
  }
  nearbyWalls.Sort([](const CandidateWall& a,const CandidateWall& c){return a.distance<c.distance;});
  for(const auto& candidate:nearbyWalls)fittings(b,*candidate.block,p);
  approachDetail(b,p);
  understorey(b,p);
  if(count||b.parts[Heritage].ProcVertexBuffer.Num()||approachEdges.Num()||approachCount[2])shops=b.finish(owner);
  if(checking)UE_LOG(LogTemp,Display,TEXT("STREET_DETAIL %d"),count);
 }
 bool roadNames(const Tile& t,Builder& b,FIntPoint key){
  Bytes f;if(!f.load(FString::Printf(TEXT("Names/%d_%d.bin"),key.X,key.Y)))return false;
  int n=f.i();if(n<0||n>3000)return false;
  for(int i=0;i<n;i++){
   P origin=f.point(),dir=f.point();double width=f.f();int count=f.get<uint8>();
   if(count<1||count>15||width>37||width<5)return false;
   Sign name;
   for(int a=0;a<count;a++)name.ids.Add(f.get<uint16>());
   P u(dir.Y,-dir.X);P post=origin-u*(width*.5+.38);
   if(postedNear(t,post,dir))continue;
   // The former dead ends each carried a generated road-name post.
   // Those exact spans now descend to signed portals below street level.
   if(seoripulActive&&i==6&&key.Y==9&&((key.X==1&&(origin-P(1836.4,9467.1)).Size()<.18)||
      (key.X==2&&(origin-P(2230.5,9326.5)).Size()<.18)))continue;
   double z=terrain(post),w=FMath::Clamp(.37*count+.52,2.14,4.75);
   bool overhead=width>=9.4;
   double h=overhead?5.42:3.88;
   P centre=post+u*(w*.5+(overhead?.96:.06));
   b.ink(0x545d62);b.beam(MetalTint,post,u,z-.2,.129,.129,h+.88);
   b.beam(MetalTint,post,u,z,.236,.236,.53);
   b.beam(MetalTint,(post+centre)*.5+u*.26,u,z+h+.62,(post-centre).Size()+.65,.112,.121);
   b.beam(MetalTint,centre,u,z+h-.03,w+.09,.127,.703);
   b.ink(0xf2f6ef);b.beam(Heritage,centre-dir*.065,u,z+h,w+.04,.052,.643);
   b.ink(0x064e91);b.beam(Acrylic,centre-dir*.10,u,z+h+.024,w,.043,.594);
   words(b,name,centre-dir*.134,u,z+h+.091,w-.32,.47,0xf4f8f9);
   b.color=FColor::White;
   if(overhead&&oldPaint){
    P at=centre-dir*5.+u*.36;
    auto paint=[&](double a,double l){
     P q=at+dir*a+u*l;return pos(q,terrain(q)+.173);
    };
    b.face(Paint,paint(-2.,.105),paint(-2.,-.105),paint(.5,-.105),paint(.5,.105),P(0,0),P(1,1),false,true);
    b.tri(Paint,paint(1.99,0),paint(.37,-.51),paint(.37,.51));
   }
  }
  return f.n==f.b.Num();
 }
