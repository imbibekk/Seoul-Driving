// Local surveyed conflicts share a cross-section between the rendered road,
// its kerbs and the surface queried by vehicles, footways and fixtures.
// Road topology and the original tile record numbers remain unchanged.
static const StreetFits::Section* streetSection(FIntPoint key,int roadId,int part){
 int low=0,high=int(UE_ARRAY_COUNT(StreetFits::parts));
 while(low<high){
  const int mid=(low+high)/2;
  const auto& r=StreetFits::parts[mid];
  if(r.tx!=key.X? r.tx<key.X : r.ty!=key.Y? r.ty<key.Y :
     r.road!=roadId? r.road<roadId : r.segment<part)low=mid+1;
  else if(r.tx==key.X&&r.ty==key.Y&&r.road==roadId&&r.segment==part)return &r;
  else high=mid;
 }
 return nullptr;
}
static const StreetFits::Clearance* streetOpening(FIntPoint key,int id){
 // The two station roofs belong to the elevated service. The two smaller
 // records occupy the stream and riverside cycleway beneath its viaduct.
 // Keep the serials, consume the triangles and suppress the ground boxes.
 if(key.Y==9&&(key.X==-6||key.X==-7)){
  static constexpr StreetFits::Clearance channel[]={
   {-6,9,1595,0,6,-5220.83,9379.76,-5177.43,9394.35},
   {-6,9,1596,0,4,-5218.15,9392.39,-5211.02,9397.70},
   {-6,9,1618,0,13,-5712.44,9548.50,-5529.92,9695.49},
   // The T-shaped survey polygon covers the two southern stair flights.
   // Building it as a shop seals both entrances to the enclosed bridge.
   {-7,9,76,0,8,-6751.57,9861.20,-6709.74,9904.66},
   {-7,9,2216,0,21,-6753.35,9824.50,-6550.36,9912.46}
  };
  for(const auto& s:channel)if(id==s.id&&key.X==s.tx)return &s;
 }
 for(const auto& r:StreetFits::open)if(r.id==id&&r.tx==key.X&&r.ty==key.Y)return &r;
 return nullptr;
}
struct StreetSpan{
 double shift,radius;
 double across(double x,double half)const{
  const double local=FMath::Clamp(x,-half,half);
  return shift+local*radius/half+(x-local);
 }
};
static StreetSpan fitSpan(const StreetFits::Section& section,double fraction,double half){
 const double f=FMath::Clamp(fraction,0.,1.)*(section.count-1);
 const int k=FMath::Min(int(f),section.count-2);
 const auto* s=&StreetFits::stations[section.first+k];
 const double l=FMath::Lerp(s[0].left,s[1].left,f-k),r=FMath::Lerp(s[0].right,s[1].right,f-k);
 return { .5*(l-r),half-.5*(l+r) };
}
static int fittedLaneCount(int lanes,double width){
 return FMath::Clamp(int(width/2.46),1,FMath::Max(1,lanes));
}
bool streetFitTest(){
 TSet<FIntPoint> work;
 for(const auto& s:StreetFits::parts)work.Add(FIntPoint(s.tx,s.ty));
 for(const auto& r:StreetFits::open)work.Add(FIntPoint(r.tx,r.ty));
 work.Add(FIntPoint(14,11));
 int observed=0,sections=0,stations=0;
 for(FIntPoint key:work){
  for(auto& entry:tiles)entry.Value.clear();
  tiles.Empty();
  UE_LOG(LogTemp,Display,TEXT("STREET_TILE %d %d"),key.X,key.Y);
  if(!build(key))return false;
  const auto& t=tiles.FindChecked(key);
  int expected=0;
  for(const auto& s:StreetFits::parts)if(key==FIntPoint(s.tx,s.ty)){
   ++expected;stations+=s.count;
   if(streetSection(key,s.road,s.segment)!=&s)return false;
   for(int n=0;n<s.count;n++){
    auto fit=fitSpan(s,double(n)/(s.count-1),s.width*.5);
    if(!FMath::IsFinite(fit.shift)||!(fit.radius>=.97&&fit.radius<=s.width*.5+.02))return false;
   }
  }
  if(t.fittedSections!=expected){
   UE_LOG(LogTemp,Error,TEXT("STREET_COUNT %d %d expected=%d applied=%d"),key.X,key.Y,expected,t.fittedSections);
   return false;
  }
  sections+=expected;
  for(const auto& r:StreetFits::open)if(key==FIntPoint(r.tx,r.ty)){
   if(!t.blocks.IsValidIndex(r.id))return false;
   const auto& block=t.blocks[r.id];
   if(!block.overStreet||!block.poly.IsEmpty()||!block.ends.IsEmpty())return false;
   for(const auto& bin:t.boundsIndex)if(bin.Value.Contains(r.id))return false;
   ++observed;
  }
  if(key==FIntPoint(14,11)){
   if(!t.blocks.IsValidIndex(121))return false;
   const auto& b=t.blocks[121];
   if(b.poly.Num()!=int(UE_ARRAY_COUNT(StreetFits::outline))||b.ends.Num()!=int(UE_ARRAY_COUNT(StreetFits::ends)))return false;
   for(int j=0;j<b.poly.Num();j++)if(b.poly[j]!=P(StreetFits::outline[j].x,StreetFits::outline[j].y))return false;
  }
 }
 UE_LOG(LogTemp,Display,TEXT("STREET_FIT_OK tiles=%d sections=%d stations=%d open=%d"),work.Num(),sections,stations,observed);
 return true;
}
