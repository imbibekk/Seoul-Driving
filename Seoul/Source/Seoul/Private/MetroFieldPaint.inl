// Surface inventories by streamed road fragment. Paint is clipped to the very
// same triangles as the road, including camber, tapers and the surveyed square.
// Export the actual glyph triangles for the offline review. A tile seam
// can straddle two meshes. Deduplicate the shared collar by polygon union
// in pilot_bus_paint.py before assessing the fraction of each glyph shown.
struct PaintSample {int32 id,glyph;float uv[6];};
TArray<PaintSample> paintCapture;
bool busMarkReview=false;
bool inspectBusWords(){
 busMarkReview=true;
 static_assert(sizeof(PaintSample)==32);
 int inspected=0;
 TSet<FIntPoint> work=streetSheets;
 for(const auto& r:BusStencil::rows)work.Add(FIntPoint(r.tx,r.ty));
 for(auto key:work){
  for(auto& entry:tiles)entry.Value.clear();
  tiles.Empty();
  if(!build(key))return false;
  inspected+=tiles.FindChecked(key).paintLabels;
 }
 auto path=FPaths::ProjectSavedDir()/TEXT("StreetWords.bin");
 if(!paintCapture.Num()||!FFileHelper::SaveArrayToFile(
   TArrayView<const uint8>(reinterpret_cast<const uint8*>(paintCapture.GetData()),paintCapture.Num()*sizeof(PaintSample)),*path))return false;
 UE_LOG(LogTemp,Display,TEXT("BUS_MARK_OK probe=%d tiles=%d seen=%d triangles=%d"),int(BusStencil::probe),work.Num(),inspected,paintCapture.Num());
 return true;
}
struct FieldLetter {int id=0,kind=0;bool continuation=false;Sign word;double length=0.;};
struct FieldStripe {int source;P a,b;float trace,claim;int type,style,boundary;bool restored=false;};
// Bind each municipal record to a surveyed mesh in one tile. An ordinal
// links the generated stencil to the original KGD2002 record in Markings.csv.
struct DirectedPaint {int mesh,row,mask;P centre,axis;double length;};
TMap<FIntPoint,TArray<DirectedPaint>> directionTiles;
TArray<uint8> fittedMarks;
TArray<uint8> stripeStatus;
// The current sheet has active IDs and attributes but no polyline coordinates.
// A validated index selects individual segments from the archived geometry.
bool readStripeStatus(){
 if(oldPaint||priorSurvey)return true;
 Bytes raw;
 if(!raw.load(TEXT("PilotStripes.bin"))||raw.b.Num()<8||raw.i()!=0x314e494c)return false;
 const int n=raw.i();
 if(n<=0||n>2000000||n!=raw.b.Num()-8)return false;
 stripeStatus.Reset(n);
 for(int i=0;i<n;i++){
  const auto status=raw.get<uint8>();
  if(status>7)return false;
  stripeStatus.Add(status);
 }
 return true;
}
bool readDirections(){
 if(oldPaint||priorSurvey)return true;
 Bytes raw;
 if(!raw.load(TEXT("PilotArrows.bin"))||raw.b.Num()<8||raw.i()!=0x31574f52)return false;
 int count=raw.i();
 if(count<=0||count>350000||raw.b.Num()!=8+40*count)return false;
 if(pilotSpace)fittedMarks.Init(0,count);
 for(int j=0;j<count;j++){
  int x=raw.i(),y=raw.i();
  DirectedPaint r{raw.i(),raw.i(),raw.i(),raw.point(),raw.point(),raw.f()};
  if(r.row!=j||r.mesh<0||r.mesh>100000||!SeoulMark::valid(r.mask)||
     x< -60||x>60||y< -60||y>60||!(r.length>=4.&&r.length<=5.)||
     !(FMath::Abs(r.axis.SizeSquared()-1.)<.001)||
     !((r.centre-P(x*1000.+500.,y*1000.+500.)).GetAbsMax()<=513.))return false;
  directionTiles.FindOrAdd(FIntPoint(x,y)).Add(r);
 }
 UE_LOG(LogTemp,Display,TEXT("PILOT_DIRECTIONS %d sheets %d"),count,directionTiles.Num());
 return raw.n==raw.b.Num();
}
struct FieldPiece {TArray<DirectedPaint> directions;TArray<FieldLetter> inscriptions;TArray<FieldStripe> paths;};
struct FieldSheet {TMap<int,FieldPiece> pieces;TArray<FieldLetter> signs;};
TSet<FIntPoint> streetSheets;
bool loadFieldIndex(){
 if(!readDirections()||!readStripeStatus())return false;
 Bytes idx;
 if(!idx.load(TEXT("Field/Streets.bin"),true)||idx.i()!=0x53545232)return false;
 int n=idx.i();if(n<1||n>900||idx.b.Num()!=8+n*8)return false;
 for(int i=0;i<n;i++){int x=idx.i(),y=idx.i();streetSheets.Add(FIntPoint(x,y));}
 return streetSheets.Num()==n;
}
bool sheetFor(FIntPoint key,int pieces,FieldSheet& sheet){
 if(oldPaint||priorSurvey)return true;
 if(const auto* arrowList=directionTiles.Find(key))for(auto& row:*arrowList){
  if(row.mesh>=pieces)return false;
  sheet.pieces.FindOrAdd(row.mesh).directions.Add(row);
 }
 // The 2026 northbound Gwanghwamun view shows a fifth, right-only
 // marking. Do not give this field observation a municipal record id.
 if(key==FIntPoint(0,-1)&&pieces>342&&sheet.pieces.Contains(342)){
  auto& glyphs=sheet.pieces.FindChecked(342).directions;
  const P centre(25.543,-89.63);
  if(!glyphs.ContainsByPredicate([&](const DirectedPaint& r){return (r.centre-centre).Size()<1.65;}))
   glyphs.Add({342,-1,4,centre,P(-.02719,-.99963),5.});
 }
 for(const auto& r:BusStencil::rows){
  if(r.action<1||r.tx!=key.X||r.ty!=key.Y)continue;
  if(r.mesh<0||r.mesh>=pieces||r.n<1||r.n>8)return false;
  auto& m=sheet.pieces.FindOrAdd(r.mesh).inscriptions.AddDefaulted_GetRef();
  m.continuation=r.action==2;m.kind=r.kind;m.id=r.id;m.word.p=P(r.x,r.y);m.word.axis=P(r.ax,r.ay);m.word.width=r.w;m.length=r.h;
  for(int k=0;k<r.n;k++)m.word.ids.Add(r.codes[k]);
 }
 if(!streetSheets.Contains(key))return true;
 Bytes f;
 if(!f.load(FString::Printf(TEXT("Field/Streets/%d_%d.bin"),key.X,key.Y),true)||f.i()!=0x4d524b32)return false;
 int n=f.i(),plateCount=f.i(),edges=f.i();
 if(n<0||plateCount<0||edges<0||n>10000||plateCount>1000||edges>100000)return false;
 for(int j=0;j<n+plateCount;j++){
  int id=f.i();if(id<0||id>=pieces)return false;
  auto& m=j<n?sheet.pieces.FindOrAdd(id).inscriptions.AddDefaulted_GetRef():sheet.signs.AddDefaulted_GetRef();
  m.id=f.i();m.word.p=f.point();m.word.axis=f.point();m.word.width=f.f();m.length=f.f();m.kind=f.i();
  if(!fieldWords(f,m.word,f.get<uint8>())||FMath::Abs(m.word.axis.SizeSquared()-1.)>.001||
     m.word.width<.6||m.word.width>22.||m.length<-.3||m.length>6.||m.kind<0||m.kind>110)return false;
 }
 for(const auto& r:BusStencil::rows){
  if(r.action>=0||r.tx!=key.X||r.ty!=key.Y)continue;
  auto* piece=sheet.pieces.Find(r.mesh);
  if(!piece||piece->inscriptions.RemoveAll([&](const FieldLetter& m){return m.id==r.id;})!=1)return false;
 }
 for(int i=0;i<edges;i++){
  int id=f.i();if(id<0||id>=pieces)return false;
  FieldStripe s{};
  s.source=f.i();s.a=f.point();s.b=f.point();s.trace=f.f();s.claim=f.f();
  s.type=f.get<uint8>();s.style=f.get<uint8>();s.boundary=f.get<uint8>();f.get<uint8>();
  if(s.type<1||s.type>17||s.style<1||s.style>4||s.boundary>8||FMath::Abs(s.claim)>2.21||(s.b-s.a).Size()>4.)return false;
  if(!stripeStatus.IsValidIndex(s.source)||!stripeStatus[s.source])return false;
  if(stripeStatus[s.source]<=2)sheet.pieces.FindOrAdd(id).paths.Add(s);
 }
 return f.n==f.b.Num();
}
void installPlates(Tile& t,Builder& b,const FieldSheet& sheet){
 for(const auto& m:sheet.signs){
  P origin=m.word.p,dir=m.word.axis,left(dir.Y,-dir.X);
  if(t.type(origin)==2||!pulseClear(t,origin,.035))continue;
  bool hidden=false;
  for(auto p:t.posts)if((origin-p).SizeSquared()<1.55){hidden=true;break;}
  if(hidden)continue;
  // Inventory coordinates are physical installations. Only the road name is known.
  double w=FMath::Clamp(.56*m.word.ids.Num()+1.0,2.76,6.85),h=.99;
  double extension=FMath::Clamp(m.length+.7,1.,4.);
  P p=origin+left*(w*.5+extension);
  double base=terrain(origin),z=FMath::Max(terrain(p),base)+5.54;
  b.ink(0x91989a);b.beam(MetalTint,origin,left,base-.23,.251,.251,z-base+h+.29);
  b.ink(0x606c73);b.beam(MetalTint,origin,left,base,.42,.42,.58);
  for(double level:{.23,.78}){
   double reach=extension+w-.12;
   b.ink(0x818a8e);b.beam(MetalTint,origin+left*reach*.5,left,z+level,reach+.28,.135,.11);
  }
  for(double v:{.47,.74}){b.ink(0xa6b0b9);b.beam(MetalTint,origin+left*(w*v+extension)-dir*.105,left,z+.034,.084,.135,h-.068);}
  b.ink(0x636c70);b.beam(MetalTint,p-dir*.19,left,z-.03,w+.07,.14,h+.06);
  b.ink(0xe1ede8);b.beam(Heritage,p-dir*.27,left,z,w,.035,h);
  b.ink(m.kind?0x0c548e:0x12654b);b.beam(Acrylic,p-dir*.296,left,z+.046,w-.09,.034,h-.092);
  words(b,m.word,p-dir*.33,left,z+.123,w-.53,h-.246,0xf4fcf7);
  b.color=FColor::White;
  t.publicFixtures.Add(pos(origin,.21));t.fieldPanels.Add({origin,dir});
 }
}
bool postedNear(const Tile& t,P post,P dir)const{
 for(const auto& p:t.fieldPanels)if((p.Value|dir)>.8&&(p.Key-post).SizeSquared()<47.*47.)return true;
 return false;
}
bool busReserve(P point,P heading=P::ZeroVector,double tolerance=1.28)const{
 if(oldPaint||priorSurvey)return false;
 auto key=cell(point);
 for(const auto& kv:tiles){
  if(kv.Value.medianBus.IsEmpty())continue;
  if(key!=kv.Key&&(kv.Value.origin+P(500.,500.)-point).GetAbsMax()>510.)continue;
  const auto* box=kv.Value.medianBus.Find(medianCell(point));if(!box)continue;
  for(const auto& span:*box){
   P delta=span.b-span.a;
   if(!heading.IsNearlyZero()&&FMath::Abs(delta.GetSafeNormal()|heading)<.82)continue;
   if((point-span.a-delta*project(point,span.a,delta)).SizeSquared()<tolerance*tolerance)return true;
  }
 }
 return false;
}
static FIntPoint medianCell(P p){return {FMath::FloorToInt(p.X/14.),FMath::FloorToInt(p.Y/14.)};}
void reserveMedian(Tile& t,P a,P b){
 auto low=medianCell(P(FMath::Min(a.X,b.X)-1.6,FMath::Min(a.Y,b.Y)-1.6));
 auto high=medianCell(P(FMath::Max(a.X,b.X)+1.6,FMath::Max(a.Y,b.Y)+1.6));
 for(int x=low.X;x<=high.X;x++)for(int y=low.Y;y<=high.Y;y++)
  t.medianBus.FindOrAdd(FIntPoint(x,y)).Add({a,b});
 ++t.busSegments;
}
void measuredPaint(Tile& t,Builder& b,const FieldPiece& item,int firstRoad){
 auto& lane=b.parts[Boulevard].ProcVertexBuffer;
 auto& paint=b.parts[FieldPaint].ProcVertexBuffer;
 if(firstRoad>=lane.Num())return;
 struct Patch {
  SeoulPaint::Corner v[4];
  P centre,half;
  int index;
 };
 TArray<Patch,TInlineAllocator<64>> patches;
 for(int vi=firstRoad;vi+3<lane.Num();vi+=4){
  auto& face=patches.AddDefaulted_GetRef();face.index=vi;
  FBox2D box(ForceInit);
  for(int j=0;j<4;j++){
   V at=b.base+lane[vi+j].Position*.01;
   face.v[j]={{at.X,at.Y},at.Z};box+=P(at.X,at.Y);
  }
  face.centre=box.GetCenter();face.half=box.GetExtent();
 }
 // Mask only the matching procedural rule. Adjacent unmeasured lanes retain their fallback.
 int sampleKey=0,sampleSlot=0;
 auto burn=[&](P centre,P axis,P side,P uv0,P uv1,int mode,bool dash,int boundary){
  using Corner=SeoulPaint::Corner;
  const P left=centre-axis-side;
  const P box(FMath::Abs(axis.X)+FMath::Abs(side.X),FMath::Abs(axis.Y)+FMath::Abs(side.Y));
  const SeoulPaint::Vertex q[4]={ {xy(left),xy(uv0)},{xy(centre+axis-side),{uv1.X,uv0.Y}},
   {xy(centre+axis+side),xy(uv1)},{xy(centre-axis+side),{uv0.X,uv1.Y}} };
  auto add=[&](const SeoulPaint::Vertex* tri,const double* height){
   auto point=[&](int j){return pos(pt(tri[j].p),height[j]+(mode?.018:.012));};
   int at=paint.Num();b.tri(FieldPaint,point(0),point(1),point(2));
   if(paint.Num()!=at+3)return;
   if(busMarkReview&&mode!=0){
    auto& sample=paintCapture.AddDefaulted_GetRef();
    sample.id=sampleKey;sample.glyph=sampleSlot;
    for(int k=0;k<3;k++){
     sample.uv[k*2]=float((tri[k].uv.x-uv0.X)/(uv1.X-uv0.X));
     sample.uv[k*2+1]=float((tri[k].uv.y-uv0.Y)/(uv1.Y-uv0.Y));
    }
   }
   for(int j=0;j<3;j++){
    paint[at+j].UV0=pt(tri[j].uv);paint[at+j].UV1=P(mode,dash?1.:0.);
   }
  };
  int count=0;
  for(const auto& tileFace:patches){
   P d=tileFace.centre-centre;
   double extra=mode?4.2:.8;
   if(FMath::Abs(d.X)>tileFace.half.X+box.X+extra||FMath::Abs(d.Y)>tileFace.half.Y+box.Y+extra)continue;
   const Corner* v=tileFace.v;
   for(int j=0;j<4;j++){
    auto& color=lane[tileFace.index+j].Color;
    if(mode)color.B|=128;
    else if(boundary>0&&boundary<8)color.B|=1u<<(boundary-1);
    else if(boundary==0||boundary==8)color.G|=boundary?64:32;
   }
   if(FMath::Abs(d.X)>tileFace.half.X+box.X||FMath::Abs(d.Y)>tileFace.half.Y+box.Y)continue;
   count+=SeoulPaint::clip(q,v[0],v[1],v[2],add);
   count+=SeoulPaint::clip(q,v[0],v[2],v[3],add);
  }
  return count>0;
 };
 for(const auto& line:item.paths){
  int kind=line.type,style=line.style;
  bool blue=kind==5||kind==17,yellow=kind==1||kind==9||kind==10;
  bool dash=kind==9||(style==2||style==4);
  double length=(line.b-line.a).Size();
  if(length<.05)continue;
  P u=(line.b-line.a)/length,v(-u.Y,u.X),centre=(line.a+line.b)*.5;
  int copies=style>=3?2:1;
  double half=kind==4?.211:blue?.099:yellow?.08:.072;
  b.ink(blue?0x137fe3:yellow?0xf9bd39:0xe9eff0);
  bool shown=false;
  for(int j=0;j<copies;j++){
   P place=centre+v*((j-.5*(copies-1))*.31);
   shown|=burn(place,u*(length*.5+.014),v*half,P(line.trace,0.),P(line.trace+length,1.),0,dash,kind==4?-1:line.boundary);
  }
  if(shown){
   ++t.paintPaths;
   if(line.restored)++t.pairDrawn;
   else if(kind!=4)t.laneBoundaries.Add({line.a,line.b});
   if(blue)++t.bluePaths;
   if(line.claim!=0.&&kind==17)reserveMedian(t,line.a+v*line.claim,line.b+v*line.claim);
  }
 }
 b.ink(0xf1f1e9);
 // Unlike a floating decal, this pigment uses the elevation and exact
 // clipping triangles of its own carriageway at both ends of a slope.
 for(const auto& symbol:item.directions){
  const P u=symbol.axis,v(-u.Y,u.X);
  int drawn=0;double expectedArea=0.,area=0.;
  b.ink(0xe9eff0);
  auto emboss=[&](const SeoulPaint::Vertex* tri,const double* height){
   auto point=[&](int j){return pos(pt(tri[j].p),height[j]+.017);};
   int start=paint.Num();
   b.tri(FieldPaint,point(0),point(1),point(2));
   if(start+3!=paint.Num())return;
   for(int j=0;j<3;j++){paint[start+j].UV0=P(0.,0.);paint[start+j].UV1=P(0.,0.);}
   ++drawn;
   if(pilotSpace)area+=FMath::Abs((tri[1].p-tri[0].p).det(tri[2].p-tri[0].p));
  };
  TArray<int,TInlineAllocator<12>> overlaps;
  for(int j=0;j<patches.Num();++j){
   const auto& fragment=patches[j];
   P d=fragment.centre-symbol.centre;
   if(FMath::Abs(d.X)<=fragment.half.X+2.74&&FMath::Abs(d.Y)<=fragment.half.Y+2.74)overlaps.Add(j);
  }
  SeoulMark::symbol(symbol.mask,symbol.length,[&](const SeoulMark::Quad& panel){
   if(pilotSpace)expectedArea+=FMath::Abs((panel[1]-panel[0]).det(panel[2]-panel[0])+(panel[2]-panel[0]).det(panel[3]-panel[0]));
   SeoulPaint::Vertex stamp[4];
   for(int j=0;j<4;++j)stamp[j]={xy(symbol.centre+u*panel[j].x+v*panel[j].y),{0.,0.}};
   for(auto j:overlaps){
    auto* face=patches[j].v;
    SeoulPaint::clip(stamp,face[0],face[1],face[2],emboss);
    SeoulPaint::clip(stamp,face[0],face[2],face[3],emboss);
   }
  });
  if(drawn){
   if(symbol.row<0){
    // Paint a small cycle just behind the corresponding turn arrow.
    const P cycle=symbol.centre-u*5.315;
    auto line=[&](P a,P end){
     const P d=(end-a).GetSafeNormal();
     burn((a+end)*.5,(end-a)*.52,P(-d.Y,d.X)*.046,P(0.,0.),P(0.,0.),0,false,-1);
    };
    const P rear=cycle-v*.541-u*.278,front=rear+v*1.082;
    for(P at:{rear,front}){
     auto wheel=[&](double theta){return at+u*(.363*sin(theta))+v*(.326*cos(theta));};
     for(int spoke=0;spoke<16;++spoke)line(wheel(spoke*PI/8.),wheel((spoke+1)*PI/8.));
    }
    const P seat=rear+u*.59+v*.214,hub=rear+v*.491,bar=front+u*.661-v*.124;
    line(rear,seat);line(rear,hub);line(hub,seat);line(seat,bar);
    line(hub,bar);line(bar,front);line(bar,bar+u*.225+v*.245);
    line(seat-v*.168,seat+v*.138);
   }
   if(pilotSpace&&symbol.row>=0){
    if(expectedArea>.01&&area>=.97*expectedArea&&area<=1.03*expectedArea)fittedMarks[symbol.row]=1;
    else UE_LOG(LogTemp,Display,TEXT("PILOT_CLIPPED %d area=%.4f full=%.4f"),symbol.row,area,expectedArea);
   }
   ++t.paintArrows;
   t.appliedDirections.Emplace(symbol.centre,u);
   // Suppress an inferred speed label on precisely the painted fragments.
   for(auto j:overlaps)for(int k=0;k<4;k++)lane[patches[j].index+k].Color.B|=128;
  }else if(pilotSpace)UE_LOG(LogTemp,Warning,TEXT("PILOT_NO_PAINT %d"),symbol.row);
 }
 for(const auto& m:item.inscriptions){
  // The two archived 50 stencils overlap the replacement zebra at the
  // CJ gate. Keep all markings outside the crossing, including the next
  // complete set of speed limits and all stop, turn and bus records.
  if(namsanActive&&m.kind==50&&(m.id==140198||m.id==140334)&&
     (m.word.p-P(SeoulReturns::gx,SeoulReturns::gy)).Size()<6.)continue;
  P u=m.word.axis,v(-u.Y,u.X),centre=m.word.p;
  bool shown=false;
  if(busMarkReview){sampleKey=m.continuation?-m.id-1:m.id;sampleSlot=0;}
  if(m.kind){
   const int code=m.kind/5;
   P uv((code%4)/4.,(code/4)/8.);
   shown=burn(centre,v*(m.word.width*.5),-u*(m.length*.5),uv+P(.001,.0005),uv+P(.249,.1245),2,false,-1);
  }else{
   double pitch=m.word.width/m.word.ids.Num();
   for(int j=0;j<m.word.ids.Num();j++){
    int code=m.word.ids[j];
    P c=centre+v*(pitch*(j+.5-.5*m.word.ids.Num()));
    P uv((code%64)/64.,(code/64)/64.);
    if(busMarkReview)sampleSlot=j;
    shown|=burn(c,v*(.51*pitch),-u*(m.length*.485),uv+P(.00017,.00017),uv+P(.01545,.01545),1,false,-1);
   }
  }
  if(shown&&!m.continuation)++t.paintLabels;
 }
 b.color=FColor::White;
}
