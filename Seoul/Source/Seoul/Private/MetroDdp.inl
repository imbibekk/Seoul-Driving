// Existing DDP parcel, curved facade and roof. The distance to the
// planted edge and the local profile are estimates constrained by the ring.
// The original footprint stays in the pedestrian and road collision index.
bool madeDdp=false;
bool plazaSkin(Builder& spec,Block& site,double datum){
 constexpr int crossCount=UE_ARRAY_COUNT(SeoulDdp::wall);
 constexpr int bands=34;
 if(site.poly.Num()!=UE_ARRAY_COUNT(SeoulDdp::ring)||site.ends.Num()!=1)return false;
 for(int i=0;i<site.poly.Num();i++){
  const auto& v=SeoulDdp::ring[i];
  if((site.poly[i]-P(v.x,v.y)).Size()>.002)return false;
 }
 const FColor ink=spec.color;
 const double peak=datum+29.;
 site.top=peak;
 site.special=5; // Dedicated shell. Skip generic shopfront and facade fixtures.
 struct Rung{
  V p[bands+1];P outline;
 };
 auto section=[&](int j){
  Rung row{};
  const auto& s=SeoulDdp::wall[j];
  P wallEdge(s.x,s.y),capEdge(s.ex,s.ey);
  row.outline=wallEdge;
  const double bottom=terrain(wallEdge)-.52;
  // Monotone Z through the overhang, flattening to a planted terrace.
  for(int k=0;k<=bands;k++){
   const double t=double(k)/bands;
   const double lower=FMath::Clamp((.565-t)/.565,0.,1.);
   const double end=FMath::Clamp((t-.565)/.435,0.,1.);
   const double retreat=(.95+s.recess*.04)*lower*(1.28-.28*lower)+end*end*end;
   const double h=1.-FMath::Pow(1.-t,1.37);
   row.p[k]=pos(FMath::Lerp(wallEdge,capEdge,retreat),FMath::Lerp(bottom,datum+s.z,h));
  }
  return row;
 };
 Rung last=section(crossCount-1);
 for(int j=0;j<crossCount;j++){
  const Rung next=section(j);
  for(int k=0;k<bands;k++){
   V a=last.p[k],e=next.p[k],b2=next.p[k+1],c=last.p[k+1];
   const double open=SeoulDdp::wall[j].recess;
   // A narrower band of shadow glazing under the raised west return.
   const bool glazing=k<2+FMath::FloorToInt(open*4.);
   const int jitter=((j*2377+k*233+j*k*71)%151)%11;
   const uint32 silver=0xb7c0c5+0x010101*jitter;
   const V n=((e-a)^(c-a)).GetSafeNormal();
   // Recessed seams follow the local curvature. No external materials.
   spec.ink(glazing?0x242f35:0x566065);
   spec.face(MetalTint,a,e,b2,c);
   const V centre=.25*(a+e+b2+c);
   auto inset=[&](V v){return centre+(v-centre)*(glazing?.943:.981)+n*.013;};
   spec.ink(glazing?0x47616d:silver);
   spec.face(glazing?MetalTint:Acrylic,inset(a),inset(e),inset(b2),inset(c));
   if(k==1){
    spec.ink(0x526b70);
    shelterStrut(spec,a,e,.13,.12,V(0.,0.,1.));
   }
  }
  spec.ink(0xaebabe);
  shelterStrut(spec,last.p[bands],next.p[bands],.18,.13,V(0.,0.,1.));
  last=next;
 }
 auto vertex=[&](int i){
  const auto& p=SeoulDdp::roof[i];
  return V(p.x,p.y,datum+p.z);
 };
 for(const auto& tri:SeoulDdp::faces){
  const V a=vertex(tri.i),b2=vertex(tri.j),c=vertex(tri.k),centre=(a+b2+c)/3.;
  const double x=centre.X-2870.,y=centre.Y-778.;
  const bool terrace=(x<9.&&FMath::Abs(y-.81*x-5.)<4.3&&x> -46.);
  const int shade=int(6.+3.*sin(.18*x)+2.*cos(.39*y));
  spec.ink((terrace?0x57503c:0x485336)+0x010101*shade);
  spec.tri(Heritage,a,b2,c);
 }
 spec.color=ink;madeDdp=true;
 UE_LOG(LogTemp,Display,TEXT("DDP_SKIN vertices=%d sections=%d panel_quads=%d top=%.3f"),site.poly.Num(),crossCount,crossCount*bands,peak);
 return true;
}
