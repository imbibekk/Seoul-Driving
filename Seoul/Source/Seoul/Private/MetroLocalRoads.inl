// Jong-ro at Donhwamun-ro. See Grounding/Jongno.csv. OSM counts
// four lanes on these ways. Account for the protected median platform
// and the red cycle track before assigning general traffic to them.
#pragma once
namespace SeoulLocalRoads {
#include "MetroLaneFits.inl"
inline uint64_t road(int tx,int ty,int mesh,int count){
 if(ty==0){
  if(tx==0&&mesh==196&&count==5)return 517641017;
  if(tx==1){
   if(mesh==242&&count==12)return 517641011;
   if(mesh==243&&count==10)return 517641017;
   if(mesh==62&&count==8)return 220027347;
   if(mesh==544&&count==7)return 1533106754;
  }
 }
 return 0;
}
inline int countLanes(uint64_t way,double x){
 if((way==517641017||way==517641011)&&x>1194.07&&x<1479.42)return 4;
 return 3;
}
inline double span(int n){return n==4?12.:9.6;}
inline bool apply(SeoulRoads::Network& net,SeoulPilot::Rules& rules){
 // The turn off Gwancheon-ro meets the narrow two-way street at
 // an acute angle. Tuck the exit back into the right-hand lane.
 if(net.links.size()<=197279||net.links[197279].way!=489813613||
    net.links[196101].way!=168226828||net.links[197279].b!=net.links[196101].a||
    !rules.cornerFit.emplace(SeoulPilot::pairId(197279,196101),std::make_pair(-.1,.82)).second)return false;
 // At the Huam fork the normal turn arc cuts through the gap between
 // two uphill pavements. Hold the right lane closer to the centre line.
 if(net.links.size()<=294486||net.links[294486].way!=464651656||
    net.links[294228].way!=1495080554||net.links[294486].b!=net.links[294228].a||
    !rules.cornerFit.emplace(SeoulPilot::pairId(294486,294228),std::make_pair(-.5,-.55)).second)return false;
 // Stay on the pavement through the uphill two-street bend.
 if(net.links.size()<=643935||net.links[643935].way!=996172297||
    net.links[643701].way!=996172266||net.links[643935].b!=net.links[643701].a||
    !rules.cornerFit.emplace(SeoulPilot::pairId(643935,643701),std::make_pair(-.61,-.60)).second)return false;
 // Yeonhui. Clear the fillet of the narrow descending street before
 // steering parallel to the parked cars.
 if(net.links[179414].way!=375116134||net.links[179417].way!=463770953||
    net.links[179414].b!=net.links[179417].a||
    !rules.cornerFit.emplace(SeoulPilot::pairId(179414,179417),std::make_pair(-.21,-.54)).second)return false;
 int changes=0,upperStreet=0;
 for(auto& q:net.links){
  // Jeonnong school street runs above and to the side of the cut.
  // One lane each way, with centre posts and an independent footpath.
  if(q.way==927484774ULL){
   if(q.lanes!=4||std::abs(q.width-12.8)>.01||q.flags!=16)return false;
   q.lanes=2;q.width=6.4;++upperStreet;
  }
  if(!SeoulRoads::Network::jongro(q.way))continue;
  // ARS 01015 already has a measured taper and a separate bus bay.
  if(q.way==1533106754&&q.a==193572&&q.b==193573)continue;
  if(q.flags!=28||q.lanes!=2||std::abs(q.width-6.4)>.01)return false;
  q.lanes=countLanes(q.way,(net.nodes[q.a].p.x+net.nodes[q.b].p.x)*.5);
  q.width=span(q.lanes);changes++;
 }
 // The old six-metre half-width left a two-metre steering correction
 // against the cut. That would cross the new line of centre posts.
 for(int id:{586123,586125}){
  auto band=rules.bands.find(id);
  if(net.links[id].way!=927484774ULL||band==rules.bands.end()||band->second.size()!=1||
     std::abs(band->second[0].delta-(id==586123?-2.5:-2.))>.01)return false;
  rules.bands.erase(band);
 }
 // The 112 degree turn into the two-lane school street in Dobong.
 // The earlier single offset sent a car into the opposing queue.
 const auto sharp=SeoulPilot::pairId(517897,517590);
 auto old=rules.cornerShift.find(sharp);
 if(net.links[517897].way!=810292136ULL||net.links[517590].way!=412502817ULL||
    net.links[517897].b!=net.links[517590].a||old==rules.cornerShift.end()||
    std::abs(old->second+1.94)>.01||rules.cornerLead.count(sharp)||
    !rules.cornerFit.emplace(sharp,std::make_pair(.20,.30)).second)return false;
 rules.cornerShift.erase(old);
 for(const auto& f:laneFits){
  if(f.id<0||f.id>=int(net.links.size()))return false;
  const auto& lane=net.links[f.id];
  if(lane.way!=f.way||f.lo<0.||f.hi<f.lo||f.hi>lane.len+.015||f.blend<0.||
     std::abs(f.delta)>lane.width*.5)return false;
  if(f.delta==0.)rules.bands.erase(f.id);
  else rules.bands[f.id]={{f.lo,f.hi,f.delta,f.blend}};
 }
 // The signed 30 km/h school zone on Bugahyeon-ro 1ga-gil.
 for(auto& lane:net.links)if(lane.way==463988047ULL)
  lane.speed=std::min<double>(lane.speed,30./3.6);
 return changes==36&&upperStreet==4;
}
}
