// Open only wall intervals intersecting the two mapped covered ways. The
// rest of each tower and the mall stay on their surveyed footprint.
bool accessWall(Builder& b,const Block& site,P a,P d,double az,double dz){
 auto cuts=SeoulRoads::Venezia::openings({a.X,a.Y},{d.X,d.Y});
 if(cuts.empty())return false;
 double width=(d-a).Size(),sill=-1.e8;
 for(auto cut:cuts){
  const int steps=FMath::Max(2,FMath::CeilToInt(width*(cut.second-cut.first)/.5));
  for(int j=0;j<=steps;j++){
   auto p=a+(d-a)*FMath::Lerp(cut.first,cut.second,double(j)/steps);
   double road=terrain(p);
   for(int id:SeoulRoads::Venezia::links){
    const auto& link=network.links[id];
    auto u=network.nodes[link.a].p,v=network.nodes[link.b].p;
    auto s=FMath::Clamp((xy(p)-u).dot(v-u)/(v-u).size2(),0.,1.);
    if((xy(p)-u-(v-u)*s).size2()<5.1)road=FMath::Max(road,network.zAt(id,s*link.len));
   }
   sill=FMath::Max(sill,road+.137+SeoulRoads::Venezia::Ceiling+.17);
  }
 }
 sill=FMath::Min(site.top-.1,sill);
 auto facade=Front::fit(site.skin,width,site.top-site.datum,site.reported,site.usage==1||site.usage==2);
 panel(b,site,a,d,sill,sill,site.top,facade.count,facade.storey,false,false);
 auto solid=[&](double left,double right){
  if((right-left)*width<.015)return;
  P l=a+(d-a)*left,r=a+(d-a)*right;
  panel(b,site,l,r,FMath::Lerp(az,dz,left),FMath::Lerp(az,dz,right),sill,
        FMath::Max(1,FMath::RoundToInt((r-l).Size()/3.4)),3.7,site.usage==1,false);
 };
 double prev=0.;
 for(auto cut:cuts){
  solid(prev,cut.first);
  auto mid=a+(d-a)*((cut.first+cut.second)*.5);
  double gap=width*(cut.second-cut.first);
  if(gap>.12)b.beam(Slate,mid,(d-a)/width,sill-.13,gap+.025,.32,.22);
  prev=cut.second;
 }
 solid(prev,1.);
 return true;
}

// Tie the lining to the same cross-sections as the asphalt. The upper
// parking aisles stay independent. No measured clearance is available here.
void accessLining(Builder& b,P p,P q,P n,P m,double za,double zb,int part){
 constexpr double side=SeoulRoads::Venezia::Edge-.052; // skin inside the retaining wall
 constexpr double high=SeoulRoads::Venezia::Ceiling;
 auto u=(q-p).GetSafeNormal();
 double len=(q-p).Size();
 auto liner=[&](int mat,double a,double z,double c,double h){
  V v0=pos(p+n*a-u*.014,za+z),v1=pos(q+m*a+u*.014,zb+z);
  V v2=pos(q+m*c+u*.014,zb+h),v3=pos(p+n*c-u*.014,za+h);
  P uv(len*.41,FMath::Max(.02,FMath::Sqrt((a-c)*(a-c)+(z-h)*(z-h))*.44));
  b.face(mat,v0,v1,v2,v3,P(0.,0.),uv);
  b.face(mat,v3,v2,v1,v0,P(0.,0.),uv);
 };
 liner(Concrete,-side,high,side,high);
 for(double sign:{-1.,1.}){
  const double x=side*sign;
  liner(Slate,x,-.24,x,.53);
  liner(Concrete,x,.53,x,1.12);
  liner(Gold,x,1.12,x,1.25);
  liner(Cement,x,1.25,x,high+.1);
  liner(Concrete,x,.14,x-sign*.17,.14);
  liner(Slate,x-sign*.17,.14,x-sign*.17,-.03);
  if(part%3==1)b.beam(Paint,p+n*(x-sign*.033),u,za+.35,.22,.034,.065);
 }
 if(part%3==0){
  const auto lamp=(p+q)*.5;
  b.beam(Slate,lamp,u,(za+zb)*.5+high-.065,1.52,.38,.07);
  b.beam(Light,lamp,u,(za+zb)*.5+high-.081,1.36,.26,.026);
 }
}

// Continue the cover to the actual crossings of the podium facade on
// the two on-grade end pieces. The longer middle part has a fitted grade.
void accessEnds(Builder& b,const RoadLevels::Strip& road,bool start){
 const auto& pts=SeoulRoads::Venezia::centre;
 const auto& end=start?road.samples.front():road.samples.back();
 auto point=[&](int i){return P(pts[i].x,pts[i].y);};
 P edge=planar(end.p),normal=planar(end.n);
 P v=point(start?1:10);
 auto axis=(start?edge-v:v-edge).GetSafeNormal();
 P n(-axis.Y,axis.X);
 double zv=terrain(v)+.137;
 if(start){
  accessLining(b,v,edge,n,normal,zv,end.z+.137,2);
  P mouth=v+(point(0)-v).GetSafeNormal()*5.2;
  accessLining(b,mouth,v,n,n,terrain(mouth)+.137,zv,0);
 }else{
  P half=(edge+v)*.5;
  accessLining(b,edge,half,normal,n,end.z+.137,terrain(half)+.137,0);
  accessLining(b,half,v,n,n,terrain(half)+.137,zv,1);
  P mouth=v+(point(11)-v).GetSafeNormal()*3.1;
  accessLining(b,v,mouth,n,n,zv,terrain(mouth)+.137,2);
 }
}

