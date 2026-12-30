// Noksapyeong-daero, Sogong-ro and the lower road at Itaewon.
// Keep all original junction IDs. The new arcs attach at six nodes only.
#pragma once
#include "MetroNamsanData.inl"
#include "MetroAccessData.inl"
#include "MetroNodeulNet.inl"
#include "MetroSlipsNet.inl"
#include "MetroMarketNet.inl"
#include "MetroSeoulBridgeNet.inl"
#include "MetroLocalRoads.inl"
#include "MetroLevelsNet.inl"
#include "MetroAlleys.inl"
namespace SeoulNamsan {
constexpr uint64_t south=37930783ULL,north=379943301ULL,ita=229955888ULL;
constexpr int revised[]={298135,298157,298158,298159,299207,299208,299209,299210,299211,299212,
 299213,299214,299215,396543,396544,396545,689117,689118,689119,689120,689121,689350,689351,
 689356,689357,689358,689359,689360,691832,691833};
inline bool lower(uint64_t way){
 return way==ita||way==516163752ULL||way==229955889ULL;
}
inline bool plaza(uint64_t way){
 switch(way){
  case 383097721:case 468186050:case 383097718:case 468186051:case 383097717:
  case 383097715:case 468186048:case 383097716:case 379943280:case 468186049:return true;
  default:return false;
 }
}
inline bool part(uint64_t way){
 return way==south||way==north||way==379943272ULL||way==379943273ULL||plaza(way)||lower(way);
}
// East landing of Noksapyeong station footbridge. Keep the original turn
// restrictions and street centreline. The approach is a school street on
// the hillside, with a 30 km/h marking and a single one-way lane.
inline bool raisedStreet(SeoulRoads::Network& net){
 auto verifyRun=[&](const auto& run){
  for(const auto& a:run){
   const auto& node=net.nodes[a.id];
   if(std::abs(node.p.x-a.x)>.013||std::abs(node.p.y-a.y)>.013||
       std::abs(node.z+a.lift-a.height)>.08)return false;
  }
  return true;
 };
 if(!verifyRun(street)||!verifyRun(spur))return false;
 int k=0;
 for(int id:hillLanes){
  auto& link=net.links[id];
  if(link.a!=street[k].id||link.b!=street[k+1].id||link.way!=184441588||
      link.lanes!=3||std::abs(link.width-9.6)>.01||!(link.flags&8))return false;
  link.lanes=1;link.width=3.84;link.speed=30./3.6;
  ++k;
 }
 for(const auto& a:street)net.nodes[a.id].z=a.height;
 for(const auto& a:spur)net.nodes[a.id].z=a.height;
 return true;
}
// Fit only the small raised terrace. The lower northbound lanes must
// stay level. Each shoulder rejoins the original 50 m terrain smoothly.
inline double bank(double x,double y){
 if(x<872.||x>975.||y<4167.||y>4423.)return 0.;
 auto shoulder=[&](const auto& path){
  double best=12.*12.,lift=0.,edge=0.;
  for(unsigned i=1;i<sizeof(path)/sizeof(path[0]);++i){
   const HillNode& a=path[i-1];const auto& b=path[i];
   const double u=b.x-a.x,v=b.y-a.y;
   const double t=std::clamp(((x-a.x)*u+(y-a.y)*v)/(u*u+v*v),0.,1.);
   const double dx=x-a.x-t*u,dy=y-a.y-t*v,dd=dx*dx+dy*dy;
   if(dd>=best)continue;
   best=dd;lift=a.lift+(b.lift-a.lift)*t;
   edge=(u*dy-v*dx>0.)?8.65:12.;
  }
  if(lift<.0001)return 0.;
  double f=std::clamp((std::sqrt(best)-3.38)/(edge-3.38),0.,1.);
  return lift*(1.-f*f*(3.-2.*f));
 };
 return std::max(shoulder(street),shoulder(spur));
}
inline bool fitIsu(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 // The deck crosses a stream directly below the Isu viaduct. Retain
 // its two through lanes up to the separate right-hand ramp merge.
 using namespace SeoulPilot;
 for(int i=0;i<23;++i){
  const int id=deckIds[i];auto& road=net.links[id];
  const auto& start=net.nodes[road.a];
  if(road.a!=deckNodes[i]||road.b!=deckNodes[i+1]||!(road.flags&2)||!net.activeLink(id)||
     road.way!=(i<4?1028466478ULL:1028466479ULL)||std::abs(start.z-deckZ[i])>3.)return false;
  if(id==304290){
   if(rules.properties[id]!=(Major|NoStart|Clearance))return false;
  }else if(!rules.accepts(net,id))return false;
  auto key=net.deckKey(0,8,i<4?160:161,i<4?i+3:i-3);
  if(net.modelDecks.emplace(key,id).first->second!=id)return false;
  if(i>=4&&i<7){
   if(road.lanes!=3||std::abs(road.width-9.6)>.01)return false;
   road.width=6.4;road.lanes=2;
  }
 }
 for(int i=0;i<=23;++i)net.nodes[deckNodes[i]].z=deckZ[i];
 rules.properties[304290]=Major|NoStart;
 return rules.turn(net,304289,304290)&&rules.turn(net,304290,304291)&&
        rules.turn(net,304291,304284)&&rules.turn(net,304283,304284);
}
// Correct the matching wheel offsets as well as the street surface. Access
// flags, turn masks and the rule for starting on a service road stay intact.
inline bool fitAccess(SeoulRoads::Network& net){
 int last=-1;
 for(const auto& q:SeoulAccess::arcs){
  if(q.id<=last||q.id>=int(net.links.size()))return false;
  last=q.id;
  auto& link=net.links[q.id];
  if(link.way!=q.way||link.lanes!=q.prior||std::abs(link.width-q.orig)>.015||(link.flags&2))return false;
  link.lanes=q.lanes;link.width=q.width;
  if(q.cap)link.speed=std::min<double>(link.speed,q.cap/3.6);
 }
 return true;
}
inline bool connect(SeoulRoads::Network& net,SeoulPilot::Rules& rules,RoadLevels::Map& levels,bool shapeApproach=true,bool contours=true,bool alleys=true,bool fitTurns=true){
 using namespace SeoulPilot;
 if(net.links.size()!=first||net.nodes.size()!=base||rules.properties.size()!=first||
    (!rules.trafficMasks.empty()&&rules.trafficMasks.size()!=first))return false;
 for(int i:revised){
  const auto& a=net.links[i];
  if(!net.activeLink(i)||!part(a.way)||a.flags&(2|32|64|128))return false;
  if(i==689117||i==689119){
   if(rules.properties[i]!=(Major|Clearance)||a.way!=(i==689117?379943280ULL:383097716ULL))return false;
  }else if(!rules.accepts(net,i))return false;
 }
 for(int i:{290913,395199,689118,689361,396546,396333})if(!rules.accepts(net,i))return false;
 if(!fitIsu(net,rules)||!raisedStreet(net)||!fitAccess(net))return false;
 if(!levels.augment(roadData,sizeof(roadData),true))return false;
 if(!net.loadPassages(grades,sizeof(grades),linkData,sizeof(linkData),true))return false;
 if(net.nodes.size()!=base+points||net.links.size()!=first+count)return false;
 if(shapeApproach){
  // The uphill spur and the open cut share the same paved mouth.
  // Start the retaining wall only after the first 9 m of the fork.
  if(net.links.size()<=691780||net.links[691780].way!=1578134980ULL||
     net.links[691780].a!=348562)return false;
  int aprons=0;
  for(auto& r:levels.strips)if(r.way==769116601ULL){
   if(r.kind!=RoadLevels::Open||r.samples.size()!=64||
      (r.samples.front().p-net.nodes[348562].p).length()>.02||
      std::abs(r.samples[3].s-9.03)>.02||r.onGradeStart!=0)return false;
   r.onGradeStart=3;
   ++aprons;
  }
  if(aprons!=1)return false;
 }
 for(int i:{689117,689119}){
  // The former obstruction here was the entire rectangular canopy.
  // Keep its columns, islands and booths solid between the live lanes.
  rules.properties[i]=Major|NoStart;
  net.links[i].speed=30./3.6;
 }
 rules.properties.resize(first+count,Major|NoStart);
 if(!rules.trafficMasks.empty())rules.trafficMasks.resize(first+count,0);
 int ties=0;
 for(int i=first;i<first+count;i++){
  const auto& a=net.links[i];
  const bool twoWay=a.way==ita;
  const bool bore=twoWay||a.way==north||a.way==south;
  if(!part(a.way)||!rules.accepts(net,i)||a.flags!=(84+(twoWay?0:8)+(bore?32:0))||
     a.lanes!=(twoWay?4:2))return false;
  if(a.a<base){
   int prev=a.a==144829?290913:a.a==196758?395199:a.a==148952?299214:a.a==148466?298158:-1;
   if(prev<0||!rules.turn(net,prev,i)||net.dir(prev).dot(net.dir(i))<.96)return false;
   ++ties;
  }
  if(a.b<base){
   int next=a.b==346248?689356:a.b==346242?689350:a.b==148466?298157:a.b==148952?299215:-1;
   if(next<0||!rules.turn(net,i,next)||net.dir(i).dot(net.dir(next))<.96)return false;
   ++ties;
  }
 }
 if(net.links[298134].way!=229955892||net.links[298163].way!=516163753||
    net.links[299242].way!=516166430||net.links[298095].b!=net.links[298134].a||
    net.links[299242].b!=net.links[298133].a||
    (net.nodes[net.links[298134].a].p-SeoulRoads::ItaewonSplit::spine[0]).length()>.02)return false;
 net.separateItaewon=true;
 return ties==8&&SeoulNodeul::connect(net,rules)&&SeoulSlips::apply(net,rules)&&SeoulMarket::fit(net,rules)&&(!shapeApproach||(SeoulGyo::apply(net)&&SeoulGyo::join(net,rules)&&SeoulLocalRoads::apply(net,rules)&&(!alleys||SeoulAlleys::apply(net,rules,fitTurns))&&(!contours||SeoulLevels::apply(net))));
}
}
