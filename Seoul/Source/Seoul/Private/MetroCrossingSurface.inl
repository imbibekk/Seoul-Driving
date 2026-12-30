// Crossing coordinates are surveyed in plan. Project each stripe corner
// onto the triangles emitted for that same ground road, after the lane
// material and crossfall have been chosen. An overhead route can occupy
// the very same XY. It must never receive a ground crossing.
struct ZebraGroup {
 int id,material,first,count;
 P at;
 bool snapped;
 FIntPoint source;
 int road;
};
struct PaintStats{
 int marks=0,snapped=0,corners=0,projected=0,onOutside=0,uncovered=0;
 double low=1000.,high=-1000.;
} paintStats;
bool finishStripes(Tile& t,Builder& street,Builder& markBuffer,FIntPoint key,const TArray<ZebraGroup>& groups){
 if(groups.IsEmpty())return true;
 // Only index spatial bins containing paint. Positions here are in
 // centimetres and relative to this tile, just like the road buffers.
 struct Triangle {V a,b,c;int road;bool deck;};
 TMap<FIntPoint,TArray<Triangle>> bins;
 auto box=[](const V& p){
  return FIntPoint(FMath::FloorToInt(p.X/1200.),FMath::FloorToInt(p.Y/1200.));
 };
 for(int mat:{int(Paint),int(Gold)})
  for(const auto& corner:markBuffer.parts[mat].ProcVertexBuffer)bins.FindOrAdd(box(corner.Position));
 if(bins.IsEmpty())return false;
 for(int m:{int(Boulevard),int(Road)}){
  const auto& faces=street.parts[m];
  const auto& ix=faces.ProcIndexBuffer;
  const auto& vertices=faces.ProcVertexBuffer;
  for(int j=0;j+2<ix.Num();j+=3){
   const auto& corner=vertices[ix[j]];
   const bool deck=m==Boulevard&&street.elevatedFaces.Contains(int(ix[j]));
   int tagged=-1;
   if(m==Boulevard)for(const auto& patch:street.upperPaint)if(int(ix[j])>=patch.begin&&int(ix[j])<patch.end){
    tagged=patch.road;break;
   }
   if(deck&&tagged<0)continue;
   const V a=corner.Position,b=vertices[ix[j+1]].Position,c=vertices[ix[j+2]].Position;
   FIntPoint lo=box(a.ComponentMin(b).ComponentMin(c)),hi=box(a.ComponentMax(b).ComponentMax(c));
   if(tagged>=0){
    --lo.X;--lo.Y;++hi.X;++hi.Y;
   }
   for(int y=lo.Y;y<=hi.Y;++y)for(int x=lo.X;x<=hi.X;++x)
    if(auto* cellFaces=bins.Find({x,y}))cellFaces->Add({a,b,c,tagged,deck});
  }
 }
 auto surface=[&](const V& p,double& answer,bool& inPlan,int road,double& lip){
  bool found=false;
  for(const auto& f:bins.FindChecked(box(p))){
   if(road>=0?f.road!=road:f.deck)continue;
   const V a=f.b-f.a,b=f.c-f.a,c=p-f.a;
   const double det=a.X*b.Y-a.Y*b.X;
   if(FMath::Abs(det)<.005)continue;
   const double u=(c.X*b.Y-c.Y*b.X)/det,v=(a.X*c.Y-a.Y*c.X)/det;
   if(u<-.00001||v<-.00001||u+v>1.00001){
    // Small outer fragments of a registered polygon can extend to
    // the raised kerb. Inherit the grade of this exact road edge.
    if(road>=0&&!found){
     auto testEdge=[&](const V& startPt,const V& endPt){
      const V dir=endPt-startPt;
      const double len2=dir.X*dir.X+dir.Y*dir.Y;
      if(len2<.01)return;
      const V d=p-startPt;
      const double ratio=FMath::Clamp((dir.X*d.X+dir.Y*d.Y)/len2,0.,1.);
      const V nearPt=startPt+ratio*dir;
      const double gap=(nearPt-p).Size2D();
      if(gap<lip&&FMath::Abs(nearPt.Z-p.Z)<800.){
       lip=gap;answer=nearPt.Z;
      }
     };
     testEdge(f.a,f.b);testEdge(f.b,f.c);testEdge(f.c,f.a);
    }
    continue;
   }
   inPlan=true;
   const double h=f.a.Z+u*a.Z+v*b.Z;
   // Do not project into a different level or the inside of a tunnel.
   if(road>=0?FMath::Abs(h-p.Z)>800.:(h>p.Z+12.||h<p.Z-27.))continue;
   if(!found||h>answer)answer=h;
   found=true;
  }
  return found;
 };
 for(const auto& group:groups){
  auto& section=markBuffer.parts[group.material];
  int borne=0,rejected=0,fringe=0;double longest=0.,lift=0.;
  for(int i=group.first;i<group.first+group.count;++i){
   auto& p=section.ProcVertexBuffer[i].Position;
   double level=0.;
   bool plan=false;
   double lip=1.e8;
   if(surface(p,level,plan,group.road,lip)){
    lift=FMath::Max(lift,FMath::Abs(level-p.Z));
    // Offset just over one centimetre for long views on Metal.
    p.Z=level+1.24;
    if(verifyGrade){
     paintStats.low=FMath::Min(paintStats.low,p.Z-level);
     paintStats.high=FMath::Max(paintStats.high,p.Z-level);
    }
    ++borne;
   }else if(group.road>=0&&lip<190.){
    longest=FMath::Max(longest,lip);++fringe;
    p.Z=level+1.24;
   }else{
    if(plan)++rejected;
    // The kerb apron or lane mesh can belong to a neighbouring tile.
    // Keep its surveyed plan without moving it to a different road.
    const P xyPos(p.X*.01+street.base.X,p.Y*.01+street.base.Y);
    p.Z=(terrain(xyPos)+.144-street.base.Z)*100.;
   }
   section.SectionLocalBox+=p;
  }
  if(group.id==-2){
   if(verifyGrade)UE_LOG(LogTemp,Display,TEXT("SCHOOL_PAINT tile=%d,%d ink=%d corners=%d contact=%d rejected=%d"),
     key.X,key.Y,group.material,group.count,borne,rejected);
   if(verifyGrade&&(borne!=group.count||rejected))return false;
   continue;
  }
  if(verifyGrade){
   if(group.road>=0)UE_LOG(LogTemp,Display,TEXT("PAINT_APPROACH tile=%d,%d pin=%d road=%d exact=%d rim=%d corners=%d edge=%.2f grade=%.2f"),
     key.X,key.Y,group.id,group.road,borne,fringe,group.count,longest*.01,lift*.01);
   ++paintStats.marks;
   paintStats.corners+=group.count;paintStats.projected+=borne;
   if(group.snapped)++paintStats.snapped;
   if(!borne)++paintStats.uncovered;
   if(borne*2<group.count)++paintStats.onOutside;
   if(FParse::Param(FCommandLine::Get(),TEXT("ZebraInventory"))||!borne||(key==FIntPoint(-9,3)&&group.id==57))
    UE_LOG(LogTemp,Display,TEXT("PAINT_SEAT tile=%d,%d pin=%d at=%.3f,%.3f hit=%d vertices=%d fallback=%d grade=%d"),
     group.source.X,group.source.Y,group.id,group.at.X,group.at.Y,borne,group.count,group.snapped?1:0,rejected);
  }
 }
 // Separate mesh preserves shade cast by a vehicle or structure and
 // prevents the painted stripe from casting its own detached shadow.
 t.stripes=markBuffer.finish(owner,false);
 return t.stripes&&!t.stripes->CastShadow;
}
