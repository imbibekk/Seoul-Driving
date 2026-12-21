// Seoul OA-15541 sets type and extent. NGII C4 is independent corroboration.
// Keep the tyres, body and triangles on the same circular profile. Rise is
// a nominal value, never a measured site height. Painted sites stay flat.
using HumpSite=SeoulHumps::Site;
int humpFrame=-1;
const HumpSite* humpFocus=nullptr;
static double humpHeight(const HumpSite& h,double along,double off){
 if(h.rise<=0.||FMath::Abs(along)>=h.depth||FMath::Abs(off)>=h.span)return 0.;
 const double radius=(h.depth*h.depth+h.rise*h.rise)/(2.*h.rise);
 const double arc=FMath::Sqrt(radius*radius-along*along)-radius+h.rise;
 return FMath::Max(0.,arc)*FMath::Clamp((h.span-FMath::Abs(off))/.23,0.,1.);
}
static double humpLift(const HumpSite& h,P p){
 const P rel=p-P(h.x,h.y);
 return humpHeight(h,rel|P(h.u,h.v),rel|P(-h.v,h.u));
}
double humpContact(P p)const{
 if(!streetPaintEnabled())return 0.;
 const Tile* groundTile=tiles.Find(cell(p));
 if(!groundTile)return 0.;
 for(int id:groundTile->humpRows){
  const auto& h=SeoulHumps::sites[id];
  if(h.rise>0.&&FMath::Abs(p.X-h.x)<12.&&FMath::Abs(p.Y-h.y)<12.){
   const double lift=humpLift(h,p);if(lift>0.)return lift;
  }
 }
 return 0.;
}
// Clip the marking in local forward/side coordinates to each road triangle.
// Interpolate asphalt elevations on the triangle, including bank and grade.
// A decal on a horizontal plane can sink under a sloping or cambered street.
using HumpPoly=TArray<V,TInlineAllocator<16>>;
static HumpPoly humpClip(const HumpPoly& inPoly,double ax,double ay,double limit){
 HumpPoly outPoly;
 if(inPoly.IsEmpty())return outPoly;
 V a=inPoly.Last();double da=a.X*ax+a.Y*ay-limit;
 for(V pt:inPoly){
  const double db=pt.X*ax+pt.Y*ay-limit;
  if((da<0.)!=(db<0.))outPoly.Add(a+(pt-a)*(da/(da-db)));
  if(db<=0.)outPoly.Add(pt);
  a=pt;da=db;
 }
 return outPoly;
}
static HumpPoly humpSlice(const HumpPoly& shape,double a,double b,double lo,double hi){
 return humpClip(humpClip(shape,a,b,hi),-a,-b,-lo);
}
static double humpStrip(Builder& b,const HumpSite& h,const HumpPoly& region){
 const P middle(h.x,h.y),u(h.u,h.v),v(-h.v,h.u);
 auto vertex=[&](V local){
  const P p=middle+u*local.X+v*local.Y;
  return pos(p,local.Z+.021+humpHeight(h,local.X,local.Y));
 };
 // Through stripes at the Seocho school frontage. Diagonal bands on
 // Seongan-ro. Elsewhere this is a modelled pattern within measured bounds.
 const double diagonal=h.row==13632?0.:1.;
 const double step=diagonal>0.?.56:.4;
 double low=1000.,high=-1000.;
 for(const V& point:region){
  const double offset=point.Y-diagonal*point.X;
  low=FMath::Min(low,offset);high=FMath::Max(high,offset);
 }
 double area=0.;
 for(int k=FMath::FloorToInt(low/step);k*step<high;k++){
  auto band=humpSlice(region,-diagonal,1.,k*step,(k+1)*step);
  for(int n=2;n<band.Num();n++){
   const V a=band[0],bb=band[n-1],c=band[n];
   const double triSize=FMath::Abs((bb.X-a.X)*(c.Y-a.Y)-(c.X-a.X)*(bb.Y-a.Y))*.5;
   if(triSize<1.e-7)continue;
   b.tri((k%2)==0?Gold:Paint,vertex(a),vertex(bb),vertex(c));
   area+=triSize;
  }
 }
 return area;
}
static double humpTriangle(Builder& b,const HumpSite& h,const HumpPoly& triangle){
 auto bounded=humpSlice(humpSlice(triangle,1.,0.,-h.depth,h.depth),0.,1.,-h.span,h.span);
 if(bounded.Num()<3)return 0.;
 if(h.rise<=0.)return humpStrip(b,h,bounded);
 double area=0.;
 // On raised sites split at the crown and both tapered edges.
 const double split[]={-h.span,-h.span+.23,h.span-.23,h.span};
 for(int seg=-8;seg<8;seg++){
  auto slice=humpSlice(bounded,1.,0.,seg*h.depth/8.,(seg+1)*h.depth/8.);
  if(slice.Num()<3)continue;
  for(int j=0;j<3;j++){
   auto panel=humpSlice(slice,0.,1.,split[j],split[j+1]);
   if(panel.Num()>=3)area+=humpStrip(b,h,panel);
  }
 }
 return area;
}
void paintHump(Builder& b,Tile& tile,FIntPoint key,int road,int firstVertex)const{
 if(!streetPaintEnabled())return;
 const auto& rows=SeoulHumps::sites;
 const auto& vertices=b.parts[Boulevard].ProcVertexBuffer;
 for(int i=firstPaintRecord(rows,key,road);i<int(UE_ARRAY_COUNT(rows));++i){
  const auto& h=rows[i];
  if(!paintReady(key,road,h.tx,h.ty,h.road))break;
  auto& yellow=b.parts[Gold];auto& white=b.parts[Paint];
  const int yellowV=yellow.ProcVertexBuffer.Num(),yellowI=yellow.ProcIndexBuffer.Num();
  const int whiteV=white.ProcVertexBuffer.Num(),whiteI=white.ProcIndexBuffer.Num();
  const auto yellowBox=yellow.SectionLocalBox,whiteBox=white.SectionLocalBox;
  double area=0.;
  const auto saved=b.color;b.color=FColor::White;
  for(int j=firstVertex;j+3<vertices.Num();j+=4){
   if(vertices[j].Color.G!=0)continue;
   V corners[4];double lo=1.e8,hi=-1.e8,left=1.e8,right=-1.e8;
   for(int side=0;side<4;side++){
    const V p=b.base+V(vertices[j+side].Position)*.01;
    const double x=p.X-h.x,y=p.Y-h.y;
    V q(x*h.u+y*h.v,y*h.u-x*h.v,p.Z);
    lo=FMath::Min(lo,q.X);hi=FMath::Max(hi,q.X);
    left=FMath::Min(left,q.Y);right=FMath::Max(right,q.Y);
    corners[side]=q;
   }
   if(hi<=-h.depth||lo>=h.depth||right<=-h.span||left>=h.span)continue;
   area+=humpTriangle(b,h,{corners[0],corners[1],corners[2]});
   area+=humpTriangle(b,h,{corners[0],corners[2],corners[3]});
  }
  b.color=saved;
  // Adjacent asphalt quads intentionally overlap by a few centimetres.
  const double fraction=area/(4.*h.span*h.depth);
  if(fraction>=.995&&fraction<1.115)tile.humpRows.Add(i);
  else{
   yellow.ProcVertexBuffer.SetNum(yellowV);yellow.ProcIndexBuffer.SetNum(yellowI);yellow.SectionLocalBox=yellowBox;
   white.ProcVertexBuffer.SetNum(whiteV);white.ProcIndexBuffer.SetNum(whiteI);white.SectionLocalBox=whiteBox;
   UE_LOG(LogTemp,Warning,TEXT("HUMP_ROAD_CHECK id=%d fraction=%.4f"),h.row,fraction);
  }
 }
}
bool inspectHumps(){
 if(!streetPaintEnabled())return false;
 int painted=0,physical=0,issues=0,wheelProbes=0;
 for(int i=0;i<int(UE_ARRAY_COUNT(SeoulHumps::sites));i++){
  const auto& h=SeoulHumps::sites[i];
  if(i){
   const auto& before=SeoulHumps::sites[i-1];
   if(before.tx>h.tx||(before.tx==h.tx&&(before.ty>h.ty||(before.ty==h.ty&&before.road>h.road))))return false;
  }
  const FIntPoint key(h.tx,h.ty);
  for(auto it=tiles.CreateIterator();it;++it)if(it.Key()!=key){
   it.Value().clear();it.RemoveCurrent();
  }
  if(!build(key))return false;
  const P a(h.x,h.y),u(h.u,h.v),v(-h.v,h.u);
  bool ok=tiles.FindChecked(key).humpRows.Contains(i)&&cell(a)==key;
  for(double side:{-h.span-.06,-h.span+.115,-.75,0.,.75,h.span-.115,h.span+.06}){
   double prior=0.;
   for(int k=-24;k<=24;k++){
    const double s=k*h.depth/20.;
    const double height=humpContact(a+s*u+side*v);
    if(height<0.||height>h.rise+.000001||FMath::Abs(height-prior)>.014)ok=false;
    if((FMath::Abs(k)>=20||FMath::Abs(side)>=h.span)&&height>1.e-6)ok=false;
    if(k==0&&FMath::Abs(side)<1.&&FMath::Abs(height-h.rise)>1.e-6)ok=false;
    prior=height;++wheelProbes;
   }
  }
  if(!ok){UE_LOG(LogTemp,Warning,TEXT("HUMP_REVIEW_HOLD id=%d"),h.row);++issues;}
  if(h.rise>0.)++physical;else ++painted;
  if(i%6==0)CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
 }
 UE_LOG(LogTemp,Display,TEXT("HUMP_CHECK raised=%d flat=%d samples=%d issues=%d"),physical,painted,wheelProbes,issues);
 return !issues&&physical&&painted;
}
bool startHump(int site,bool capture){
 for(const auto& h:SeoulHumps::sites)if(h.row==site){
  P p(h.x,h.y),u(h.u,h.v);
  if(!jump(p-15.*u,-1))return false;
  humpFocus=&h;
  if(!capture){
   P toSite=p-here();
   if((P(cos(car.heading),sin(car.heading))|toSite)<0.)car.heading+=PI;
   return true;
  }
  hide=true;pulseHour(3056);resetPeople();resetZebras();
  details(p);showKerb(p);cycleStands(p,true);
  for(auto& actor:traffic)actor.retire();
  return true;
 }
 return false;
}
void humpCapture(){
 const auto& h=*humpFocus;
 const P p(h.x,h.y),u(h.u,h.v),across(-u.Y,u.X);
 const bool street=FParse::Param(FCommandLine::Get(),TEXT("EyeLevel"));
 const P at=p-u*(street?9.2:5.8)+across*(street?1.24:0.);
 const V eye=pos(at,terrain(at)+(street?2.62:13.5));
 const V look=pos(p,terrain(p)+(street?.94:.14));
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(look-eye).Rotation());
 owner->Eye->SetFieldOfView(street?78.f:67.f);
 if(++reviewTicks==54){
  FString name=FString::Printf(TEXT("Hump-%d-%s-%s.png"),h.row,street?TEXT("street"):TEXT("above"),earlierStreetPaint?TEXT("old"):TEXT("fit"));
  UE_LOG(LogTemp,Display,TEXT("HUMP_CAMERA id=%d rise=%.3f eye=%.3f,%.3f,%.3f look=%.3f,%.3f,%.3f output=%s"),
         h.row,h.rise,eye.X,eye.Y,eye.Z,look.X,look.Y,look.Z,*(review/name));
  FScreenshotRequest::RequestScreenshot(review/name,false,false);
 }else if(reviewTicks>56&&!FScreenshotRequest::IsScreenshotRequested())FPlatformMisc::RequestExit(false);
}
