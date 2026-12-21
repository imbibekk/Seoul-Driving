// Short paired centre stripes. The caller attaches these to the exact
// surface used by the car. Preserve the original steering boundaries.
using CentrePair=SeoulPairs::Run;
const CentrePair* pairStart(FIntPoint key,int road)const{
 if(!streetPaintEnabled()||!samilActive)return nullptr;
 const auto& rows=SeoulPairs::jobs;
 int i=firstPaintRecord(rows,key,road);
 if(i>=int(UE_ARRAY_COUNT(rows)))return nullptr;
 const auto& e=rows[i];
 return paintReady(key,road,e.tx,e.ty,e.road)?&e:nullptr;
}
static P medianXY(const CentrePair& section,int k){
 const auto& p=SeoulPairs::samples[section.first+k];
 return P(p.x,p.y);
}
void guardPaint(Tile& tile,Builder& spec,const CentrePair& section){
 // The two short, clear locations use inset ends and no rails across turns.
 V last=V::ZeroVector;
 int prev=-1;
 for(int k=2;k<section.count-2;k+=2){
  P q=medianXY(section,k),axis=(medianXY(section,k+1)-medianXY(section,k-1)).GetSafeNormal();
  const double z=terrain(q)+.12;const V bottom=pos(q,z);
  const bool posts=section.guard==2;
  spec.ink(0x303031);
  spec.beam(Heritage,q,axis,z-.27,.142,.132,.333);
  spec.ink(posts?0xdb431e:0x252929);
  spec.beam(Heritage,q,axis,z+.023,.086,.084,posts?.704:.817);
  spec.ink(posts?0xeeeada:0xffc126);
  for(double h:{.38,.56})spec.beam(Heritage,q,axis,z+h,.09,.088,.071);
  tile.publicFixtures.Emplace(q.X,q.Y,.073);
  if(!posts&&prev>=0){
   const V up(0.,0.,1.);
   spec.ink(0x36393a);
   for(double h:{.22,.465,.774})shelterStrut(spec,last+up*h,bottom+up*h,.042,.047,up,Heritage);
   const int num=FMath::CeilToInt((bottom-last).Size()/.175);
   for(int t=1;t<num;t++){
    V test=FMath::Lerp(last,bottom,double(t)/num);
    tile.publicFixtures.Emplace(test.X,test.Y,.049);
   }
  }
  last=bottom;prev=k;++tile.pairPosts;
 }
}
bool addCentrePaint(FIntPoint key,int road,int lanes,double length,Tile& tile,Builder& spec,FieldSheet& sheet,const CentrePair* start){
 for(const auto* e=start;e<SeoulPairs::jobs+UE_ARRAY_COUNT(SeoulPairs::jobs);++e){
  if(!paintReady(key,road,e->tx,e->ty,e->road))break;
  if((lanes!=2&&lanes!=4&&lanes!=6)||lanes!=e->lanes||e->count<10||FMath::Abs(length-e->total)>.08||
     !stripeStatus.IsValidIndex(e->shape)||stripeStatus[e->shape]!=1||e->first<0||e->first+e->count>int(UE_ARRAY_COUNT(SeoulPairs::samples)))return false;
  auto& piece=sheet.pieces.FindOrAdd(road);
  for(int side:{-1,1}){
   P last=P::ZeroVector;
   for(int k=0;k<e->count;k++){
    const double half=SeoulPairs::samples[e->first+k].half;
    if(half<.118||half>.247)return false;
    const P axis=(medianXY(*e,FMath::Min(k+1,e->count-1))-medianXY(*e,FMath::Max(0,k-1))).GetSafeNormal();
    P paintTip=medianXY(*e,k)+P(-axis.Y,axis.X)*(half*side);
    if(k){
     if((paintTip-last).Size()>1.62||(paintTip-last).Size()<.66)return false;
     auto& f=piece.paths.AddDefaulted_GetRef();
     f.source=e->shape;f.a=last;f.b=paintTip;f.trace=f.claim=0;f.type=1;f.style=1;f.boundary=lanes/2;f.restored=true;
     ++tile.pairStrokes;
    }
    last=paintTip;
   }
  }
  if(e->guard)guardPaint(tile,spec,*e);
  ++tile.pairSections;
 }
 return true;
}
bool verifyCentrePairs(){
 int runs=0,expected=0,drawn=0,posts=0,guardChecks=0;
 FIntPoint lastKey(INT32_MIN,INT32_MIN);
 for(const auto& e:SeoulPairs::jobs){
  FIntPoint key(e.tx,e.ty);
  if(key!=lastKey){
   for(auto& t:tiles)t.Value.clear();
   tiles.Empty();if(!build(key))return false;
   const auto& layer=tiles.FindChecked(key);
   if(layer.pairStrokes!=layer.pairDrawn){
    UE_LOG(LogTemp,Error,TEXT("PAIR_VISIBILITY_FAIL %d %d %d %d"),key.X,key.Y,layer.pairStrokes,layer.pairDrawn);return false;
   }
   runs+=layer.pairSections;drawn+=layer.pairDrawn;posts+=layer.pairPosts;
   lastKey=key;
   if(runs%4==0)CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
  }
  expected+=2*(e.count-1);
  if(e.guard){
   for(int j=2;j<e.count-2;j+=2){
    const P p=medianXY(e,j),axis=(medianXY(e,j+1)-medianXY(e,j-1)).GetSafeNormal();
    if(free(p,.21))return false;
    for(int side:{-1,1}){
     P at=p+P(-axis.Y,axis.X)*(1.37*side);
     if(!roadClear(at,1.23,terrain(at)+.137,false)){
      UE_LOG(LogTemp,Error,TEXT("PAIR_CLEARANCE_FAIL %d %.2f %.2f"),e.shape,at.X,at.Y);return false;
     }
     ++guardChecks;
    }
   }
  }
 }
 UE_LOG(LogTemp,Display,TEXT("PAIR_REVIEW spans=%d expected=%d shown=%d supports=%d clear=%d"),runs,expected,drawn,posts,guardChecks);
 return runs==int(UE_ARRAY_COUNT(SeoulPairs::jobs))&&drawn==expected&&guardChecks==posts*2&&posts>0;
}
