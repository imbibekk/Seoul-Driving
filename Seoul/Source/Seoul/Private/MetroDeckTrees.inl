// Preserve the surveyed trunk. Prefer a lateral crown cut to changing
// tree height. If the available envelope is too small for either, omit
// the instance. Road and rail clearances use the same metre coordinates.
struct CrownRoom {
 double wide=1.,tall=1.;
 void clip(double horizontal,double vertical,double radius,double height){
  if(horizontal>=radius||vertical>=height)return;
  const double side=FMath::Clamp(horizontal/radius,0.,1.);
  const double low=FMath::Clamp(vertical/height,0.,1.);
  if(side>=low)wide=FMath::Min(wide,side);
  else tall=FMath::Min(tall,low);
 }
 bool apply(V& scale)const{
  if(wide<.46||tall<.55)return false;
  const double ratio=FMath::Min(wide,FMath::Sqrt(tall));
  scale.X*=ratio;scale.Y*=ratio;scale.Z*=tall;
  return true;
 }
};
bool roomForTree(P p,double ground,double radius,double height,V& scale)const{
 if(!fitBridgeTree(p,ground,radius,height,scale))return false;
 if(!namsanActive||radius<.02||height<.1)return true;
 const auto root=xy(p);
 CrownRoom room;
 network.around(root,radius+1.,[&](int id){
  const auto& e=network.links[id];
  if((!(e.flags&2)&&!spanGround.approach(id))||
     e.flags&(SeoulRoads::Network::coveredFlag|SeoulRoads::Network::gradedFlag)||
     e.len<.05||!network.activeLink(id))return;
  auto a=network.nodes[e.a].p,b=network.nodes[e.b].p;
  const double along=FMath::Clamp((root-a).dot(network.dir(id)),0.,e.len);
  const auto d=root-a-network.dir(id)*along;
  const double edge=.5*e.width+.42;
  if(d.size2()>=FMath::Square(edge+radius))return;
  const double level=network.zAt(id,along);
  const double h=spanGround.join(a,b,network.nodes[e.a].z,network.nodes[e.b].z,root,level)-ground;
  // A low ramp beside the tree is below the first branches. The
  // standard ground tests still check the trunk against its pavement.
  if(h<=1.6)return;
  room.clip(d.length()-edge,h-1.05,radius,height);
 });
 return room.apply(scale);
}
// These source pins were excluded by the old low road profile. Check
// both heights before counting them as new inputs. The crown can still
// be obstructed even though the ground below the deck is accessible.
bool elevatedSource(FIntPoint key,int pin,P p,int species,double soil){
 struct Mark{int tx,ty,index,kind,id;uint64 way;double x,y;};
 static constexpr Mark surveyed[]={
  {3,-2,304,2,435077,183521078ULL,3254.4,-1901.2},
  {3,-2,315,2,435076,180192152ULL,3260.2,-1895.4},
  {14,8,292,0,369037,472289230ULL,14822.5,8350.5}
 };
 for(const auto& m:surveyed)if(pin==m.index&&key==FIntPoint(m.tx,m.ty)){
  if((p-P(m.x,m.y)).GetAbsMax()>.012||species!=m.kind||m.id>=int(network.links.size()))return false;
  const auto& e=network.links[m.id];
  const auto d=xy(p)-network.nodes[e.a].p;
  const double s=FMath::Clamp(d.dot(network.dir(m.id)),0.,e.len);
  const double rise=FMath::Lerp(SeoulLevels::lift(e.a),SeoulLevels::lift(e.b),s/e.len);
  const double above=network.zAt(m.id,s)-soil;
  if(e.way!=m.way||(d-network.dir(m.id)*s).length()>e.width*.5+.74||
     above<=3.1||above-rise>3.1)return false;
  ++gradeStats.recovered;
  UE_LOG(LogTemp,Display,TEXT("AVENUE_RAISED tile=%d,%d pin=%d span=%d head=%.2f former=%.2f"),m.tx,m.ty,pin,m.id,above,above-rise);
 }
 return true;
}
