// Noksapyeong-daero, north end of the Itaewon underpass. The four mapped
// surface segments share a node with the cut. Their untagged link widths
// are inferred. Fit the usable pavement between the mapped footway and
// the existing retaining wall, opening a second lane only as space permits.
// Tile 0_4, way 516163752. Source and visual checks in Junctions/Namsan.json.
namespace ItaewonSplit {
constexpr XY spine[]={{865.733,4176.738},{874.309,4280.132},{878.615,4317.580},
 {882.285,4337.027},{889.996,4354.883},{896.243,4367.829}};
constexpr double inner=7.73,minRadius=1.62;
constexpr int side(int id){
 if(id==298134||id==298163)return 1;
 if(id==298092||(id>=299239&&id<=299242))return -1;
 return 0;
}
constexpr int surface(int mesh,int leg){
 if(mesh==16||((mesh==20||mesh==123)&&leg==1))return 1;
 return mesh==126?-1:0;
}
struct Ribbon{XY p,outer;double half;};
inline Ribbon section(XY point,int sign){
 double best=1.e12;XY on=spine[0],out=(spine[1]-spine[0]).unit().right()*double(sign);
 for(int j=1;j<=5;j++){
  XY axis=spine[j]-spine[j-1];
  double s=(point-spine[j-1]).dot(axis)/axis.size2();
  XY q=spine[j-1]+axis*std::clamp(s,0.,1.);
  double score=(point-q).size2();
  if(score>=best)continue;
  best=score;on=q;out=axis.unit().right()*double(sign);
 }
 const double d=(point-on).dot(out);
 const double half=std::clamp(d-inner,minRadius,3.20);
 // Retain the original station along the road. Do not move the cut,
 // extrapolate the footpath, or alter the elevation of the underpass.
 return {point+out*std::max(0.,inner+half-d),out,half};
}
inline XY guide(XY raw,int sign,double offset){
 const auto lane=section(raw,sign);
 const double gain=std::clamp((lane.half-2.4)/.8,0.,1.);
 return lane.p+lane.outer*(offset*gain);
}
// Feed the two outside lanes before the split. The middle lanes continue
// on the lower street. The same transition is used for AI and traffic.
inline XY approach(XY raw,int sign){
 XY axis=(spine[1]-spine[0]).unit(),n=axis.right();
 double x=(raw-spine[0]).dot(axis);
 double t=std::clamp((x+60.)/50.,0.,1.);
 return raw+n*((sign*(inner+minRadius)-(raw-spine[0]).dot(n))*t*t*(3.-2.*t));
}
}
