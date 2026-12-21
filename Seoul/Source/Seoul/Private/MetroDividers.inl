// B2 and Seoul A058 agree on the pattern of the divider. The road mesh
// supplies the placement. Use the same painted/gap cadence as FieldPaint.
// All intervals are in metres along a road fragment. Do not touch navigation.
using DividerSpan=SeoulDividers::Dash;
const DividerSpan* dashStart(FIntPoint key,int road)const{
 if(!streetPaintEnabled())return nullptr;
 const auto& rows=SeoulDividers::dashes;
 int i=firstPaintRecord(rows,key,road);
 if(i>=int(UE_ARRAY_COUNT(rows)))return nullptr;
 const auto& p=rows[i];
 return paintReady(key,road,p.tx,p.ty,p.road)?&p:nullptr;
}
static bool dashSame(const DividerSpan* record,const DividerSpan* start){
 return record<SeoulDividers::dashes+UE_ARRAY_COUNT(SeoulDividers::dashes)&&
        record->tx==start->tx&&record->ty==start->ty&&record->road==start->road;
}
using DividerSlices=TArray<double,TInlineAllocator<16>>;
static void dividerCuts(const DividerSpan* start,double origin,double length,int uniform,DividerSlices& samples){
 // Preserve the usual cuts. Add a section only where the centre pigment
 // changes. A tile-wide dash phase keeps a continuous run across turns.
 for(const auto* row=start;dashSame(row,start);++row){
  const double lo=FMath::Max(row->start,origin),hi=FMath::Min(row->end,origin+length);
  if(hi<=lo)continue;
  auto insert=[&](double s){if(s-origin>.025&&s-origin<length-.025)samples.Add(s-origin);};
  insert(lo);insert(hi);
  for(double s=9.*FMath::FloorToDouble(lo/9.);s<hi;s+=9.){
   if(s>lo)insert(s);
   if(s+3.94>lo&&s+3.94<hi)insert(s+3.94);
  }
 }
 if(samples.IsEmpty())return;
 for(int k=0;k<=uniform;k++)samples.Add(length*k/uniform);
 samples.Sort();
 int n=1;
 for(int k=1;k<samples.Num();k++){
  if(samples[k]-samples[n-1]<.025){if(k==samples.Num()-1)samples[n-1]=length;continue;}
  samples[n++]=samples[k];
 }
 samples.SetNum(n);
}
static void showDashes(const DividerSpan* start,Builder& b,Tile& tile,int first){
 auto& vertices=b.parts[Boulevard].ProcVertexBuffer;
 for(int j=first;j+3<vertices.Num();j+=4){
  const auto& a=vertices[j];const auto& c=vertices[j+2];
  if(a.UV1.Y!=-2.||a.Color.G>=128||a.UV0.Y>.20||c.UV0.Y<-.20)continue;
  // Preserve measured paint, including a stop bar or an overlapping line.
  if(a.Color.B&1)continue;
  const double mid=.5*(a.UV0.X+c.UV0.X);
  const double phase=.5*(a.UV2.X+c.UV2.X);
  if(phase<=0.||phase>=a.UV2.Y||FMath::Fmod(mid,9.)<3.94)continue;
  for(const auto* row=start;dashSame(row,start);++row){
   if(mid<row->start||mid>row->end)continue;
   const int id=int(row-SeoulDividers::dashes);
   for(int k=0;k<4;k++)vertices[j+k].Color.B|=1;
   tile.dashed.AddUnique(id);
   ++tile.dividerFaces;
   break;
  }
 }
}
bool checkDashes(){
 if(!streetPaintEnabled())return false;
 FIntPoint lastKey(INT32_MIN,INT32_MIN);int seen=0,faces=0,masked=0;
 for(const auto& d:SeoulDividers::dashes){
  FIntPoint key(d.tx,d.ty);
  if(lastKey!=key){
   for(auto& it:tiles)it.Value.clear();
   tiles.Empty();if(!build(key))return false;
   const auto& built=tiles.FindChecked(key);
   masked+=built.dashed.Num();faces+=built.dividerFaces;
   lastKey=key;
   if(seen%6==0)CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
  }
  if(d.start<0.||d.end>d.total||d.end-d.start<10.79||!dashStart(key,d.road))return false;
  if(tiles.FindChecked(key).dashed.Contains(seen)){
   UE_LOG(LogTemp,Display,TEXT("DIVIDER_MASK interval=%d tx=%d ty=%d mesh=%d"),seen,d.tx,d.ty,d.road);
  }
  ++seen;
 }
 UE_LOG(LogTemp,Display,TEXT("DIVIDER_CHECK spans=%d changed=%d faces=%d"),seen,masked,faces);
 return masked>0&&faces>=masked;
}
