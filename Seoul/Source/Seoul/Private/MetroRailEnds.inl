// Preserve the original track distance reference. Chainages before the
// first station can be negative. The Ttukseom stub was a projection of
// the platform tangent and missed the surveyed bend by about 20 m.
bool continueRail(int number,Track& r){
 for(int side=0;side<2;side++){
  const int i=number*2+side;
  const auto& ext=SeoulRailEnds::endRuns[i];
  if(ext.index!=i||ext.points<2||ext.bents<1||ext.remove>r.points.Num()-3)return false;
  const bool before=!side;
  if(ext.remove){
   if(before)return false;
   r.points.SetNum(r.points.Num()-ext.remove);
   r.arc.SetNum(r.points.Num());
   r.supports.RemoveAll([&](const V& q){return q.X>r.arc.Last();});
  }
  const int anchor=before?0:r.arc.Num()-1;
  V previous=r.points[anchor];
  if((previous-V(ext.start.x,ext.start.y,ext.start.z)).GetAbsMax()>.002)return false;
  const double ref=r.arc[anchor];
  r.join[side]=ref;
  double travel=0.;
  if(before){
   r.points.InsertDefaulted(0,ext.points);
   r.arc.InsertDefaulted(0,ext.points);
  }
  for(int j=0;j<ext.points;j++){
   const auto& xyz=ext.path[j];
   const V point(xyz.x,xyz.y,xyz.z);
   const double length=(point-previous).Size2D();
   if(length<.93||length>5.3||FMath::Abs(point.Z-previous.Z)>.044*length)return false;
   travel+=length;
   if(before){
    r.points[ext.points-1-j]=point;
    r.arc[ext.points-1-j]=ref-travel;
   }else{
    r.points.Add(point);r.arc.Add(ref+travel);
   }
   previous=point;
  }
  for(int j=0;j<ext.bents;j++){
   const auto& pier=ext.columns[j];
   if(pier.x<=0.||pier.x>travel||pier.y>pier.z)return false;
   // Source offsets are measured looking out of the station.
   if(before)r.supports.Insert(V(ref-pier.x,-pier.z,-pier.y),0);
   else r.supports.Add(V(ref+pier.x,pier.y,pier.z));
  }
 }
 r.through=true;
 return true;
}

// Assign the additional two rides only after checking both published
// directions and the exact transit graph IDs. The older trip IDs stay
// stable for saved review routes and existing launch scripts.
bool connectCampus(){
 auto& r=tracks[0];
 if(!r.through||r.line!=2||r.stations.Num()!=6||departures.Num()!=20||
    platforms.Num()!=341||platforms[18].line!=2||platforms[18].code!=209||
    platforms[19].line!=2||platforms[19].code!=210||
    platforms[19].korean.ids!=r.stations.Last().name.ids)return false;
 int n=0;
 for(const auto& leg:cityLegs)if((leg.a==19&&leg.b==18)||(leg.a==18&&leg.b==19)){
  if(leg.source!=20||leg.seconds!=90||leg.metres!=1100)return false;
  n|=leg.a==19?1:2;
 }
 if(n!=3)return false;
 const auto& hall=platforms[18];
 double best=100.,stop=-1.;
 for(int j=1;j<r.arc.Num();j++){
  if(r.arc[j]<r.join[1])continue;
  const P a=r.groundAt(r.arc[j-1]),u=r.groundAt(r.arc[j])-a;
  const double fraction=project(hall.point,a,u);
  const double gap=(hall.point-a-u*fraction).Size();
  if(gap<best){best=gap;stop=FMath::Lerp(r.arc[j-1],r.arc[j],fraction);}
 }
 if(best>2.25||r.arc.Last()-stop<75.||stop-r.stations.Last().s<958.)return false;
 const auto& ext=SeoulPlatforms::decks[6];
 if(ext.line||ext.index!=6||FMath::Abs(ext.s-stop)>2.5||ext.s+ext.half>r.arc.Last()-8.)return false;
 stop=ext.s;
 best=(r.groundAt(stop)-hall.point).Size();if(best>2.5)return false;
 r.stations.Add({stop,hall.korean,TEXT("Hanyang Univ."),ext.half});
 r.sectionSeconds.Add(90);r.sectionMetres.Add(1100);
 departures.Add({0,5,1});departures.Add({0,6,-1});
 UE_LOG(LogTemp,Display,TEXT("RAIL_EXTENSION pairs=%d station=209 offset=%.2f platform=%.2f length=%.2f run=%.1f"),
  departures.Num(),best,stop,r.leg(5,1),r.run(5,1).duration);
 return FMath::Abs(r.run(5,1).duration-90.)<.05;
}
