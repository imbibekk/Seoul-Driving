// In SeoulRoads. The legacy centre line joins both side streets and the
// tunnel at one node. Driving those chords cuts through the recessed path.
// Fit the surface lanes outside the 12.5 m cut, joining the first distinct
// shape point on each side of tile 1_9 meshes 130 and 135. These endpoints
// come from the road mesh. Widths between them and tapers are estimates.
namespace SeochoSplit {
constexpr int outbound=402382,inbound=402402,descent=402381;
constexpr uint64_t way=685261325ULL;
constexpr XY fork={1695.20,9521.29},portal={1844.85,9463.87};
inline XY join(int side){return side>0?XY{1755.18,9516.38}:XY{1741.82,9487.60};}
inline int arm(int id){return id==outbound?1:id==inbound?-1:0;}
inline XY axis(){return (portal-fork).unit();}
inline double smooth(double t){
 t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);
}
inline double extent(int side){return axis().dot(join(side)-fork);}
inline double offset(double along,int side){
 if(along<0.)return side*(8.31+6.74*smooth((along+40.)/40.));
 return side*15.05+(axis().det(join(side)-fork)-side*15.05)*smooth(along/extent(side));
}
inline XY centre(double along,int side){
 const auto u=axis();
 return fork+u*along+u.right()*offset(along,side);
}
inline double radius(double along,int side){
 return 1.86+(side>0?1.02:.29)*smooth((along-extent(side)+15.)/15.);
}
}
