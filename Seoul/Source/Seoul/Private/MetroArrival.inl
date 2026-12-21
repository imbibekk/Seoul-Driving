// A departure lane may point out of a local access street from which a
// U-turn is prohibited. Preserve that departure. For the opposite journey
// stop on a separately verified inbound lane. Never relax a clearance mask.
#pragma once
namespace SeoulArrival {
struct Landing {
 int pin,departure,arrival;
 uint64_t way;
 double station,limit;
};
inline constexpr Landing alternatives[]={
 {1731,509289,509290,417750336,70.29750417,3.25},  // Teheran-ro 7-gil
 {1732,32745,32744,343375054,7.00000022,3.25},     // Yangcheon-ro 49-gil
 {1733,242046,241269,410974075,19.20747872,2.95},  // Doksan-ro 78da-gil
 {1742,401426,401425,412953587,11.85542885,1.59},  // Sapyeong-daero
 {1744,564523,564272,379757568,3.58,46.},          // stop by the alley mouth
 {1748,225766,225765,911229492,11.21784107,1.59},
 {1749,293808,293807,244398390,4.,16.3},           // before parking barrier
};
inline SeoulRoads::Fix inbound(const SeoulPilot::Destination& router,const SeoulPilot::Catalog& cat,int pin){
 using namespace SeoulRoads;
 if(pin<0||pin>=int(cat.points.size()))return {};
 const auto& net=router.net;
 const auto& rules=router.rules;
 // F7, the agent and reverse visitor navigation share this public approach.
 if(pin==0)return router.snap({-27.,-128.5},30.,{},-5000.,true);
 auto result=cat.points[pin].road;
 for(const auto& l:alternatives)if(l.pin==pin){
  if(result.id!=l.departure||int(net.links.size())<=l.arrival)return {};
  const auto& edge=net.links[l.arrival];
  if(!rules.accepts(net,l.arrival)||(rules.properties[l.arrival]&SeoulPilot::NoStart)||
     edge.way!=l.way||l.station<1.98||edge.len-l.station<1.98)return {};
  auto expected=rules.position(net,result.id,result.s);
  auto stop=rules.position(net,l.arrival,l.station);
  if((stop-expected).length()>l.limit)return {};
  return {l.arrival,l.station};
 }
 return result;
}
}
