// The junction survey overrides *parts* of OSM ways, never the whole way.
// Physics, traffic and the visible road all read the same cross sections.
struct SectionRange {int road,first,last;};
TArray<SectionRange> fittedParts;
FIntPoint fittedTile=FIntPoint(MAX_int32,MAX_int32);
P measuredZebra=P::ZeroVector;
double paintLimits[6]{};
bool readSections(){
 if(oldPaint||priorSurvey)return true;
 Bytes f;
 if(!f.load(TEXT("Footways/Sajik.bin"))||f.i()!=0x53504B31)return false;
 int parts=f.i(),east=f.i(),south=f.i();fittedTile=FIntPoint(east,south);
 P crossing=f.point();measuredZebra=crossing;
 if(parts!=4||crossing.ContainsNaN())return false;
 for(int i=0;i<6;i++){
  paintLimits[i]=f.f();
  if(!FMath::IsFinite(paintLimits[i])||(i&&paintLimits[i]<=paintLimits[i-1]))return false;
 }
 auto& fit=network.survey;
 for(int i=0;i<parts;i++){
  SectionRange range{f.i(),f.i(),f.i()};
  if(range.road<0||range.first<1||range.last<range.first)return false;
  fittedParts.Add(range);fit.ways.push_back(f.get<uint64>());
 }
 int n=f.i();if(n<2||n>1000||f.n+24*n!=f.b.Num())return false;
 for(int i=0;i<n;i++){
  SeoulRoads::Section row{f.f(),f.f(),f.f(),f.f(),f.f(),f.f()};
  if(!FMath::IsFinite(row.x+row.north+row.divider+row.south+row.westCount+row.eastCount)||
     (i&&row.x<=fit.rows.back().x)||row.north>=row.divider||row.south<=row.divider||
     row.westCount<3.||row.eastCount<3.||row.westCount>5.||row.eastCount>5.)return false;
  fit.rows.push_back(row);
 }
 return fit.rows.front().x<paintLimits[0]&&fit.rows.back().x>paintLimits[5]&&
        paintLimits[1]<crossing.X&&crossing.X<paintLimits[2];
}
bool fittedSegment(FIntPoint key,int index,int segment)const{
 if(key==fittedTile)for(auto range:fittedParts)
  if(index==range.road&&segment>=range.first&&segment<=range.last)return true;
 return false;
}
void fittedStreet(Tile& t,Builder& b,FIntPoint key){
 if(key!=fittedTile)return;
 auto& rows=network.survey.rows;
 PaintPlan design;
 auto lift=[&](P p,double height){return pos(p,terrain(p)+height);};
 for(int i=1;i<int(rows.size());i++){
  auto& a=rows[i-1];auto& c=rows[i];
  double middle=(a.x+c.x)*.5;
  int span=-1;
  for(int k=0;k<6;k+=2)if(middle>=paintLimits[k]&&middle<paintLimits[k+1])span=k;
  for(bool east:{false,true}){
   auto& l=east?a:c;auto& r=east?c:a;
   double sense=east?1.:-1.,s0=sense*l.x,s1=sense*r.x;
   P run=span<0?P(0,0):P(sense*paintLimits[span+int(!east)],sense*paintLimits[span+int(east)]);
   auto point=[&](const SeoulRoads::Section& row,double u){return P(row.x,FMath::Lerp(row.divider,row.outside(east),u));};
   P from=point(l,.5),to=point(r,.5);
   double half=.25*(FMath::Abs(l.outside(east)-l.divider)+FMath::Abs(r.outside(east)-r.divider));
   t.roads.Add({from,to,half,terrain(from),terrain(to),false,false,true,FMath::RoundToInt(.5*(l.count(east)+r.count(east))),middle< -240.46?50:40});
   // Use the right edge of the material's lane grid. Vary U/V at each end
   // independently for the tapers. There is no drain or curb in the middle.
   auto lateral=[&](const SeoulRoads::Section& row,double f){return 9.6-3.2*row.count(east)*(1.-f);};
   auto& vertices=b.parts[Boulevard].ProcVertexBuffer;
   for(int k=0;k<10;k++){
    double f=k*.1,h=(k+1)*.1;int start=vertices.Num();
    applyLane(b,lift(point(l,f),.133),lift(point(r,f),.133),lift(point(r,h),.133),lift(point(l,h),.133),
              s0,s1,lateral(l,f),lateral(l,h),run,design,19.2,6,true,true,false);
    if(vertices.Num()!=start+4)continue;
    vertices[start+1].UV0.Y=lateral(r,f);
    vertices[start+2].UV0.Y=lateral(r,h);
    for(int j=start;j<start+4;j++)vertices[j].Color.B=k?128:255;
   }
   if(span<0)continue;
   auto edge=[&](const SeoulRoads::Section& row,double d,double z){return lift(point(row,1.)+P(0,d*sense),z);};
   b.face(Concrete,edge(l,0.,.21),edge(r,0.,.21),edge(r,.21,.21),edge(l,.21,.21),P(s0,0),P(s1,.21),false,true);
   b.face(Concrete,edge(l,0.,.21),edge(l,0.,.07),edge(r,0.,.07),edge(r,0.,.21));
   // Stop bars at the measured incoming lane ends, away from the zebra.
   if(FMath::Abs(s1-run.Y)<.025&&!(span==4&&east)){
    for(int j=0;j<6;j++){
     P p=point(r,.018+j*.16),q=point(r,.018+(j+1)*.16),offset(.38*sense,0.);
     b.face(Paint,lift(p-offset,.16),lift(p,.16),lift(q,.16),lift(q-offset,.16),P(0,0),P(1,1),false,true);
    }
   }
  }
  if(span>=0){
   P p(a.x,a.divider),q(c.x,c.divider),side(0.,.085);
   b.face(Gold,lift(p-side,.161),lift(q-side,.161),lift(q+side,.161),lift(p+side,.161),P(0,0),P(1,1),false,true);
  }
 }
}

