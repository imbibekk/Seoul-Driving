// Horizontal paint lives in each street's UV2 coordinates. Do not edit
// steering, stop bars, crossings, height samples or the directed graph here.
bool earlierStreetPaint=false;
int junctionFrame=0;
template<class T,SIZE_T Size>
static int firstPaintRecord(const T (&rows)[Size],FIntPoint key,int road){
 int lo=0,hi=int(Size);
 while(lo<hi){
  int m=(lo+hi)/2;
  const auto& entry=rows[m];
  if(entry.tx<key.X||(entry.tx==key.X&&(entry.ty<key.Y||(entry.ty==key.Y&&entry.road<road))))lo=m+1;
  else hi=m;
 }
 return lo;
}
static bool paintReady(FIntPoint key,int road,int tx,int ty,int index){
 return key.X==tx&&key.Y==ty&&road==index;
}
static bool subtractPaint(PaintPlan& design,double cutBegin,double cutEnd){
 decltype(design.runs) kept;
 bool changed=false;
 for(const P& bounds:design.runs){
  if(bounds.Y<=cutBegin||bounds.X>=cutEnd){kept.Add(bounds);continue;}
  // Match the minimum visible run in Tools/boulevard.py.
  if(cutBegin-bounds.X>3.25)kept.Add(P(bounds.X,cutBegin));
  if(bounds.Y-cutEnd>3.25)kept.Add(P(cutEnd,bounds.Y));
  changed=true;
 }
 design.runs=MoveTemp(kept);
 return changed;
}
bool streetPaintEnabled()const{
 return surveyedCrossings()&&!earlierStreetPaint;
}
bool reserveRegisteredPaint(FIntPoint key,int road,PaintPlan& design,int* tested=nullptr)const{
 if(!streetPaintEnabled())return true;
 const auto& records=SeoulPaint::cuts;
 for(int i=firstPaintRecord(records,key,road);i<int(UE_ARRAY_COUNT(records));i++){
  const auto& r=records[i];
  if(!paintReady(key,road,r.tx,r.ty,r.road))break;
  if(FMath::Abs(design.total-r.length)>.08||r.start<0.||r.end<=r.start||r.end>r.length+.001){
   UE_LOG(LogTemp,Error,TEXT("STREET_PAINT_MISMATCH site=%d road=%d expected=%.3f actual=%.3f"),r.site,road,r.length,design.total);
   return false;
  }
  subtractPaint(design,r.start,r.end);
  if(tested){
   for(const P& bounds:design.runs)if(bounds.Y>r.start&&bounds.X<r.end)return false;
   ++*tested;
  }
 }
 return true;
}
const SeoulPaint::Ring* ringPaint(FIntPoint key,int road)const{
 if(!streetPaintEnabled())return nullptr;
 const auto& records=SeoulPaint::rings;
 int i=firstPaintRecord(records,key,road);
 if(i>=int(UE_ARRAY_COUNT(records)))return nullptr;
 const auto& e=records[i];
 return paintReady(key,road,e.tx,e.ty,e.road)?&e:nullptr;
}
bool inspectRoadPaint(){
 int cuts=0,ringCount=0,streetsChecked=0;
 for(FIntPoint k:available){
  Bytes raw;
  if(!corrected(raw,FString::Printf(TEXT("Boulevard/%d_%d.bin"),k.X,k.Y))||raw.i()!=0x424c5631)return false;
  int num=raw.i();if(num<0||num>20000)return false;
  for(int road=0;road<num;road++){
   PaintPlan design;
   if(!design.read(raw)||!reserveRegisteredPaint(k,road,design,&cuts))return false;
   double stop=-1.;
   for(P gap:design.runs){
    if(gap.X<stop-.01||gap.X<0.||gap.Y<=gap.X||gap.Y>design.total+.2)return false;
    stop=gap.Y;
   }
   if(auto* record=ringPaint(k,road)){
    if(FMath::Abs(record->length-design.total)>.08)return false;
    ++ringCount;
   }
   streetsChecked++;
  }
  if(raw.n!=raw.b.Num())return false;
 }
 UE_LOG(LogTemp,Display,TEXT("PAINT_CHECKED tiles=%d roads=%d cuts=%d ring_sections=%d"),available.Num(),streetsChecked,cuts,ringCount);
 return cuts==int(UE_ARRAY_COUNT(SeoulPaint::cuts))&&ringCount==int(UE_ARRAY_COUNT(SeoulPaint::rings));
}

