TArray<Order> planned;
void refreshWalk(int id){
 const Order& base=planned[id];
 auto& line=offers[id];line=base;
 P origin=line.at(0.);
 TArray<P> posts;
 TArray<int> near;
 double range=line.path.length()+14;
 for(auto& item:tiles)for(P p:item.Value.posts)if((p-origin).SizeSquared()<range*range)posts.Add(p);
 for(int k=0;k<docks.Num();k++)if((docks[k].centre-origin).Size()<range+15.)near.Add(k);
 int hits[5]={};
 P firstHit;bool firstFound=false;
 auto blocked=[&](XY q){
  P p=pt(q);
  if(!within(p)||!free(p,.292)){
   if(!firstFound){firstFound=true;firstHit=p;}
   ++hits[trunkHit(p,.292)?0:1];return true;
  }
  for(P post:posts)if((post-p).SizeSquared()<.454*.454){++hits[2];return true;}
  for(int k:near){
   const auto& d=docks[k];P delta=p-d.centre;
   if(FMath::Abs(delta|d.u)<d.slots*.415+.397&&FMath::Abs(delta|d.side())<1.19){++hits[3];return true;}
  }
  // Keep the approach and exit registered with each marked crossing.
  for(auto& call:base.calls){
   XY a=base.path.at(call.start).p,b=base.path.at(call.end).p;
   XY u=(b-a).unit();double d=(q-a).dot(u);
   if(d>.16&&d<(b-a).length()-.16&&std::abs((q-a).det(u))>1.06&&std::abs((q-a).det(u))<6.){
    // A parallel sidewalk can lie in the same projected strip as the
    // crossing. Constrain only the part actually walking across the road.
    double along=base.path.nearest(q).s;
    if(along<call.start||along>call.end)continue;
    ++hits[4];return true;
   }
  }
  return false;
 };
 Route path;
 int changed=SeoulDetour::fit(base.path,path,blocked);
 if(changed>0){
  for(auto& c:line.calls){
   c.start=path.nearest(base.path.at(c.start).p).s;
   c.end=path.nearest(base.path.at(c.end).p).s;
  }
  line.path=std::move(path);
 }
 if(checking){
  UE_LOG(LogTemp,Display,TEXT("SIDE_FIT %d %d %.3f %.3f %d %d %d %d %d"),id,changed,base.path.length(),line.path.length(),hits[0],hits[1],hits[2],hits[3],hits[4]);
  if(changed<0)UE_LOG(LogTemp,Warning,TEXT("SIDE_TIGHT %d %.3f %.3f"),id,firstFound?firstHit.X:0.,firstFound?firstHit.Y:0.);
  for(const auto& knot:line.path.track)UE_LOG(LogTemp,Display,TEXT("SIDE_PT %d %.4f %.4f"),id,knot.p.x,knot.p.y);
 }
}
