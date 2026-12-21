// This is a labelling layer only. Keep resets, dispatch and mission ownership
// on their original district indices. Use the new boundary for the display.
int nearestDong=-1;
static int dongAt(P p){
 double x=p.X*100.,y=p.Y*100.;
 const auto& poly=SeoulDongs::list;
 for(int k=0;k<int(UE_ARRAY_COUNT(poly));++k){
  const auto& area=poly[k];
  if(x<area.minX||x>area.maxX||y<area.minY||y>area.maxY)continue;
  bool in=false;
  const auto* ring=SeoulDongs::points+area.base;
  for(int a=area.count-1,j=0;j<area.count;a=j++){
   const auto& v=ring[a];const auto& u=ring[j];
   if((v.y>y)!=(u.y>y)&&x<v.x+(y-v.y)*double(u.x-v.x)/double(u.y-v.y))in=!in;
  }
  if(in)return k;
 }
 return -1;
}
bool areaCheck()const{
 uint32 seen=0;
 for(const auto& a:SeoulDongs::list){
  if(a.gu<0||a.gu>=25||a.count<3||a.base<0||a.base+a.count>int(UE_ARRAY_COUNT(SeoulDongs::points)))return false;
  seen|=1u<<a.gu;
 }
 for(const auto& probe:SeoulDongs::checks){
  const int found=dongAt(P(probe.x,probe.y));
  if(found!=probe.index){
   UE_LOG(LogTemp,Error,TEXT("DONG_MISMATCH expected=%d found=%d"),probe.index,found);
   return false;
  }
 }
 UE_LOG(LogTemp,Display,TEXT("DONG_CHECK areas=%d probes=%d"),
    int(UE_ARRAY_COUNT(SeoulDongs::list)),int(UE_ARRAY_COUNT(SeoulDongs::checks)));
 return seen==0x1ffffffu&&dongAt(P(-50000.,0.))==-1;
}