// The four independent bit planes share the original 12 m tile apron. They
// do not change terrain, water or the clearance channel used by other systems.
struct FootwayTile {
 struct PaintEdge{P a,b;int style;};
 TArray<PaintEdge> edges;
 TArray<FColor> cover;
 int highestPin=-1;
 bool read(FIntPoint key,DistrictTile& layer){
  Bytes f;
  if(!f.load(FString::Printf(TEXT("Footways/Surface/%d_%d.bin"),key.X,key.Y),true)||f.i()!=0x46535732)return false;
  int n=f.i(),m=f.i();
  constexpr int plane=131072;
  if(n<0||n>20000||m<0||m>50000||f.b.Num()!=12+28*n+20*m+plane*4)return false;
  for(int i=0;i<n;i++){
   int id=f.i();
   DistrictTile::Mark mark{f.point(),f.point(),f.f(),f.f()};
   if(id<0||mark.p.ContainsNaN()||mark.u.ContainsNaN()||FMath::Abs(mark.u.SizeSquared()-1.)>.001||
      !((mark.length==0.&&mark.width==0.)||(mark.length>0.&&mark.length<100.&&mark.width>0.&&mark.width<60.)))return false;
   highestPin=FMath::Max(highestPin,id);
   layer.marks.Add(id,mark);
  }
  for(int i=0;i<m;i++){
   PaintEdge line{f.point(),f.point(),f.i()};
   if(line.a.ContainsNaN()||line.b.ContainsNaN()||(line.b-line.a).Size()>2.56||line.style<1||line.style>4)return false;
   edges.Add(line);
  }
  const auto* src=f.b.GetData()+f.n;
  cover.SetNumZeroed(1024*1024);
  for(int i=0;i<plane;i++){
   uint8 exclude=src[i],paved=src[plane+i],stone=src[plane*2+i],asphalt=src[plane*3+i];
   if(exclude|paved|stone|asphalt)for(int bit=0;bit<8;bit++){
    int mask=1<<bit;
    cover[i*8+bit]=FColor(paved&mask?255:0,stone&mask?255:0,exclude&mask?255:0,asphalt&mask?255:0);
   }
  }
  return true;
 }
 bool vehicleArea(P local)const{
  if(cover.IsEmpty())return false;
  int x=FMath::FloorToInt(local.X)+12,y=FMath::FloorToInt(local.Y)+12;
  return x>=0&&y>=0&&x<1024&&y<1024&&cover[x+y*1024].A!=0;
 }
 bool attach(UMaterialInstanceDynamic* mat)const{
  if(cover.IsEmpty())return true;
  auto* tex=UTexture2D::CreateTransient(1024,1024,PF_B8G8R8A8,NAME_None,
            TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(cover.GetData()),4*cover.Num()));
  if(!tex)return false;
  tex->SRGB=false;tex->NeverStream=true;tex->Filter=TF_Bilinear;
  tex->AddressX=TA_Clamp;tex->AddressY=TA_Clamp;tex->UpdateResource();
  mat->SetTextureParameterValue(TEXT("Sidewalks"),tex);
  mat->SetScalarParameterValue(TEXT("HasSidewalks"),1.f);
  return true;
 }
};
void dividerPaint(Builder& b,const FootwayTile& data){
 auto at=[&](P p){return pos(p,terrain(p)+.158);};
 for(const auto& line:data.edges){
  P u=(line.b-line.a).GetSafeNormal(),v(-u.Y,u.X),side=v*(line.style==4?.06:.08);
  int n=line.style==3?2:1;
  for(int j=0;j<n;j++){
   P shift=v*((j-.5*(n-1))*.31);
   P p=line.a+shift-u*.012,q=line.b+shift+u*.012;
   b.face(Gold,at(p-side),at(q-side),at(q+side),at(p+side),P(0.,0.),P(1.,1.),false,true);
  }
 }
}
