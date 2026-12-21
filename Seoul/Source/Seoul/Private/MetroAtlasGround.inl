Bytes districtMask;
TMap<FIntPoint,int> maskOffsets;
bool districtClear(P p)const{
 if(noDistricts)return false;
 auto key=cell(p);auto offset=maskOffsets.Find(key);
 if(!offset)return false;
 int bit=FMath::FloorToInt(p.X*.5)-key.X*500+500*(FMath::FloorToInt(p.Y*.5)-key.Y*500);
 return bit>=0&&bit<250000&&(districtMask.b[*offset+(bit>>3)]&(1<<(bit&7)));
}
bool readClearing(){
 if(noDistricts)return true;
 auto& f=districtMask;
 if(!f.load(TEXT("Atlas/Clear.bin"))||f.i()!=0x434c5231||f.i()!=762||f.b.Num()!=23818604)return false;
 for(int i=0;i<762;i++){
  int x=f.i(),y=f.i();maskOffsets.Add(FIntPoint(x,y),f.n);f.n+=31250;
 }
 return maskOffsets.Num()==762;
}
void mappedItems(Tile& t,DistrictTile& layer,Builder& b,TArray<FTransform>* batches){
 for(auto q:layer.items){
  P p=q.p,u=q.u,v(u.Y,-u.X);double z=terrain(p);
  if(siteObstacle(p,q.type==7?.18:.32)||!pulseClear(t,p,.18)||courtClearing(p)||t.type(p)==2)continue;
  if(levels.clipsBore({p.X,p.Y},z,q.type==7?3.1:1.25,q.type==7?13.:3.))continue;
  bool dup=false;for(P post:t.posts)if((p-post).SizeSquared()<.27){dup=true;break;}
  if(dup)continue;
  auto piece=[&](int rgb,double a,double d,double base,double w,double depth,double h,int mat=Heritage){
   b.ink(rgb);b.beam(mat,p+u*a+v*d,u,z+base,w,depth,h);
  };
  double radius=.24;
  if(q.type==7){
   // A mapped trunk with no species tag uses a generic deciduous crown.
   batches[0].Emplace(FRotator(0,0,0),pos(p,publicLevel(p)-.047)*100.,V(.84));
   t.boughs.Add(Tile::Bough{p,0,.84});radius=.18;
  }else if(q.type==1||q.type==5){
   bool table=q.type==5;radius=table?1.:.75;
   for(double dx:{-.61,.61}){
    piece(0x3b4444,dx,0,-.145,.089,table?1.55:.52,.25,MetalTint);
    piece(0x535958,dx,table?0.:-.16,.04,.079,.138,table?.74:.89,MetalTint);
    piece(0x333e41,dx,0,.386,.087,table?1.64:.53,.097,MetalTint);
   }
   for(int j=0;j<5;j++)piece(0x986344,0,(j-2)*(table?.13:.102),table?.765:.47,1.79,table?.124:.093,.06);
   if(table){for(double dy:{-.674,.674})piece(0x9d7253,0,dy,.47,1.8,.313,.065);}
   else for(int j=0;j<3;j++)piece(0x996746,0,-.203-j*.014,.611+j*.118,1.79,.077,.103);
  }else if(q.type==2){
   piece(0x425858,0,0,-.09,.49,.48,.89);piece(0x252f30,0,0,.8,.39,.39,.165);
   piece(0x759393,0,0,.965,.53,.51,.079,MetalTint);
  }else if(q.type==3){
   piece(0x9c9c96,0,0,-.12,.47,.41,.95);piece(0x858e8e,0,0,.83,.66,.56,.146,MetalTint);
   piece(0xc8d1ce,0,-.17,.95,.076,.068,.192,MetalTint);piece(0xb4bebe,0,-.075,1.12,.076,.225,.06,MetalTint);
  }else if(q.type==4){
   radius=.68;
   for(int i=-1;i<=1;i++){
    for(double y:{-.32,.32})piece(0x9ea4a4,i*.53,y,-.12,.052,.052,.914,MetalTint);
    piece(0x9ea4a4,i*.53,0,.79,.052,.69,.052,MetalTint);
   }
  }else{
   piece(0x373f45,0,0,-.13,.16,.16,1.02);piece(0xe9bb50,0,0,.73,.168,.168,.088);radius=.1;
  }
  t.posts.Add(p);t.publicFixtures.Emplace(p.X,p.Y,radius);
 }
 b.color=FColor::White;
}
double publicLevel(P p)const{
  P nw(FMath::FloorToDouble(p.X*.1)*10.,FMath::FloorToDouble(p.Y*.1)*10.);
  P f=(p-nw)*.1;
  auto h=[&](double x,double y){P at=nw+P(x,y);return riverFloor(at,terrain(at));};
  return h(0.,0.)*(1.-FMath::Max(f.X,f.Y))+h(10.,10.)*FMath::Min(f.X,f.Y)+FMath::Abs(f.X-f.Y)*(f.X>=f.Y?h(10.,0.):h(0.,10.));
 }
 void districtGround(Tile& t,DistrictTile& layer,Builder& b){
 auto& f=layer.data;
 for(int i=0;i<layer.faces;i++){
  int paving=f.i();b.ink(paving);
  auto vertex=[&](P a){return pos(a,publicLevel(a)+.048);};
  P a=f.point(),d=f.point(),c=f.point();
  V A=vertex(a),D=vertex(d),C=vertex(c);
  auto mid=[&](V a0,V b0){V pt=(a0+b0)*.5;return vertex(P(pt.X,pt.Y));};
  auto split=[&](auto&& self,V r,V s,V h,int depth)->void{
   if(depth>0){
    V m=mid(r,s),n=mid(s,h),o=mid(h,r);
    if(FMath::Max3(FMath::Abs(m.Z-(r.Z+s.Z)*.5),FMath::Abs(n.Z-(s.Z+h.Z)*.5),FMath::Abs(o.Z-(r.Z+h.Z)*.5))>.016){
     self(self,r,m,o,depth-1);self(self,m,s,n,depth-1);self(self,n,h,o,depth-1);self(self,m,n,o,depth-1);return;
    }
   }
   b.tri(paving==0xc0bcb2||paving==0xb8afa4?CivicStone:Heritage,r,s,h);
  };
  if((paving==0xc0bcb2||paving==0xb8afa4)&&redPlaza((a+d+c)/3.))redPaving(b,A,D,C);
  else split(split,A,D,C,2);
 }
 b.color=FColor::White;
 for(const auto& q:layer.arrows){
  // Keep lane-tag arrows where the city has no fitted paint. Never
  // cover a prohibition or draw two heads on the same piece of asphalt.
  bool duplicate=false;
  for(const auto& pair:t.appliedDirections){
   auto delta=pair.Key-q.p;
   if(FMath::Abs(pair.Value|q.u)>.88&&FMath::Abs(delta|q.u)<4.83&&FMath::Abs(cross(delta,q.u))<1.64){
    duplicate=true;break;
   }
  }
  if(duplicate)continue;
  P v(-q.u.Y,q.u.X);
  auto at=[&](double x,double y){P p=q.p+q.u*x+v*y;return pos(p,terrain(p)+.165);};
  auto line=[&](double x,double y,double dx,double dy){
   b.face(Paint,at(x,y),at(x+dx,y),at(x+dx,y+dy),at(x,y+dy),P(0,0),P(1,1),false,true);
  };
  line(-1.93,-.093,1.98,.186);
  if(q.mask&1){line(0,-.093,1.13,.186);b.tri(Paint,at(1.,-.426),at(2.02,0),at(1.,.426));}
  for(int i:{-1,1})if(q.mask&(i<0?2:4)){
   line(-.13,0,.18,i*.609);b.tri(Paint,at(-.415,i*.48),at(-.04,i*1.11),at(.335,i*.48));
  }
 }
 for(const auto& q:layer.pitches){
  P u=q.u,v(-u.Y,u.X);double x=q.len*.461,y=q.w*.45;
  auto line=[&](P a,P d){
   P delta=d-a;double n=delta.Size();if(n<.01)return;
   P side(-delta.Y/n,delta.X/n);side*=q.type==3?.066:.047;
   int steps=FMath::Max(1,FMath::CeilToInt(n/1.43));
   auto at=[&](P p){return pos(p,publicLevel(p)+.093);};
   for(int k=0;k<steps;k++){
    P l=a+delta*(double(k)/steps),r=a+delta*(double(k+1)/steps);
    b.face(Paint,at(l-side),at(r-side),at(r+side),at(l+side),P(0,0),P(1,1),false,true);
   }
  };
  auto segment=[&](double a,double c,double d,double e){line(q.p+u*a+v*c,q.p+u*d+v*e);};
  auto box=[&](double x0,double x1,double w){
   for(double s:{-w,w})segment(x0,s,x1,s);for(double k:{x0,x1})segment(k,-w,k,w);
  };
  box(-x,x,y);segment(0,-y,0,y);
  if(q.type==1||q.type==5){
   box(-x*.57,x*.57,y*.76);segment(-x*.57,0,x*.57,0);
   for(double s:{-y*.76,y*.76})segment(-x,s,x,s);
  }else{
   double r=FMath::Min(x*.182,y*.26);
   for(int k=0;k<32;k++){
    auto pt=[&](int j){return q.p+(cos(j*PI/16.)*u+sin(j*PI/16.)*v)*r;};
    line(pt(k),pt(k+1));
   }
   for(double sign:{-1.,1.}){
    box(x*sign,x*sign*.69,y*(q.type==2?.33:.55));
    if(q.type==3)box(x*sign,x*sign*.892,y*.257);
   }
  }
  t.markedCourts.Add(q.p);
 }
 t.publicFaces=layer.faces;
}
