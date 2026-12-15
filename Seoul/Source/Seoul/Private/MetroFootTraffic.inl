// OA-22160 administrative boundaries, OA-22178 estimates. Marginals remain separate until sampling.
struct Neighborhood{
 float weights[4][13];
};
TArray<Neighborhood> neighborhood;
TMap<FIntPoint,int> localZones;
Bytes residentFile;
bool readZones(){
 auto& f=residentFile;
 if(!f.load(TEXT("Neighborhoods.bin"))||f.i()!=0x50504c31||f.i()!=425||f.i()!=762)return false;
 for(int j=0;j<425;j++){
  auto& area=neighborhood.AddDefaulted_GetRef();
  for(auto& quarter:area.weights)for(auto& w:quarter){
   w=f.f();if(!FMath::IsFinite(w)||w<=0||w>1000)return false;
  }
 }
 for(int j=0;j<762;j++){
  int x=f.i(),y=f.i();localZones.Add(FIntPoint(x,y),f.n);
  f.n+=20000;
 }
 return f.n==f.b.Num()&&localZones.Num()==762;
}
int zoneAt(P p)const{
 FIntPoint index(FMath::FloorToInt(p.X/1000.),FMath::FloorToInt(p.Y/1000.));
 const int* offset=localZones.Find(index);if(!offset)return -1;
 int x=FMath::Clamp(FMath::FloorToInt((p.X-1000.*index.X)*.1),0,99);
 int y=FMath::Clamp(FMath::FloorToInt((p.Y-1000.*index.Y)*.1),0,99);
 int pos0=*offset+2*(x+y*100);
 return residentFile.b[pos0]+256*residentFile.b[pos0+1]-1;
}
double areaDemand(int zone,int month,int weekday,int hour)const{
 if(!neighborhood.IsValidIndex(zone))return 1.;
 int group=hour<6?0:hour<11?1:hour<14?2:hour<17?3:hour<21?4:5;
 auto& w=neighborhood[zone].weights[(month-1)/3];
 return FMath::Clamp(sqrt(double(w[group])*w[6+weekday]),.16,2.8);
}
