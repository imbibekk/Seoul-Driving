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
// Only the visitor menu represents an area. A precise stop, a directional
// platform, a named gate and an arbitrary pin always keep their own endpoint.
// Myeongdong can be reached along either carriageway of Toegye-ro. Its
// station has exits on both sides and municipal crossing 11326 lies to
// the east. An opposite approach does not imply a gap in the centre rail.
struct DistrictApproach {
 int pin,original,other;
 uint64_t firstWay,secondWay;
 double s,radius;
 int crossing;
};
inline constexpr DistrictApproach areas[]={
 {7866,290785,291658,347237859,781985786,8.15,29.,11326},
};
inline SeoulRoads::Fix otherSide(const SeoulPilot::Destination& plan,int pin){
 const auto& net=plan.net;const auto& rules=plan.rules;
 for(const auto& q:areas)if(pin==q.pin&&q.original==plan.end.id){
  if(q.other>=int(net.links.size())||!rules.accepts(net,q.other)||
     (rules.properties[q.other]&SeoulPilot::NoStart))return {};
  const auto& e=net.links[q.other];
  if(net.links[q.original].way!=q.firstWay||e.way!=q.secondWay||
     q.s<2.||q.s>e.len-2.||net.dir(q.original).dot(net.dir(q.other))>-.94)return {};
  const auto first=rules.position(net,q.original,plan.end.s);
  const auto other=rules.position(net,q.other,q.s);
  if((other-first).length()>q.radius)return {};
  return {q.other,q.s};
 }
 return {};
}
// Both trees use the same directed graph, bans, clearance and grade rules.
// Preserve the original side unless the other removes a substantial detour
// and improves the time estimate too. Never carry a partial result between
// two vehicle locations.
inline bool preferOther(const SeoulPilot::Destination& mainRoute,
                        const SeoulPilot::Destination& other,SeoulRoads::Fix from){
 if(!other.reachable(from.id))return false;
 auto alternative=other.route(from);
 if(alternative.empty())return false;
 auto original=mainRoute.route(from);
 if(original.empty())return true;
 if(other.seconds[from.id]+12.>=mainRoute.seconds[from.id])return false;
 auto length=[&](const std::vector<int>& path,double finish){
  double d=finish-from.s;
  for(size_t i=0;i+1<path.size();++i)d+=mainRoute.net.links[path[i]].len;
  return d;
 };
 return length(alternative,other.end.s)+210.<length(original,mainRoute.end.s);
}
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
