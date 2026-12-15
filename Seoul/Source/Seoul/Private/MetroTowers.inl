// Supplement existing tower numbers with unambiguous OSM area names and floor counts.
struct EstateSurvey{
 int levels=0,count=0;uint16 glyphs[14]{};
};
TMap<FIntPoint,TMap<int,EstateSurvey>> estatesByTile;
bool readEstateSurvey(){
 if(omitRegister)return true;
 Bytes src;if(!src.load(TEXT("Towers.bin"))||src.i()!=0x544f5731)return false;
 int n=src.i();if(n<1||n>150000)return false;
 for(int j=0;j<n;j++){
  int x=src.i(),y=src.i(),id=src.i();
  auto& entry=estatesByTile.FindOrAdd(FIntPoint(x,y)).FindOrAdd(id);
  entry.levels=src.get<uint8>();entry.count=src.get<uint8>();
  if(entry.levels>130||entry.count>14||id<0||id>=20000)return false;
  for(int k=0;k<entry.count;k++){
   entry.glyphs[k]=src.get<uint16>();if(entry.glyphs[k]>=4095)return false;
  }
 }
 return src.n==src.b.Num();
}
bool checkAllLanes=false;
void auditLaneStarts(){
 if(stage==9)return;
 if(shot==localWalks.Num()){
  UE_LOG(LogTemp,Display,TEXT("ROUTES_DONE %d"),shot);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 bool valid=enterLane(shot);double distance=0.;
 if(valid){
  P startPoint=here();Hongdae::Input input;input.drive=1.;
  for(int j=0;j<9;j++)drive(1./30.,input);
  distance=(here()-startPoint).Size();
 }
 UE_LOG(LogTemp,Display,TEXT("ROUTE_TRY %d town %d ready %d travelled %.3f"),shot,localWalks[shot].town,int(valid),distance);
 shot++;
}
