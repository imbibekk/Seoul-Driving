// Only reviewed lots are diverted. The parcel stream, address and block
// indices must still line up with the road, housing and near-detail streams.
using Venue=SeoulVenues::Site;
const Venue* checkedSite(FIntPoint key,int index)const{
 if(!beforePlaces&&index<=301)
  for(const auto& r:SeoulVenues::sites)
   if(r.id==index&&r.tx==key.X&&r.ty==key.Y)return &r;
 return nullptr;
}
bool removeSiteBox(P p,double h)const{
 if(!beforePlaces)for(const auto& r:SeoulVenues::sites)
  if(FMath::Abs(p.X-r.cx)<.003&&FMath::Abs(p.Y-r.cy)<.003&&FMath::Abs(h-r.before)<.01)return true;
 return false;
}
static void rod3(Builder& b,V a,V d,double radius,int ink,int sides=5,int mat=MetalTint){
 V u=(d-a).GetSafeNormal();
 if(u.IsNearlyZero())return;
 V v=(u^(FMath::Abs(u.Z)>.97?V(1,0,0):V(0,0,1))).GetSafeNormal(),w=u^v;
 roundPiece(b,mat,ink,a,d,v,w,v,w,radius,radius,sides);
}
static void venuePlate(Builder& b,const Venue& r,double z,int ink,int mat=Heritage){
 b.ink(ink);
 for(int i=0;i<r.count;i+=3){
  auto pin=[&](int j){return pos(mapPin(r.ring[r.faces[i+j]]),z);};
  b.tri(mat,pin(0),pin(1),pin(2));
 }
}
static void venueBand(Builder& b,const Venue& r,double z,double top,int ink,int mat=Heritage){
 b.ink(ink);
 for(int i=0;i<r.outer;i++){
  P a=mapPin(r.ring[i]),d=mapPin(r.ring[(i+1)%r.outer]);
  b.face(mat,pos(a,z),pos(d,z),pos(d,top),pos(a,top),P(0,0),P((a-d).Size()*.32,(top-z)*.32));
 }
}
double arenaField()const{
 const P p=mapPin(SeoulVenues::centre),u=mapPin(SeoulVenues::axis),v=outward(u);
 double z=-1000.;
 // The smoothed terrain grid falls across the pitch. Keep the entire
 // playing surface above it, with the difference hidden by the apron.
 for(int j=-7;j<=7;j++)for(int k=-5;k<=5;k++)
  z=FMath::Max(z,publicLevel(p+v*(j*9.)+u*(k*8.6)));
 return z+.18;
}
double venueBase(const Venue& r)const{
 if(r.type==SeoulVenues::River||r.type==SeoulVenues::Marina)return Han::surface(r.x)+1.34;
 if(r.type==SeoulVenues::Stadium||r.type==SeoulVenues::Bowl)return arenaField();
 if(r.type==SeoulVenues::Climb)return publicLevel(mapPin(r.ring[4]));
 // The Guil station concourse is above the stream and lower platforms.
 if(r.type==SeoulVenues::Span){
  double z=-1000.;
  for(int j=0;j<r.outer;j++)z=FMath::Max(z,publicLevel(mapPin(r.ring[j])));
  return z+5.6;
 }
 return 0.;
}
void drawVenue(Builder& b,const Venue& r,double datum,int band){
 if(r.type==SeoulVenues::GroundOnly||r.type==SeoulVenues::Bowl)return;
 if(r.type==SeoulVenues::Stadium)arena(b,datum,band);
 else if(r.type==SeoulVenues::Climb)leadWall(b,r,datum,band);
 else if(r.type==SeoulVenues::Span)guilHall(b,r,datum,band);
 else waterLanding(b,r,datum,band);
 b.color=FColor::White;
}
void distantVenues(Builder& b,FIntPoint key,int band){
 if(beforePlaces)return;
 for(const auto& r:SeoulVenues::sites){
  if(r.tx!=key.X||r.ty!=key.Y||r.height<=0.||(band==2&&r.height<=39.))continue;
  drawVenue(b,r,venueBase(r),band);
 }
}
bool buildVenue(Builder& b,const Venue& r,Block& block,Bytes& stream,int n){
 if(block.usage!=r.kind||block.poly.Num()!=r.n||block.ends[0]!=r.outer||
    block.districtModel>=0||block.coffee||block.coveredAccess||block.place!=SeoulPlaces::Generic)return false;
 for(int i=0;i<r.n;i++)if((block.poly[i]-mapPin(r.ring[i])).GetAbsMax()>.026)return false;
 for(int j=0;j<n;j++)if(!block.poly.IsValidIndex(stream.i()))return false;
 if(verifyGrade)UE_LOG(LogTemp,Display,TEXT("PUBLIC_SITE %d_%d:%d type=%d prior=%.2f grade=%.2f base=%.2f high=%.2f"),
   r.tx,r.ty,r.id,int(r.type),block.top-block.datum,block.datum,venueBase(r),r.height);
 block.special=4; // 1–3 are reserved for the Sejong-daero corner.
 if(r.type==SeoulVenues::GroundOnly){
  block.poly.Reset();block.ends.Reset();block.overStreet=true;block.top=block.datum;
  return true;
 }
 block.datum=venueBase(r);block.top=block.datum+r.height;
 block.overStreet=r.type==SeoulVenues::Span;
 drawVenue(b,r,block.datum,0);
 return true;
}
