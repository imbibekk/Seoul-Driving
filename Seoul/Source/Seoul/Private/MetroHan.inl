TArray<P> channel;
TArray<double> chain;
double marks[15]={};
TArray<uint8> inland,shelf,armWeight;
const TCHAR* reach(int i)const{
 static const TCHAR* labels[]={TEXT("West reach"),TEXT("Gangseo"),TEXT("Gayang"),TEXT("Mangwon"),TEXT("Dangsan"),TEXT("Mapo"),TEXT("Hangang Bridge"),TEXT("Banpo"),TEXT("Dongho"),TEXT("Seoul Forest"),TEXT("Cheongdam"),TEXT("Jamsil"),TEXT("Gwangnaru"),TEXT("Godeok"),TEXT("East reach")};
 return labels[i];
}
int channelGap(P p)const{
 int x=FMath::FloorToInt((p.X+16000.)*.5),y=FMath::FloorToInt((p.Y+5000.)*.5);
 if(x<0||x>=17000||y<0||y>=7000||!inland.Num())return 0;
 return inland[x+17000*y];
}
double riverFloor(P p,double z)const{
 int x=FMath::RoundToInt((p.X+16000.)*.1),y=FMath::RoundToInt((p.Y+5000.)*.1);
 if(x<0||x>3400||y<0||y>1400||!shelf.Num())return z;
 double lowered=FMath::Lerp(z,Han::surface(p.X),shelf[x+3401*y]/255.);
 return levels.bankAboveBore({p.X,p.Y},z,lowered);
}
struct HanPier{P at,axis;double z,width;};
TMap<FIntPoint,TArray<HanPier>> farPiers;
void distantPiers(Builder& b,FIntPoint k){
 if(const auto* piers=farPiers.Find(k))for(auto& pier:*piers){
  double floorZ=riverFloor(pier.at,terrain(pier.at))-1.7;
  if(pier.z-2.2<=floorZ)continue;
  b.beam(Concrete,pier.at,pier.axis,floorZ,pier.width*.43,2.45,pier.z-2.-floorZ);
  b.beam(Concrete,pier.at,pier.axis,pier.z-2.25,pier.width*.87,2.68,1.24);
  b.beam(Light,pier.at,pier.axis,pier.z-1.45,pier.width*.9,2.75,.09);
 }
}
bool readHan(){
 Bytes columns;if(!columns.load(TEXT("han_piers.bin"))||columns.b.Num()%32!=0)return false;
 while(columns.n<columns.b.Num()){
  int a=columns.i(),d=columns.i();P at=columns.point();double z=columns.f();P u=columns.point();double width=columns.f();
  farPiers.FindOrAdd(FIntPoint(a,d)).Add({at,u,z,width});
 }
 Bytes src;if(!src.load(TEXT("han.bin")))return false;
 for(int v:{0x48414e32,-16000,-5000,2,17000,7000})if(src.i()!=v)return false;
 int n=src.i();if(n<15000||n>25000||src.i()!=15)return false;
 for(int i=0;i<n;i++){
  auto p=src.point();double d=i?(p-channel.Last()).Size():0.;
  chain.Add(i?chain.Last()+d:0.);channel.Add(p);
 }
 for(auto& mark:marks)mark=src.f();
 auto unpack=[&](TArray<uint8>& dst,int length){
  if(src.i()!=length)return false;
  int count=src.i();if(count<=0||count>src.b.Num()-src.n)return false;
  dst.SetNumUninitialized(length);
  bool ok=FCompression::UncompressMemory(NAME_Zlib,dst.GetData(),length,src.b.GetData()+src.n,count);src.n+=count;return ok;
 };
 if(!FFileHelper::LoadFileToArray(armWeight,*path(TEXT("helm.bin")))||armWeight.Num()!=12457)return false;
 return unpack(inland,119000000)&&unpack(shelf,3401*1401)&&src.n==src.b.Num();
}
P atHan(double d)const{
 if(d<=0)return channel[0];
 if(d>=chain.Last())return channel.Last();
 int i=Algo::LowerBound(chain,d);
 return FMath::Lerp(channel[i-1],channel[i],(d-chain[i-1])/(chain[i]-chain[i-1]));
}
double nearestHan(P p)const{
 double best=1.e18,d=0;
 for(int i=1;i<chain.Num();i++){
  P a=channel[i-1],delta=channel[i]-a;
  double f=project(p,a,delta),r=(p-a-delta*f).SizeSquared();
  if(r<best){best=r;d=FMath::Lerp(chain[i-1],chain[i],f);}
 }
 return d;
}
