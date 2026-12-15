// Included in FMetroScene. Coordinates in local projected metres.
struct WalkRow { V a,b; double f; };
bool timberPath(Tile& tile,Builder& b,P start,P dir,double len,double half,double distance){
 P side(-dir.Y,dir.X),mid=start+dir*(len*.5);
 if(len<13.||half<.78||half>1.625||courtClearing(mid))return false;
 const double crossGrade=(terrain(mid+side)-terrain(mid-side))*.5;
 if(!SeoulTrail::use(len,half*2.,crossGrade))return false;
 if(tile.type(start+dir*2.)!=1||tile.type(start+dir*(len-2.))!=1)return false;
 // Stay off unmodeled gaps on the river.
 for(double d=0.;d<len;d+=4.)if(channelGap(start+dir*d)||tile.type(start+dir*d)==2)return false;
 int count=FMath::CeilToInt(len/1.66);
 auto row=[&](double t){
  P c=start+dir*t,l=c-side*half,r=c+side*half;
  auto profile=SeoulTrail::deck(t,len,terrain(l),terrain(r),terrain(c),half);
  return WalkRow{pos(l,profile.left),pos(r,profile.right),profile.blend};
 };
 auto line=[&](int material,V p,V q,double w,double h){
  V right(side.X*w*.5,side.Y*w*.5,0),up(0,0,h);
  b.face(material,p-right+up,q-right+up,q+right+up,p+right+up);
  b.face(material,p-right,q-right,q-right+up,p-right+up);
  b.face(material,q+right,p+right,p+right+up,q+right+up);
  b.face(material,p+right,p-right,p-right+up,p+right+up);
  b.face(material,q-right,q+right,q+right+up,q-right+up);
  b.face(material,p+right,q+right,q-right,p-right);
 };
 auto a=row(0.);
 const int downhill=crossGrade>0?-1:1;
 bool connected=false;
 for(int j=0;j<count;j++){
  double from=len*j/count,to=len*(j+1)/count;
  auto e=row(to);
  P p=start+dir*from,q=start+dir*to;
  // A single surface and diagonal for each collision patch and visible quad.
  b.face(TimberWalk,a.a,e.a,e.b,a.b,P(distance+from,-1),P(distance+to,1));
  double shoulderStart=distance+from,shoulderEnd=distance+to;
  for(int s:{-1,1}){
   V u=s<0?a.a:a.b,v=s<0?e.a:e.b;
   P o=side*(s*half);
   V bottomA=pos(p+o,terrain(p+o)-.14),bottomB=pos(q+o,terrain(q+o)-.14);
   if(s>0)b.face(Bark,bottomB,bottomA,u,v,P(shoulderStart/3.,0.),P(shoulderEnd/3.,.5));
   else b.face(Bark,bottomA,bottomB,v,u,P(shoulderStart/3.,0.),P(shoulderEnd/3.,.5));
  }
  // Longitudinal members, steel cable and cap. Leave both ramp ends clear.
  const bool rail=from>=2.2&&to<=len-2.2&&a.f>.33&&e.f>.33;
  if(rail){
   auto railEnd=[&](WalkRow r){return (downhill<0?r.a:r.b)-V(side.X,side.Y,0)*(.058*downhill);};
   V u=railEnd(a),v=railEnd(e);
   auto post=[&](V base){
    P at(base.X,base.Y);
    b.beam(Bark,at,dir,base.Z-.106,.116,.126,1.151);
    b.beam(Metal,at,dir,base.Z-.02,.141,.148,.176);
    b.beam(Concrete,at,dir,base.Z+.941,.119,.131,.039);
   };
   if(!connected)post(u);
   post(v);
   line(Bark,u+V(0,0,1.012),v+V(0,0,1.012),.152,.075);
   line(Bark,u+V(0,0,.049),v+V(0,0,.049),.079,.089);
   for(double z:{.405,.727})line(Metal,u+V(0,0,z),v+V(0,0,z),.022,.024);
  }
  connected=rail;
  const int index=tile.walkPanels.Add(WalkPanel{p,dir,to-from,half,a.a.Z,e.a.Z,e.b.Z,a.b.Z,rail?downhill:0});
  FIntPoint lo=tile.bin(p-P(6.,6.)),hi=tile.bin(p+P(6.,6.));
  for(int iy=lo.Y;iy<=hi.Y;iy++)for(int ix=lo.X;ix<=hi.X;ix++)
   tile.panelBins.FindOrAdd(FIntPoint(ix,iy)).Add(index);
  a=e;
 }
 tile.timberMetres+=len;
 return true;
}
template<class Fn>
bool walkNear(P p,Fn query)const{
 for(const auto& pair:tiles){
  const auto& t=pair.Value;
  if(t.walkPanels.IsEmpty()||(t.origin+P(500,500)-p).GetAbsMax()>505.)continue;
  if(const auto* bucket=t.panelBins.Find(t.bin(p))){
   for(int k:*bucket){
    const auto& patch=t.walkPanels[k];
    const double along=(p-patch.base)|patch.dir;
    const double offset=cross(patch.dir,p-patch.base);
    if(query(patch,along,offset))return true;
   }
  }
 }
 return false;
}
double timberHeight(P p,double initialZ)const{
 double best=initialZ;
 walkNear(p,[&](const WalkPanel& panel,double u,double v){
  if(u<-.0001||u>panel.len+.0001||FMath::Abs(v)>panel.half+.0001)return false;
  const double h=panel.height(u,v);
  best=FMath::Max(best,h);
  return false;
 });
 return best;
}
bool timberFence(P p,double radius,double eyeZ=-1.e9)const{
 return walkNear(p,[&](const WalkPanel& panel,double u,double v){
  if(!panel.rail)return false;
  const double end=FMath::Clamp(u,0.,panel.len);
  const double bar=panel.rail*(panel.half-.058);
  return FMath::Square(u-end)+FMath::Square(v-bar)<FMath::Square(radius+.08)&&eyeZ<panel.height(end,bar)+1.19;
 });
}
double timberSlope(P p,P axis)const{
 double value=0.;
 walkNear(p,[&](const WalkPanel& panel,double u,double v){
  if(u<0.||u>panel.len||FMath::Abs(v)>panel.half)return false;
  const double grade=((panel.b-panel.a)+(panel.c-panel.d))*.5/panel.len;
  const double bank=((panel.d-panel.a)+(panel.c-panel.b))*.25/panel.half;
  value=grade*(axis|panel.dir)+bank*cross(panel.dir,axis);return true;
 });
 return FMath::Clamp(value,-.48,.48);
}
