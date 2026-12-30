// Seoulgyo, west abutment of Gyeongin-ro over Olympic-daero.
// Roadview verifies the ordering, arch openings and paved landing. These
// are model elevations tied to the two OSM carriageways and local DEM.
// They do not represent a surveyed headroom or a vehicle height limit.
#pragma once
namespace SeoulGyo {
inline bool region(double x,double y,double margin=0.){
 return x>=-5587.-margin&&x<=-5450.+margin&&y>=5870.-margin&&y<=6080.+margin;
}
inline double westBank(double x,double y){
 if(!region(x,y))return 0.;
 x+=5468.34;y-=5989.25;
 // Follow the westbound carriageway and the slip road together. Keep
 // the bank behind the outside shoulder of the lower expressway.
 double west=-.871578*x+.490257*y;
 double along=-.84*x+.542586*y;
 double side=-.542586*x-.84*y;
 auto ease=[](double q,double a,double b){
  double v=std::clamp((q-a)/(b-a),0.,1.);
  return v*v*(3.-2.*v);
 };
 // The opposing approach rises through a separate joint, 54 m
 // southeast of the main ramp. Match its existing 9.3% upper bound.
 double r2=(x+22.98)*(x+22.98)+(y-49.14)*(y-49.14);
 double eastFoot=r2<26.*26.?.70*(1.-ease(std::sqrt(r2),7.,26.)):0.;
 // The cut falls behind the retaining wall. Open out to the west
 // where the lower on-ramp still has its own running lane.
 west-=2.*ease(side,56.,90.);
 if(west<=-2.27||side<=-23.)return eastFoot;
 double down=std::sqrt(along*along+(side>0.?side*side:0.));
 return eastFoot+6.24*ease(west,-2.27,-1.85)*ease(side,-23.,-10.)*(1.-ease(down,3.,116.));
}
inline double lift(double x,double y){
 // Keep the entry fork and both of its exits on the same bank.
 const double dx=x+5457.62,dy=y-6046.78;
 const double r2=dx*dx+dy*dy;
 const double west=westBank(x,y);
 if(r2>=24.3*24.3)return west;
 const double u=std::clamp((std::sqrt(r2)-.1)/24.2,0.,1.);
 return west+1.44*(1.-u*u*(3.-2.*u));
}
// The original 2.24 m strip was a visible, disconnected remnant. Its
// south approach and the one-way bridge are present in the tile meshes.
// Preserve the original vertices, including the two kilometre tile cuts.
// The grade is fitted to the ground fork and the eastbound deck. It is an
// estimate. The protected OSM junctions stay at their source coordinates.
struct LevelPoint{double x,y,z;};
constexpr LevelPoint entry[]={
 {-5457.62,6046.78,-29.365},{-5461.27,6037.08,-28.536},
 {-5461.60,6033.48,-28.222},{-5462.06,6028.27,-27.757},
 {-5459.86,6022.37,-27.31},{-5454.22,6014.10,-26.65},
 {-5448.69,6007.05,-25.910},{-5443.17,6000.00,-25.744},
 {-5441.05,5997.30,-25.710}
};
constexpr int entering=225156,exiting=223733,entryStart=110473,entryEnd=109698;
inline int branch(int tx,int ty,int mesh,int span){
 if(tx!=-6)return -1;
 if(ty==6&&mesh==300&&span>0&&span<=5)return span-1;
 if(ty==6&&mesh==108&&span>0&&span<=2)return span+4;
 if(ty==5&&mesh==104&&span==1)return 7;
 return -1;
}
inline bool join(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 const auto n=int(net.nodes.size()),m=int(net.links.size());
 if(n<=entryStart||m<=entering||int(rules.properties.size())!=m||
    (!rules.trafficMasks.empty()&&int(rules.trafficMasks.size())!=m)||
    net.links[entering].way!=467051816ULL||net.links[entering].b!=entryStart||
    net.links[exiting].way!=453143057ULL||net.links[exiting].a!=entryEnd)return false;
 for(int t:{0,8}){
  const auto& node=net.nodes[t?entryEnd:entryStart];
  if(std::abs(node.p.x-entry[t].x)>.013||std::abs(node.p.y-entry[t].y)>.013||
     std::abs(node.z-entry[t].z)>.02)return false;
 }
 // Use the same checked integral/float record format as the other
 // city approaches. No changes to indices on previously mapped streets.
 uint8_t data[20+7*12+8*32]{};
 size_t cursor=0;
 auto write=[&](auto x){std::memcpy(data+cursor,&x,sizeof x);cursor+=sizeof x;};
 for(int value:{0x3158504c,n,m,7,8})write(int32_t(value));
 for(int j=1;j<=7;++j){
  write(float(entry[j].x));write(float(entry[j].y));write(float(entry[j].z));
 }
 for(int i=0;i<8;++i){
  write(int32_t(i?n+i-1:entryStart));write(int32_t(i==7?entryEnd:n+i));
  write(3.2f);write(30.f/3.6f);write(int32_t(26));write(int32_t(1));
  write(uint64_t(i<5?1412419153ULL:467051817ULL));
 }
 if(cursor!=sizeof data||!net.loadFeeders(data,sizeof data))return false;
 rules.properties.resize(m+8,SeoulPilot::NoStart);
 if(!rules.trafficMasks.empty())rules.trafficMasks.resize(m+8,0);
 if(!rules.motorApproach.empty())rules.motorApproach.resize(m+8,0);
 for(int i=0;i<8;++i){
  const auto& l=net.links[m+i];
  if(!rules.accepts(net,m+i)||!rules.turn(net,i?m+i-1:entering,m+i)||
     std::abs(net.nodes[l.a].z-net.nodes[l.b].z)>.093*l.len)return false;
  int tile=i==7?5:6,mesh=i<5?300:(i==7?104:108),span=i<5?i+1:(i==7?1:i-4);
  if(branch(-6,tile,mesh,span)!=i||
     !net.modelDecks.emplace(net.deckKey(-6,tile,mesh,span),m+i).second)return false;
 }
 return rules.turn(net,m+7,exiting);
}
constexpr uint64_t feeder=931082549ULL;
inline bool merge(uint64_t way,double x,double y){
 return way==feeder&&x>=-5508.23&&y>=5909.40;
}
// Do not smooth the abutment a second time where its top and terrain
// meet. The bridge remains level over the right-hand shoulder.
inline bool landing(double x,double y,double x2,double y2){
 if(std::abs(x-entry[0].x)<.012&&std::abs(y-entry[0].y)<.012&&
    std::abs(x2-entry[1].x)<.012&&std::abs(y2-entry[1].y)<.012)return true;
 if(std::abs(x+5491.32)<.01&&std::abs(y-6038.39)<.01&&
    std::abs(x2+5457.9)<.01&&std::abs(y2-6007.62)<.01)return true;
 return std::abs(x+5460.641)<.01&&std::abs(y-5983.189)<.01&&
        std::abs(x2+5468.340)<.01&&std::abs(y2-5989.250)<.01;
}
constexpr int paved[]={
 109566,109567,109768,109769,109770,109771,109772,109773,109774,109775,109776,
 109857,109858,109859,109911,110087,110088,110474,110475,110476,
 345414,345415,345416,345417,345418,350807,350808,350809,350810,350811,350812,350813,
 110093,110094,351472,345425,110487,110488,110489,110490,110473,110486
};
inline bool apply(SeoulRoads::Network& net){
 if(net.nodes.size()<=351472||net.links.size()<=695095||
    net.links[224035].way!=525856592ULL||net.links[694246].way!=204683966ULL||
    net.links[223433].way!=204683958ULL||net.links[694246].a!=109566||
    net.links[223433].a!=109566||std::abs(net.nodes[109566].z+32.45)>.01)return false;
 const auto& a=net.nodes[109747].p;const auto& b=net.nodes[109566].p;
 if(!landing(a.x,a.y,b.x,b.y))return false;
 const double cap[]={-26.45,-26.24,-26.07,-26.01,-26.04,-26.13,-26.21};
 for(int j=0;j<7;++j){
  int k=223777+j;
  const auto& e=net.links[k];
  if(e.way!=453143060ULL||!(e.flags&2)||e.a!=109741+j||e.b!=(j==6?109566:109742+j)||
     std::abs(e.width-12.8)>.01||std::abs(e.len-9.8)>.02)return false;
  auto key=SeoulRoads::Network::deckKey(-6,5,70,18+j);
  if(net.modelDecks.emplace(key,k).first->second!=k)return false;
  if(j<6)net.nodes[e.b].z=cap[j];
 }
 // The adjoining eastbound deck used separate tile-end fits,
 // leaving two steep reversals between the carriageways.
 if(net.links[224338].a!=110094||net.links[224338].b!=110095||
    net.links[224339].b!=110363||net.links[224962].b!=109697||
    net.links[224338].way!=204683960ULL||net.links[224339].way!=453143057ULL)return false;
 net.nodes[110095].z=-26.50;
 net.nodes[110363].z=-25.94;
 const double east[]={-25.71,-25.63,-25.53,-25.42,-25.31};
 for(int j=0;j<5;++j){
  int k=223732+j;
  const auto& e=net.links[k];
  if(e.way!=453143057ULL||!(e.flags&2)||e.a!=109697+j||e.b!=109698+j)return false;
  auto key=SeoulRoads::Network::deckKey(-6,5,68,j+1);
  if(net.modelDecks.emplace(key,k).first->second!=k)return false;
  net.nodes[e.b].z=east[j];
 }
 for(int id:paved){
  auto& q=net.nodes[id];
  double dz=lift(q.p.x,q.p.y);
  if(dz<=0.)return false;
  q.z+=dz;
 }
 return std::abs(net.nodes[109566].z-cap[6])<.01;
}
}
