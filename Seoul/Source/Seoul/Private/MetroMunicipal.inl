// OA-15546 horizontal masts, OA-15067 sites and OA-12913 hourly counts.
struct CityMast{P foot,tip;int lamps,heads;};
TMap<int,CityMast> cityMasts;
struct StopCount{
 int node,ars,data,gu;bool median;
 P pin;
 Sign serviceText[3];
};
struct StopMarker{
 int code;P centre,axis,normal;double level;bool roof,island;
 double along=8.5,across=1.53;
};
struct PlatformFit{P point,axis;double along,across;};
TMap<int,PlatformFit> platformFits;
TArray<StopCount> stopStats;
TMap<FIntPoint,int> stopLookup;
TMap<int,int> statsByNode;
TArray<StopMarker> localStops;
Bytes boardings,routeSamples;
TMap<int64,int> lineIndex;
static int64 stopPair(int node,int line){return int64(node)*100000LL+line;}
int routeCount(int node,int line,int hour)const{
 const int* ref=lineIndex.Find(stopPair(node,line));
 if(!ref)return -1;
 auto when=FDateTime(2025,1,1)+FTimespan::FromHours(hour);
 int at=*ref+4*((when.GetMonth()-1)*24+when.GetHour());
 uint32 total;FMemory::Memcpy(&total,routeSamples.b.GetData()+at,4);
 return FMath::RoundToInt(double(total)/FDateTime::DaysInMonth(2025,when.GetMonth()));
}
int actualMasts=0,actualHeads=0;
static FIntPoint stopKey(P p){return FIntPoint(FMath::RoundToInt(p.X*100.),FMath::RoundToInt(p.Y*100.));}
bool loadMunicipal(){
 if(!routeSamples.load(TEXT("Pulse/PerRoute.bin"),true)||routeSamples.i()!=0x4c494e31)return false;
 int pairs=routeSamples.i();
 if(pairs<1||8LL+1160LL*pairs!=routeSamples.b.Num())return false;
 for(int j=0;j<pairs;j++){
  int node=routeSamples.i(),number=routeSamples.i();
  lineIndex.Add(stopPair(node,number),routeSamples.n);routeSamples.n+=1152;
 }
 if(lineIndex.Num()!=pairs)return false;
 Bytes f;
 if(!f.load(TEXT("Pulse/Masts.bin"))||f.i()!=0x4d535431)return false;
 int count=f.i();
 if(count<1||8LL+count*28LL!=f.b.Num())return false;
 for(int j=0;j<count;j++){
  int i=f.i();P at=f.point(),tip=f.point();int lamps=f.i(),heads=f.i();
  if(i<0||i>=int(network.links.size())||lamps<3||lamps>4||heads<1||heads>4||
     (tip-at).Size()<2.74||(tip-at).Size()>15.5||cityMasts.Contains(i))return false;
  cityMasts.Add(i,CityMast{at,tip,lamps,heads});
 }
 auto& data=boardings;
 if(!data.load(TEXT("Pulse/Boardings.bin"),true)||data.i()!=0x51425531)return false;
 count=data.i();
 if(count<1||8LL+count*2366LL!=data.b.Num())return false;
 stopStats.Reserve(count);
 for(int j=0;j<count;j++){
  auto& stop=stopStats.AddDefaulted_GetRef();
  stop.node=data.i();stop.ars=data.i();stop.pin=data.point();stop.gu=data.get<uint8>();
  stop.median=stop.gu>=128;stop.gu&=127;
  if(stop.gu>=25)return false;
  statsByNode.Add(stop.node,j);
  for(auto& str:stop.serviceText){
   int length=data.get<uint8>();
   if(length>7)return false;
   for(int i=0;i<7;i++){
    auto c=data.get<uint16>();if(c>=4096)return false;
    if(i<length)str.ids.Add(c);
   }
  }
  stop.data=data.n;data.n+=2304;
  stopLookup.Add(stopKey(stop.pin),j);
 }
 if(!originalRoutes){
  Bytes padsFile;
  if(!padsFile.load(TEXT("PilotPlatforms.bin"))||padsFile.i()!=0x31544c50)return false;
  int n=padsFile.i();
  if(n<0||n>count||padsFile.b.Num()!=8+28*n)return false;
  for(int j=0;j<n;j++){
   int node=padsFile.i();
   auto* index=statsByNode.Find(node);
   PlatformFit fit{padsFile.point(),padsFile.point(),padsFile.f(),padsFile.f()};
   if(!index||!stopStats[*index].median||platformFits.Contains(node)||fit.point.ContainsNaN()||fit.axis.ContainsNaN()||
      (fit.point-stopStats[*index].pin).Size()>6.025||FMath::Abs(fit.axis.SizeSquared()-1.)>.001||
      !(fit.along>=4.49&&fit.along<=8.51&&fit.across>=1.09&&fit.across<=2.31))return false;
   platformFits.Add(node,fit);
  }
  // Both stops are identified as median stops in the city inventories.
  // Their previous nearest-curb fallback landed in the bus body.
  if(samilActive)for(const auto& pad:SeoulJongno::islands){
   const int* ix=statsByNode.Find(pad.node);
   const P centre(pad.x,pad.y);
   if(!ix||!stopStats[*ix].median||platformFits.Contains(pad.node)||(centre-stopStats[*ix].pin).Size()>5.)return false;
   platformFits.Add(pad.node,PlatformFit{centre,P(pad.ux,pad.uy),8.5,1.53});
  }
 }
 UE_LOG(LogTemp,Display,TEXT("SEOUL_SURVEY masts %d counts %d sites %d"),cityMasts.Num(),count,stopLookup.Num());
 return data.n==data.b.Num()&&count==stopLookup.Num();
}
int stopFlow(int code,int hour,int side)const{
 const auto& stop=stopStats[code];
 auto date=FDateTime(2025,1,1)+FTimespan::FromHours(hour);
 int index=stop.data+4*((date.GetMonth()-1)*48+date.GetHour()*2+side);
 uint32 total;
 FMemory::Memcpy(&total,boardings.b.GetData()+index,4);
 return FMath::RoundToInt(double(total)/FDateTime::DaysInMonth(2025,date.GetMonth()));
}
void timetables(Builder& b,const Sign& s,P p,P u,P v,double z,bool covered,double width,bool island){
 const int* found=stopLookup.Find(stopKey(s.p));
 if(!found)return;
 localStops.Add(StopMarker{*found,p,u,v,z,covered,island});
 auto& counter=stopStats[*found];
 if(island)if(const auto* fit=platformFits.Find(counter.node)){
  localStops.Last().along=fit->along;localStops.Last().across=fit->across;
 }
 if(pilotSpace&&island)UE_LOG(LogTemp,Display,TEXT("PILOT_MEDIAN %d %.3f %.3f %.3f %.3f %.6f %.6f %.6f %.6f"),counter.node,s.p.X,s.p.Y,p.X,p.Y,u.X,u.Y,v.X,v.Y);
 auto trim=[&](int m,int rgb,double x,double y,double h,double w,double d,double rise){
  b.ink(rgb);b.beam(m,p+u*x+v*y,u,z+h,w,d,rise);
 };
 // ARS plates use the public five-digit identifier. Route cards show lines observed in December.
 Sign digits;
 int divider=10000;
 for(int i=0;i<5;i++){
  digits.ids.Add(5+(counter.ars/divider)%10);
  divider/=10;
 }
 double x=covered?-1.67:-1.12;
 if(!covered)trim(MetalTint,0x56635f,x,.07,-.14,.066,.089,2.14);
 trim(MetalTint,0x2c343c,x,.116,.829,.696,.133,1.19);
 trim(Heritage,0x162431,x,.191,.867,.631,.045,1.115);
 trim(Heritage,0x19558b,x,.224,1.706,.626,.019,.242);
 words(b,digits,p+u*x+v*.241,u,z+1.74,.548,.162,0xffffff);
 for(int j=0;j<3;j++){
  const auto& label=counter.serviceText[j];
  if(label.ids.IsEmpty())continue;
  double h=1.457-.223*j;
  trim(MetalTint,0x72858d,x,.224,h-.031,.55,.016,.011);
  words(b,label,p+u*x+v*.241,u,z+h,.519,.159,0xffca76);
 }
 for(int side:{-1,1}){
  trim(MetalTint,0xa3a9a7,side*.298+x,.207,1.87,.019,.042,.02);
  if(!covered)continue;
  trim(MetalTint,0x84969d,side*width*.48,.66,2.574,.066,1.31,.086);
  trim(MetalTint,0x677880,side*width*.45,.012,.01,.176,.178,.19);
  trim(MetalTint,0x9aadb0,side*width*.45,.064,2.06,.178,.09,.088);
  for(int k=0;k<6;k++)trim(Heritage,0xcbd3ce,side*(.21+.301*k),.006,1.205,.203,.022,.026);
 }
 if(covered){
  trim(MetalTint,0x485660,0,1.078,2.54,4.234,.155,.102);
  trim(Light,0xe8ede3,0,1.079,2.529,3.941,.12,.021);
 }
 b.color=FColor::White;
}
