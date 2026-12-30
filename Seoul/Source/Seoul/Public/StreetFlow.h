#pragma once
#include "PilotMap.h"

// Vehicle decisions shared by play and the traffic exercises. All distances are
// in metres. A passing or crossing vehicle must clear the actual footprint.
namespace SeoulFlow {
using SeoulRoads::XY;
using SeoulRoads::Network;
// On a staggered four-way crossing Seoul's street graph can have two
// opposite side-road nodes less than one car length apart. When only one
// node forms its own unmonitored group, synchronise its *fallback clock*
// with the same straight approach. Keep both bars, groups and phases.
// Never change a group's incoming observations or reassign a crossing ID.
struct SignalClocks{
 std::vector<int> source;
 template<class Measured> void build(const Network& graph,Measured measured){
  const size_t groups=graph.lights.size();
  source.assign(groups,-1);std::vector<int> members(groups);
  for(const auto& n:graph.nodes)if(n.signal>=0)++members[n.signal];
  for(const auto& link:graph.links){
   if(link.len>4.8||!link.way||(link.flags&(Network::gradedFlag|Network::coveredFlag)))continue;
   auto a=graph.nodes[link.a],b=graph.nodes[link.b];
   int k=a.signal,t=b.signal;
   if(k<0||t<0||k==t||members[k]!=1||members[t]<2||measured(k)||
      std::abs(a.z-b.z)>.52||std::abs(graph.lights[k].axis.dot(graph.lights[t].axis))<.978)continue;
   auto u=(b.p-a.p).unit();
   if(graph.phase(k,u)!=graph.phase(t,u))continue;
   // Both arms must continue along the same road. A close pair of poles
   // on a turn, a ramp or a separate carriageway is not sufficient.
   bool before=false,after=false,reverse=false;
   graph.outgoing(link.a,[&](int j){
    if(graph.links[j].way==link.way&&graph.dir(j).dot(u)<-.96)before=true;
   });
   graph.outgoing(link.b,[&](int j){
    if(graph.links[j].way!=link.way)return;
    if(graph.dir(j).dot(u)>.96)after=true;
    if(graph.links[j].b==link.a)reverse=true;
   });
   if(before&&after&&reverse&&a.n>=3&&b.n>=3){
    int& old=source[k];old=(old==-1||old==t)?t:-2;
   }
  }
 }
 int forGroup(int group)const{
  return group>=0&&size_t(group)<source.size()&&source[group]>=0?source[group]:group;
 }
};
// When a registered crossing and its painted line or surveyed lane end are on the
// same approach, share the simulated vehicle clock. Independent walk
// requests at Banghwa kept closing the street on every green. This
// only schedules a new request. The crossing still needs an empty
// road, and a walker already crossing always keeps the right of way.
struct WalkClock {
 int group=-1,phase=-1;
 // The historical bank was clipped at the old one-lane-per-side
 // import. Keep the same district pin and axis, moving both landings to
 // the outer curbs of the corrected road before checking obstructions.
 static void fitBanks(const Network& net,int record,double& half,double& depth){
  if(record==22876&&net.links.size()>370549&&net.links[370549].way==901451823&&
     net.links[370549].lanes==4&&std::abs(net.links[370549].width-13.8)<.01&&
     std::abs(half-3.2)<.002&&std::abs(depth-4.06)<.002){
   half=net.links[370549].width*.5;depth=half+1.28;
  }
 }
 static WalkClock match(const Network& net,XY centre,XY normal,double half=0.,double width=0.,int siteRecord=-1,uint64_t fittedWay=0){
  WalkClock found,extended;
  bool ambiguous=false,extendedConflict=false;
  net.around(centre,39.,[&](int k){
   auto bar=net.stopBars.find(k);
   if(bar==net.stopBars.end()||!net.activeLink(k))return;
   auto& edge=net.links[k];
   if(edge.flags&(2|Network::gradedFlag|Network::coveredFlag))return;
   auto& end=net.nodes[edge.b];
   // At Moraenae-ro (서울 06-0000000825), the surveyed lane ends
   // one short link before the signal. Project on that same approach.
   // A different branch, deck or phase cannot grant this match.
   int prior=bar->second.upstream;
   int lane=k;
   double remainder=0.;
   if(fittedWay){
    // Surveyed school and district walks use a measured width. A move
    // along the road can also put the stripe on the previous fragment.
    // Validate the exact arm again at its *rendered* position instead
    // of requiring the nominal 3.12 m width of an uncorrected pin.
    const auto& line=bar->second;
    if(siteRecord<0||edge.way!=fittedWay||end.signal<0||line.mark==-1||
       Network::crossingEstimate(line.mark)||prior<0||prior>=int(net.links.size())||
       (edge.flags&Network::busOnlyFlag)||std::abs(edge.width-2.*half)>.25||
       width<2.4||width>8.25||!net.activeLink(prior))return;
    const auto& approach=net.links[prior];
    const auto axis=net.dir(k),u=net.dir(prior);
    const int phase=net.phase(end.signal,axis);
    if(prior!=k&&(approach.b!=edge.a||net.nodes[edge.a].signal>=0||
       approach.way!=fittedWay||approach.lanes!=edge.lanes||std::abs(approach.width-edge.width)>.18||
       (approach.flags&(2|Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag))||
       u.dot(axis)<.995||net.phase(end.signal,u)!=phase))return;
    const double prefix=prior==k?0.:edge.len;
    // At a split it is the stop line that sits on the lead link.
    // The crossing can be on either side of the split. Project on the
    // containing segment and compare stations along the connected road.
    const bool onLead=prior!=k&&axis.dot(end.p-centre)>edge.len;
    const auto direction=onLead?u:axis;
    const auto offset=(onLead?net.nodes[approach.b].p:end.p)-centre;
    const double dot=direction.dot(normal);
    if(std::abs(dot)<.995||std::abs(direction.det(offset))>.14)return;
    const double along=normal.dot(offset)/dot;
    const double station=(onLead?prefix:0.)+along;
    const double room=line.setback-station-width*.5/std::abs(dot);
    // Allow a painted line to straddle its endpoint by half a stripe.
    const double tolerance=line.mark>=0?.12:.05;
    if(along<-.02||along>(onLead?approach.len:edge.len)+.02||station<1.||station>35.||
       line.setback<prefix||line.setback>prefix+approach.len+tolerance||room<1.12||room>10.5)return;
    if(found.group>=0&&(found.group!=end.signal||found.phase!=phase))ambiguous=true;
    found={end.signal,phase};
    return;
   }
   // A district centre can fall one segment before the controlled
   // node. Match request timing only, never infer wider paint. Require
   // an exact pin, a measured A058 line on that same link and clear
   // room at the vehicle waiting point. In particular, the paint and
   // pin at 06-0000002844 are only 0.78 m apart on the map.
   const bool district=siteRecord>=0&&siteRecord<Network::crossingRecordCount&&
      std::abs(width-3.12)<.001&&std::abs(2.*half-edge.width)<.02&&
      !(edge.flags&(8|Network::busOnlyFlag));
   if(district&&bar->second.mark>=0&&prior>=0&&prior!=k&&prior<int(net.links.size())&&
      end.signal>=0&&edge.way&&net.activeLink(prior)&&net.nodes[edge.a].signal<0){
    const auto& lead=net.links[prior];
    auto u=net.dir(prior),axis=net.dir(k),offset=net.nodes[lead.b].p-centre;
    const double dot=u.dot(normal);
    if(lead.b==edge.a&&lead.way==edge.way&&lead.lanes==edge.lanes&&std::abs(lead.width-edge.width)<.02&&
       !(lead.flags&(2|8|Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag))&&
       u.dot(axis)>.998&&std::abs(dot)>.999&&std::abs(u.det(offset))<.1&&
       net.phase(end.signal,u)==net.phase(end.signal,axis)){
     double here=normal.dot(offset)/dot;
     double space=bar->second.setback-edge.len-here;
     if(here>1.&&here+space<lead.len&&here+edge.len<=32.&&space>=.6&&space<=10.5&&
        space+SeoulRoads::MotorStop>=5.48){
      const int phase=net.phase(end.signal,axis);
      if(extended.group>=0&&(extended.group!=end.signal||extended.phase!=phase))extendedConflict=true;
      extended={end.signal,phase};
     }
    }
   }
   // A registered crossing can straddle the node of a divided road.
   // A single straight projection to its midpoint misses the stop
   // bar on either side. Require an A058 line on this exact approach,
   // the entire carriageway inside the stripe, and room between the
   // measured bar and the first edge of the paint.
   if(siteRecord<0&&prior==k&&bar->second.mark>=0&&end.signal>=0&&
      (edge.flags&8)&&!(edge.flags&Network::busOnlyFlag)&&edge.lanes>=2&&
      half>=7.5&&width>=4.5&&width<=12.&&bar->second.setback<=edge.len+.05){
    XY axis=net.dir(k),to=end.p-centre;
    const double dot=axis.dot(normal);
    if(std::abs(dot)>=.993&&std::abs(axis.det(to))+edge.width*.5<=half*std::abs(dot)+.05){
     const double here=normal.dot(to)/dot,radius=width*.5/std::abs(dot);
     const double room=bar->second.setback-here-radius;
     if(std::abs(here)<radius&&room>=1.15&&room<=8.5){
      int phase=net.phase(end.signal,axis);
      if(extended.group>=0&&(extended.group!=end.signal||extended.phase!=phase))extendedConflict=true;
      extended={end.signal,phase};
     }
    }
   }
   // A registered walk may span both halves of a divided boulevard.
   // Match each approaching carriageway separately. Require the whole
   // lane envelope and its measured stop line inside the same stripe.
   const bool splitBanks=siteRecord<0&&(edge.flags&8)&&edge.lanes>=2&&
      half>=9.&&width>=4.5&&2.*half>edge.width+5.&&2.*half<=edge.width*4.1&&
      std::abs(normal.dot(net.dir(k)))>=.991;
   // A058 stop lines can precede one or two short links on the
   // SAME carriageway (e.g. Olympic-ro at 06-0000010810). Use the
   // registered width and the measured hold. A nearby signal alone
   // does not establish the pedestrian phase.
   if(bar->second.mark>=0&&prior>=0&&(prior!=k||splitBanks)&&prior<int(net.links.size())&&
      siteRecord<0&&width>=3.5&&width<=12.&&end.signal>=0&&edge.way&&
      (splitBanks||net.dir(k).dot(end.p-centre)>=edge.len)&&
      2.*half>=edge.width-.35&&(2.*half<=edge.width+5.||splitBanks)){
    const auto& lead=net.links[prior];
    const XY axis=net.dir(k),to=net.nodes[edge.b].p-centre;
    auto sameRoad=[&](int id){
     const auto& approach=net.links[id];
     return net.activeLink(id)&&approach.way==edge.way&&approach.lanes==edge.lanes&&
      std::abs(approach.width-edge.width)<.18&&net.dir(id).dot(axis)>.991&&
      !(approach.flags&(2|Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag))&&
      net.phase(end.signal,net.dir(id))==net.phase(end.signal,axis);
    };
    const double dot=normal.dot(axis);
    if(!sameRoad(k)||!sameRoad(prior)||std::abs(dot)<.978||
       (prior!=k&&(net.nodes[lead.b].signal>=0||net.nodes[edge.a].signal>=0)))return;
    double chain=prior==k?0.:edge.len;
    if(prior!=k&&lead.b!=edge.a){
     int join=-1,count=0;
     net.outgoing(lead.b,[&](int next){
      if(net.links[next].b==edge.a&&sameRoad(next)){join=next;++count;}
     });
     if(count!=1)return;
     chain+=net.links[join].len;
    }
    const double setback=bar->second.setback;
    const double at=normal.dot(to)/dot;
    if(chain>setback+.05||setback>chain+lead.len+.05||at<=2.||at>32.||
       std::abs(axis.det(to)/dot)>(splitBanks?half-edge.width*.5/std::abs(dot)-.15:.5+half-edge.width*.5)||
       (splitBanks&&at<=width*.5+.5))return;
    const auto hold=net.nodes[lead.b].p-net.dir(prior)*(setback-chain);
    const double space=-std::copysign(1.,dot)*normal.dot(hold-centre)-width*.5;
    if(space<1.15||space>8.5||std::abs(normal.det(hold-centre))>half-1.)return;
    const int phase=net.phase(end.signal,axis);
    if(extended.group>=0&&(extended.group!=end.signal||extended.phase!=phase))extendedConflict=true;
    extended={end.signal,phase};return;
   }
   if(bar->second.mark<0){
    // Two independently indexed Godeok pins have a reviewed crossing
    // estimate derived from the identical district record. The record
    // number distinguishes the two directions in this signal group.
    if(((k==370549&&siteRecord==22876&&prior==k)||(k==370584&&siteRecord==22877&&prior==370586))&&
       end.signal==3590&&bar->second.mark==Network::firstCrossbar-siteRecord&&
       std::abs(half-6.9)<.01&&std::abs(width-3.12)<.01&&edge.lanes==4){
     auto u=net.dir(k),offset=end.p-centre;
     if(std::abs(u.dot(normal))<.995||std::abs(u.det(offset))>.12||
        std::abs(u.dot(offset)+4.56-bar->second.setback)>.08)return;
     int phase=net.phase(end.signal,u);
     if(found.group>=0&&(found.group!=end.signal||found.phase!=phase))ambiguous=true;
     found={end.signal,phase};return;
    }
    // Divided boulevards can have one long, registered walk spanning
    // both carriageways. Intersect its actual extent with the incoming
    // carriageway, then check that the T-Data lane end lies BEFORE its
    // near edge. A city pin with nominal width or a derived hold is
    // insufficient evidence. Keep paths with conflicting phases unbound.
    const auto& mark=bar->second;
    // For older crossing pins retain only a short direct projection
    // to a measured lane end on the same uninterrupted approach.
    // A corroborated location does not establish a surveyed width.
    if(siteRecord>=0&&mark.mark<=-2&&!Network::crossingEstimate(mark.mark)&&
       end.signal>=0&&prior==k&&!(edge.flags&(8|Network::busOnlyFlag))&&
       std::abs(2.*half-edge.width)<.35&&width>=3.1&&width<=3.2){
     auto u=net.dir(k),offset=end.p-centre;
     const double dot=u.dot(normal);
     if(std::abs(dot)<.99||std::abs(u.det(offset))>1.25)return;
     const double station=normal.dot(offset)/dot;
     const double space=mark.setback-station;
     if(station<3.2||station>32.||station>edge.len||mark.setback>edge.len+.05||
        space>10.5)return;
     // A short setback can still leave a full metre in front of
     // the near paint edge at an exactly aligned district pin.
     if(space<3.&&!(district&&std::abs(dot)>.999&&std::abs(u.det(offset))<.1&&
                    space>=width*.5+1.))return;
     int phase=net.phase(end.signal,u);
     if(found.group>=0&&(found.group!=end.signal||found.phase!=phase))ambiguous=true;
     found={end.signal,phase};
     return;
    }
    if(mark.mark<=-2&&!Network::crossingEstimate(mark.mark)&&end.signal>=0&&
       (edge.flags&8)&&!(edge.flags&Network::busOnlyFlag)&&edge.lanes>=2&&
       (half>=7.5||(half>=5.25&&k==prior&&edge.lanes==2&&edge.width>=5.5&&edge.width<=7.2&&width>=5.5))&&
       width>=4.5&&width<=12.&&prior>=0&&prior<int(net.links.size())){
     auto u=net.dir(k),offset=end.p-centre;
     const double dot=u.dot(normal);
     if(std::abs(dot)<.98)return;
     // A shorter registered crossing can still span the two eastbound
     // lanes on Munseong-ro. Require the full carriageway inside the
     // stripe, a surveyed stop on this exact edge and a close axis fit.
     if(half<7.5&&(std::abs(dot)<.996||
        std::abs(u.det(offset))+edge.width*.5>half*std::abs(dot)+.10))return;
     const auto& prev=net.links[prior];
     if(k!=prior&&(prev.b!=edge.a||prev.way!=edge.way||net.nodes[edge.a].signal>=0||
        !net.activeLink(prior)||(prev.flags&(2|Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag))||
        net.dir(prior).dot(u)<.988||std::abs(double(edge.width)-prev.width)>.2))return;
     const double station=normal.dot(offset)/dot;
     const double nearSide=station+width*.5/std::abs(dot);
     const double room=mark.setback-nearSide;
     if(station<width*.5+.5||station>32.||station>edge.len||
        std::abs(u.det(offset)/dot)>half-1.15||room<1.2||room>8.||
        mark.setback>edge.len+(k==prior?0.:prev.len)+.05)return;
     int phase=net.phase(end.signal,u);
     if(net.phase(end.signal,net.dir(prior))!=phase)return;
     if(found.group>=0&&(found.group!=end.signal||found.phase!=phase))ambiguous=true;
     found={end.signal,phase};
     return;
    }
    // Only this individually verified T-Data lane end may extend
    // to the previous segment. Never chain inferred crossing holds.
    if(k!=165618||bar->second.mark!=-2485||prior!=164317||prior>=int(net.links.size())||
       edge.way!=1495356698ULL||end.signal!=1171||
       (centre-XY{-4471.71,-209.05}).size2()>.05*.05)return;
    auto& segment=net.links[prior];
    if(segment.b!=edge.a||net.nodes[edge.a].signal>=0||!net.activeLink(prior)||
       (segment.flags&(2|Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag))||
       net.dir(prior).dot(net.dir(k))<.99||std::abs(edge.width-segment.width)>.15||
       bar->second.setback<=edge.len||bar->second.setback>edge.len+segment.len+.05)return;
    lane=prior;
    remainder=edge.len;
   }
   XY u=net.dir(lane),offset=net.nodes[net.links[lane].b].p-centre;
   double here=u.dot(offset),ahead=here+remainder;
   if(end.signal<0||std::abs(u.dot(normal))<.957||std::abs(u.det(offset))>2.55||
      here<1.||here>=net.links[lane].len||ahead>32.||bar->second.setback-ahead<1.2||
      bar->second.setback-ahead>12.)return;
   int phase=net.phase(end.signal,net.dir(k));
   if(net.phase(end.signal,u)!=phase)return;
   if(found.group>=0&&(found.group!=end.signal||found.phase!=phase))ambiguous=true;
   found={end.signal,phase};
  });
  // A measured direct approach outranks an extension on a parallel
  // or opposing arm. An ambiguous direct pairing stays unassigned.
  if(ambiguous)return {};
  return found.group>=0||extendedConflict?found:extended;
 }
 bool due(double now,double after,bool observed,const SignalClocks& clocks)const{
  // The live controller and task checks run in crossStreet. The phase
  // change latches in Slow before vacancy is needed. The simulation
  // clock advances by at most 0.14 s, including during a hitch.
  return now>=after&&(observed||request(now,clocks));
 }
 bool request(double now,const SignalClocks& clocks)const{
  if(group<0)return true;
  // Start slowing during amber. Leave a full green before the
  // next call, even if the last crossing was slow to clear.
  int clock=clocks.forGroup(group);
  return SeoulRoads::lamp(now,clock,phase)==SeoulRoads::Lamp::Amber&&
         SeoulRoads::lamp(now-.85,clock,phase)==SeoulRoads::Lamp::Green;
 }
};
// When an estimated vehicle hold was fitted to a surveyed crosswalk,
// the same registered number connects that exact walk to the vehicle
// movement. Do not select a vehicle approach by nearest distance.
struct WalkAssignment {
 int site=-1,source=-1,edge=-1,group=-1;
 XY p{},normal{};
 double half=0.,width=0.;
 template<class R> bool read(R& reader,int begin,int end){
  int last=site;
  site=reader.i();source=reader.i();edge=reader.i();group=reader.i();
  p={reader.f(),reader.f()};normal={reader.f(),reader.f()};
  half=reader.f();width=reader.f();
  return site>last&&site>=begin&&site<end&&source>=0&&source<Network::crossingRecordCount&&edge>=0&&group>=0&&
         std::isfinite(p.x)&&std::isfinite(p.y)&&std::abs(normal.size2()-1.)<.002&&
         half>=2.4&&half<=26.&&width>=3.1&&width<=11.5;
 }
 WalkClock bind(const Network& net,int index,XY centre,XY u,double span,double extent)const{
  if(index!=site||edge<0||size_t(edge)>=net.links.size()||!net.activeLink(edge)||
     !((centre-p).size2()<=.001*.001&&(u-normal).size2()<=.0001*.0001)||
     !(std::abs(half-span)<.001&&std::abs(width-extent)<.001))return {};
  auto found=net.stopBars.find(edge);
  if(found==net.stopBars.end()||found->second.mark!=Network::firstCrossbar-source)return {};
  const auto& link=net.links[edge];
  if(group<0||size_t(group)>=net.lights.size()||net.nodes[link.b].signal!=group||
     (link.flags&(2|Network::coveredFlag|Network::gradedFlag)))return {};
  return {group,net.phase(group,net.dir(edge))};
 }
};
// Look through the end of the current movement before committing to
// a branch. Reaching the requested distance is insufficient if the next
// corner returns to a recently occupied node (e.g. a small station loop).
// The speculative suffix stays out of the driven itinerary.
template<class Accept>
inline std::vector<int> throughPlan(const Network& graph,int from,unsigned seed,double request,Accept accept){
 constexpr double tail=180.;
 // The walk can exhaust its branch or search budget on any link.
 // Check the complete horizon before trimming off the speculative tail.
 // Returning only the origin asks the spawner or extender to try again.
 for(unsigned attempt=0;attempt<3;++attempt){
  auto plan=graph.cruise(from,seed+attempt*0x9e3779b9u,request+tail,accept,true);
  double total=0.;size_t cut=0;
  for(size_t i=1;i<plan.size();++i){
   total+=graph.links[plan[i]].len;
   if(!cut&&total>=request)cut=i;
  }
  if(!cut||total+.001<request+tail)continue;
  plan.resize(cut+1);
  return plan;
 }
 return {from};
}

struct ThroughRoads {
 std::vector<uint8_t> available;
 bool has(int k)const{return k>=0&&k<int(available.size())&&available[k];}
 void build(const Network& net,const SeoulPilot::Rules& rules){
  // Repeatedly remove *from cruising* approaches with no permitted way out.
  // People still have full access to their destination on a cul-de-sac.
  // Keep a compressed reverse index only during this pass.
  int n=int(net.links.size());
  available.assign(n,0);
  struct To{int edge,previous;};
  std::vector<To> pending;pending.reserve(n*2);
  std::vector<int> count(n),head(n,-1),remove;
  for(int k=0;k<n;k++){
   const auto& e=net.links[k];
   available[k]=rules.accepts(net,k)&&Network::cruiseWidth(e);
  }
  for(int a=0;a<n;a++)if(has(a)){
   net.outgoing(net.links[a].b,[&](int b){
    if(!has(b)||!rules.turn(net,a,b))return;
    int cursor=int(pending.size());
    pending.push_back({a,head[b]});head[b]=cursor;count[a]++;
   });
   if(!count[a])remove.push_back(a);
  }
  while(!remove.empty()){
   int end=remove.back();remove.pop_back();
   available[end]=0;
   for(int it=head[end];it>=0;it=pending[it].previous){
    int a=pending[it].edge;
    if(!--count[a])remove.push_back(a);
   }
  }
 }
};

// Several independently drawn one-way carriageways are closer together than
// their modelled widths, particularly on tight turns. For through traffic,
// merge out of a variant that overlaps an opposing carriageway. Keep the
// original lane geometry for the player, and keep grade-separated roads apart.
inline uint8_t opposingMask(const Network& net,const SeoulPilot::Rules& rules,int k){
 const auto& road=net.links[k];
 auto mapped=[&](int k0){
  return !(rules.properties[k0]&(SeoulPilot::Excluded|SeoulPilot::WrongWay|SeoulPilot::Unverified))&&
         !(net.links[k0].flags&Network::busOnlyFlag);
 };
 if(!(road.flags&8)||road.lanes<2||road.width<5.5||!mapped(k))return 0;
 auto a=net.nodes[road.a].p,b=net.nodes[road.b].p;
 double home=net.lateral(k);
 XY u=net.dir(k);
 uint8_t mask=0;
 net.around((a+b)*.5,road.len*.5+14.,[&](int j){
  if(j==k)return;
  const auto& other=net.links[j];
  if(!(other.flags&8)||((road.flags^other.flags)&(2|32))||other.way==road.way||
     road.a==other.b||road.b==other.a||!mapped(j))return;
  XY v=net.dir(j);
  if(u.dot(v)>-.89)return;
  auto c=net.nodes[other.a].p,d=net.nodes[other.b].p;
  double low=std::max(0.,u.dot(d-a)),high=std::min(road.len,u.dot(c-a));
  if(high-low<.62)return;
  for(double t:{.12,.50,.88}){
   double along=low+t*(high-low);
   auto p=a+u*along;
   double s=std::clamp((p-c).dot(v),0.,other.len);
   double across=u.det(c+v*s-p);
   if(std::abs(across)>road.width*.5+other.width*.5+.25||
      std::abs(net.zAt(k,along)-net.zAt(j,s))>2.15)continue;
   for(unsigned variant=1;variant<=6;variant++){
    double offset=net.lateral(k,variant);
    if(std::abs(offset-home)<.01||std::abs(offset-across)+.42>std::abs(home-across))continue;
    double margin=std::abs(offset-across)-.5*other.width;
    if(margin<.97)mask|=uint8_t(1u<<(variant-1));
   }
  }
 });
 return mask;
}
// Compare road elevations, not the root of the rendered vehicle. A separate
// deck can cross very close in plan view, including at highway interchanges.
inline bool sameSurface(double one,double other,bool coach=false){
 return std::abs(one-other)<(coach?2.8:2.24);
}
struct Body {
 XY p,u;
 double length=2.28,width=.965;
 // Signed separating gap. Positive means two oriented rectangles are disjoint.
 double gap(const Body& other)const{
  XY d=other.p-p;
  double c=std::abs(u.dot(other.u)),s=std::abs(u.det(other.u));
  return std::max({std::abs(d.dot(u))-length-other.length*c-other.width*s,
                   std::abs(u.det(d))-width-other.length*s-other.width*c,
                   std::abs(d.dot(other.u))-other.length-length*c-width*s,
                   std::abs(other.u.det(d))-other.width-length*s-width*c});
 }
};
// Smoothed route samples carry the next link's ID. At Sachon Bridge
// the ID can change before the car has left the measured span. Keep the
// wheel height and obstruction test on the actual incoming deck only
// within its side lines, longitudinal limits and vertical tolerance.
struct DeckExits {
 std::unordered_map<int,std::vector<int>> entries;
 void build(const Network& net){
  entries.clear();
  for(int i=0;i<int(net.links.size());++i){
   const auto& e=net.links[i];
   if(!(e.flags&2)||(e.flags&Network::gradedFlag)||e.len<.1||!net.activeLink(i))continue;
   net.outgoing(e.b,[&](int id){
    const auto& exit=net.links[id];
    if((exit.flags&(2|Network::gradedFlag|Network::coveredFlag))||exit.len<.1||
       !net.movement(i,id)||net.dir(i).dot(net.dir(id))<.82)return;
    entries[id].push_back(i);
   });
  }
 }
 int support(const Network& net,const SeoulRoads::Sample& s)const{
  auto it=entries.find(s.id);
  if(it==entries.end())return s.id;
  auto d=s.p-net.nodes[net.links[s.id].a].p;
  if(d.dot(net.dir(s.id))>0.||d.size2()>12.*12.)return s.id;
  int best=s.id;double cost=1.e6;
  for(int id:it->second){
   const auto& span=net.links[id];auto axis=net.dir(id);
   double along=axis.dot(d)+span.len;
   if(along<0.||along>span.len)continue;
   double side=std::abs(axis.det(d));
   double dz=std::abs(net.zAt(id,along)-s.z);
   if(side>span.width*.5-.98||dz>.75)continue;
   if(side+dz<cost){cost=side+dz;best=id;}
  }
  return best;
 }
};
struct Intent{
 static constexpr int N=15;
 static constexpr double step=1.6;
 XY future[N],axis[N];
 double level[N]{};
 bool hasProfile=false;
 void orient(){
  axis[0]=shape.u;
  for(int i=1;i<N;++i){
   auto v=future[std::min(N-1,i+1)]-future[i-1];
   axis[i]=v.size2()<.01?axis[i-1]:v.unit();
  }
 }
 Body shape;
 double speed=0.,z=0.,end=0.;
 bool active=false;
 void set(Body body,double height,double pace,const SeoulRoads::Path* lane,double s){
  shape=body;speed=std::max(0.,pace);z=height;active=true;
  end=lane?std::min((N-1)*step,lane->length()-s):(N-1)*step;
  future[0]=shape.p;hasProfile=lane!=nullptr;level[0]=height;
  size_t next=0;
  for(int i=1;i<N;i++){
   double ahead=i*step;
   if(lane){const auto sample=lane->scan(s+ahead,next);future[i]=sample.p;level[i]=sample.z;}
   else{future[i]=shape.p+shape.u*ahead;level[i]=height;}
  }
  orient();
 }
};
 // A coach arriving in the kerb lane must not pull alongside the
// rear of a vehicle already lined up to turn across that lane. Check
// the actual swept path. A parallel queue can continue unobstructed.
inline double coachTurnGap(const Body& coach,double height,const Intent& car){
 if(!car.active||!car.hasProfile||!sameSurface(height,car.z,true)||car.speed>5.||
    car.shape.u.dot(coach.u)<.91)return 1.e6;
 XY d=car.shape.p-coach.p;
 double ahead=d.dot(coach.u),side=coach.u.det(d);
 if(ahead<2.||ahead>25.||std::abs(side)>4.65||std::abs(side)<2.35)return 1.e6;
 for(int i=1;i<=8;++i){
  double next=coach.u.det(car.future[i]-coach.p);
  if(std::abs(next)<1.95&&std::abs(next)<std::abs(side)-.95&&
     side*coach.u.det(car.axis[i])<-.31&&sameSurface(height,car.level[i],true))
   return std::max(0.,ahead-coach.length-car.shape.length-1.05);
 }
 return 1.e6;
}
// Interpolate the opponent's predicted path for a low-speed courtesy
// manoeuvre. A partially clear bumper is insufficient at a right-angle turn.
inline bool canPass(const Body& slot,const Intent& other,double margin){
 // end bounds a reservation in time. A stationary car can still have a
 // valid, populated lane forecast. Check its geometry independently.
 if(!other.active||(other.future[6]-other.future[0]).size2()<3.*3.)return false;
 for(int i=0;i<6;i++){
  Body test=other.shape;
  for(int k=0;k<5;k++){
   double t=.2*k;
   test.p=other.future[i]*(1.-t)+other.future[i+1]*t;
   test.u=(other.axis[i]*(1.-t)+other.axis[i+1]*t).unit();
   if(test.gap(slot)<margin)return false;
  }
 }
 return true;
}
// Two stopped cars can each fit past the other, but the forecast of
// both leaving at once can pinch shut on a curve. Only the same
// blocking pair, after a sustained mutual wait side by side, may take
// turns here. Do not release following traffic, opposing lanes or turns.
inline bool parallelWait(const Intent& pilot,const Intent& neighbour,double halted,double otherHalted){
 if(!pilot.active||!neighbour.active||halted<10.||otherHalted<8.||
    std::abs(pilot.speed)>.06||std::abs(neighbour.speed)>.06||
    !sameSurface(pilot.z,neighbour.z)||pilot.shape.u.dot(neighbour.shape.u)<.92)return false;
 const XY d=neighbour.shape.p-pilot.shape.p;
 return std::abs(pilot.shape.u.dot(d))<2.1&&std::abs(pilot.shape.u.det(d))<3.9&&
        canPass(neighbour.shape,pilot,.21)&&canPass(pilot.shape,neighbour,.21);
}
// A pair that is already close while stopped can still separate.
// Consider a small change of yaw only for the other member of a
// stopped pair. Keep the ordinary grant test for all bystanders.
inline bool blocksExit(double separation,double initial,bool paired){
 const double allowance=paired?std::clamp(initial-.026,.135,.18):.18;
 return separation<allowance&&separation<initial+.001;
}
// Only a queued pair that took turns by agreement can use this
// narrower departure. Check the whole exit against the stationary
// rectangle, including the side swept by a changing heading.
inline bool agreedExit(const Intent& leaving,const Intent& waiting){
 return leaving.active&&waiting.active&&sameSurface(leaving.z,waiting.z)&&
        leaving.speed>=0.&&leaving.speed<=1.25&&std::abs(waiting.speed)<.04&&waiting.end<.01&&
        leaving.shape.u.dot(waiting.shape.u)>.55&&
        leaving.shape.gap(waiting.shape)>.135&&canPass(waiting.shape,leaving,.135);
}
// A reservation can still leave a driver blocked by an occupied body.
// For a repeated deadlock, first choose someone who has not just been
// given a turn. Recheck all physical clearances on every update.
struct ClearTurn {
 int slot=-1;
 double space=0.,sinceGrant=0.;
 void consider(int candidate,double swept,double age){
  if(swept<=3.21||age<4.)return;
  if(slot>=0){
   bool fresh=age>=18.,previous=sinceGrant>=18.;
   if(fresh!=previous){if(!fresh)return;}
   // On equal exits alternate grants. A slow light cycle can leave
   // both ages above the freshness threshold at each new green.
   else if(swept<space||(swept==space&&age<=sinceGrant+15.))return;
  }
  slot=candidate;space=swept;sinceGrant=age;
 }
};

// At an unsignalled fork a coach may enter from the opposing stem and
// turn across one of the arriving lanes. Only reserve the approach while
// the coach is committed and the waiting car can still leave a clear path.
// At 6 m/s a driver needs several metres of notice before the bus nose.
inline double oncomingCoach(const Intent& bus,const Intent& car,bool queued=false){
 const double none=1.e6;
 if(!bus.active||!car.active||!car.hasProfile||bus.end<9.5||car.end<3.||
    !sameSurface(bus.z,car.z,true))return none;
 const XY delta=bus.shape.p-car.shape.p;
 if(queued){
  // A side street turning left across a waiting coach can feed a queue
  // indefinitely. Give the coach one clear turn before the next driver
  // commits. Only protect turns entering the opposing lane of this road.
  if(car.shape.u.det(bus.shape.u)<.77||delta.dot(car.shape.u)<.65||
     -delta.dot(bus.shape.u)<5.5||-delta.dot(bus.shape.u)>19.||
     delta.size2()>23.*23.||bus.shape.u.dot(car.axis[7])>-.74||
     bus.shape.u.dot(bus.axis[7])<.93)return none;
 }else if(bus.shape.u.dot(car.shape.u)>-.56||delta.size2()>28.*28.||
    delta.dot(car.shape.u)<7.2||delta.dot(bus.shape.u)>-5.6||
    std::abs(car.shape.u.det(delta))>11.2)return none;
 // Test occupied space along 14.4 m of the coach's actual next curve.
 // A parallel oncoming lane is unaffected. Use a half-step on both paths.
 Body swept[19];int count=0;
 const int steps=std::min(18,int(bus.end/(Intent::step*.5)));
 for(int h=0;h<=steps;h++){
  const int k=h/2;Body b=bus.shape;
  b.p=h%2?(bus.future[k]+bus.future[k+1])*.5:bus.future[k];
  b.u=h%2?(bus.axis[k]+bus.axis[k+1]).unit():bus.axis[k];
  if(b.gap(car.shape)<.18)return none;
  swept[count++]=b;
 }
 for(int h=1;h<=std::min(16,int(car.end/(Intent::step*.5)));h++){
  const int k=h/2;
  if(!sameSurface(bus.z,car.level[k],true))break;
  Body arriving=car.shape;
  arriving.p=h%2?(car.future[k]+car.future[k+1])*.5:car.future[k];
  arriving.u=h%2?(car.axis[k]+car.axis[k+1]).unit():car.axis[k];
  for(int c=0;c<count;++c)if(arriving.gap(swept[c])<.205){
   // A car well past the junction before the bus arrives has priority.
   if(c>10&&c>h+6&&bus.speed<2.&&car.speed>4.5)return none;
   return std::max(0.,h*(Intent::step*.5)-1.12);
  }
 }
 return none;
}
inline bool carClearsTail(const Intent& coach,const Intent& car){
 if(!coach.active||!car.active||coach.speed>.06||car.speed>.06||
    !sameSurface(coach.z,car.z,true)||car.end<9.5||
    (coach.shape.p-car.shape.p).size2()>11.*11.||
    coach.shape.u.dot(car.shape.u)<.68)return false;
 return canPass(coach.shape,car,.22)&&!canPass(car.shape,coach,.22);
}
// If a bus is already within a few metres of a stationary vehicle at a
// junction, let the coach cross only if its entire near-term envelope
// fits. The caller has established a mutual wait. Both curves may fit
// one at a time but intersect while moving. Hold the car's future claim
// and keep its occupied body, including for turns away from the bus.
inline bool coachCrossesFirst(const Intent& coach,const Intent& car){
 if(!coach.active||!car.active||coach.speed>.15||car.speed>.15||
    !sameSurface(coach.z,car.z,true)||coach.end<6.4||
    (coach.shape.p-car.shape.p).size2()>12.*12.||
    std::abs(coach.shape.u.dot(car.shape.u))>.82)return false;
 return canPass(car.shape,coach,.22);
}

// A driver catching a slower car in the inside lane of a paired turn
// needs to pace it before the lane arcs converge. At 45 km/h, waiting
// until the last two samples before the corner leaves no braking room.
// This is a speed advisory. It never grants priority or releases a hold.
inline double turningPace(const Intent& lead,const Intent& other){
 constexpr double free=1.e6;
 if(!lead.active||!other.active||!lead.hasProfile||!other.hasProfile||
    !sameSurface(lead.z,other.z)||lead.end<11.2||other.end<14.||
    other.speed<5.||lead.speed<1.2||lead.speed+.55>other.speed||
    lead.shape.u.dot(other.shape.u)<.953)return free;
 XY d=lead.shape.p-other.shape.p;
 double ahead=other.shape.u.dot(d),side=std::abs(other.shape.u.det(d));
 if(ahead<1.15||ahead>15.5||side<1.85||side>4.55||lead.shape.u.dot(d)<.88)return free;
 // Require two paths bending in the same direction. Crossing streets
 // and opposite-level decks rely on the existing reservation checks.
 double a=lead.shape.u.det(lead.axis[12]),b=other.shape.u.det(other.axis[14]);
 if(a*b<.055||std::abs(a)<.24||std::abs(b)<.12)return free;
 for(int i=3;i<=12&&i*Intent::step<=lead.end;i++){
  auto head=lead.shape;head.p=lead.future[i];head.u=lead.axis[i];
  for(int j=i;j<Intent::N&&j*Intent::step<=other.end;j++){
   if(!sameSurface(lead.level[i],other.level[j])||
      (head.p-other.future[j]).size2()>35.||head.u.dot(other.axis[j])<.62)continue;
   auto trailing=other.shape;trailing.p=other.future[j];trailing.u=other.axis[j];
   if(head.gap(trailing)<.69)return std::max(2.8,lead.speed+.28*(ahead-7.));
  }
 }
 return free;
}
// Two adjacent drivers may need the same strip of pavement to make
// a tight turn. A following car should leave a full car length instead
// of pulling alongside the tail of a slow car already entering the bend.
// Two parallel streams can turn together at a green light. If their
// projected bodies have less than steering tolerance through the bend,
// approach it in staggered order before the rear quarter closes the gap.
inline bool staggerTurn(const Intent& lead,const Intent& other,double& stop){
 if(!lead.hasProfile||!other.hasProfile||lead.end<6.35||other.end<6.35||
    lead.speed>8.||other.speed>10.5||lead.shape.u.dot(other.shape.u)<.88||
    !sameSurface(lead.z,other.z))return false;
 XY offset=lead.shape.p-other.shape.p;
 double ahead=offset.dot(other.shape.u),across=std::abs(other.shape.u.det(offset));
 if(ahead<1.65||ahead>16.||across<1.95||across>4.45||lead.shape.u.dot(offset)<.8)return false;
 // Straight adjacent lanes and turns diverging at a fork do not qualify.
 // On gentler bends, hold only for a close body conflict. At Donggyo
 // junction adjacent through movements can pinch along the same curve.
 double bend=std::min(lead.shape.u.dot(lead.axis[7]),other.shape.u.dot(other.axis[9]));
 if(bend>.988)return false;
 double required=bend>.835?.33:.68;
 for(int i=2;i<=8&&Intent::step*i<=lead.end;i++){
  auto a=lead.shape;a.p=lead.future[i];a.u=lead.axis[i];
  for(int j=i;j<Intent::N&&Intent::step*j<=other.end;j++){
   if(a.u.dot(other.axis[j])<.65||(a.p-other.future[j]).size2()>38.)continue;
   auto b=other.shape;b.p=other.future[j];b.u=other.axis[j];
   if(a.gap(b)>required)continue;
   stop=std::max(0.,ahead-a.length-b.length-1.3);
   return true;
  }
 }
 return false;
}
// A right turn through >106 degrees on an undivided street can put the
// outer front corner over the centre line before the rear axle unwinds.
// Hold an approaching car one vehicle length plus the straightening
// distance ahead of the exit. Do not recall a vehicle already entering,
// and do not reserve an adjacent road or a crossing on another level.
inline bool sweptExit(const Intent& opposing,XY exitPoint,XY exitAxis,double exitLevel,
                      double width,double angle,double toTurn,double length,double& room){
 if(!opposing.active||angle<1.85||angle>2.2||width<5.8||width>7.4||
    toTurn< -6.||toTurn>23.||!sameSurface(opposing.z,exitLevel)||
    opposing.shape.u.dot(exitAxis)>-.974)return false;
 const XY relative=opposing.shape.p-exitPoint;
 const double ahead=relative.dot(exitAxis),side=-exitAxis.det(relative);
 if(side<width*.32||side>width*.64||ahead<4.2||ahead>31.)return false;
 const double reach=length+opposing.shape.length+std::min(4.5,1.48*length);
 const double stop=ahead-reach;
 // Start the hold only if the lead vehicle has room to brake smoothly.
 // Once stopped, keep it at its line until the crossing is clear.
 if(stop<-.65||stop+.72<opposing.speed*.145+opposing.speed*opposing.speed/9.2)return false;
 const int i=std::clamp(int(std::ceil(std::max(0.,stop)/Intent::step)),1,Intent::N-1);
 if(opposing.axis[i].dot(exitAxis)>-.946||
    std::abs(exitAxis.det(opposing.future[i]-opposing.shape.p))>.94||
    !sameSurface(opposing.level[i],exitLevel))return false;
 room=std::max(0.,stop);
 return true;
}
inline bool narrowTurn(const Intent& lead,const Intent& other,double& follow){
 if(lead.end<6.4||other.end<6.4||lead.speed>2.65||other.speed>6.||
    lead.shape.u.dot(other.shape.u)<.935||
    !sameSurface(lead.z,other.z))return false;
 XY d=lead.shape.p-other.shape.p;
 double ahead=d.dot(other.shape.u),across=other.shape.u.det(d);
 if(ahead<2.7||ahead>14.6||std::abs(across)<1.72||std::abs(across)>4.25)return false;
 // Consider a real turn into the neighbouring lane, not a straight
 // queue or cars choosing separate receivers at a junction.
 if(lead.shape.u.det(lead.axis[5])*across>-.72)return false;
 for(int i=2;i<=6&&i*Intent::step<=lead.end;i++){
  auto car=lead.shape;car.p=lead.future[i];car.u=lead.axis[i];
  for(int j=i;j<Intent::N&&j*Intent::step<=other.end;j++){
   if(car.u.dot(other.axis[j])<.54||(car.p-other.future[j]).size2()>32.)continue;
   auto next=other.shape;next.p=other.future[j];next.u=other.axis[j];
   if(car.gap(next)>.23)continue;
   follow=std::max(0.,ahead-lead.shape.length-other.shape.length-1.43);
   return true;
  }
 }
 return false;
}
// A turning vehicle's rear corner can sweep into a parallel lane even
// if it turns AWAY from that lane. A stationary lead may have no forward
// reservation at a crossing. Do not draw level if both forecasts then
// occupy the same lane. Evaluate only during a low-speed approach.
inline bool adjacentSwing(const Intent& lead,const Intent& other,double& hold){
 if(!lead.hasProfile||!other.hasProfile||lead.speed>1.85||other.speed>7.1||
    lead.shape.u.dot(other.shape.u)<.785||!sameSurface(lead.z,other.z))return false;
 XY d=lead.shape.p-other.shape.p;
 if(d.size2()>15.*15.)return false;
 double ahead=other.shape.u.dot(d);
 if(ahead<2.5||ahead>14.4||lead.shape.u.dot(d)<.35)return false;
 double across=std::abs(other.shape.u.det(d));
 if(across<1.63||across>4.6)return false;
 if(lead.shape.u.dot(lead.axis[5])>.947||lead.axis[5].dot(other.axis[7])<.64)return false;
 // Look for an actual conflict as both vehicles enter the bend, not
 // the generic proximity of two separate through lanes.
 for(int i=1;i<=5;i++){
  auto first=lead.shape;first.p=lead.future[i];first.u=lead.axis[i];
  for(int j=i;j<Intent::N;j++){
   if((first.p-other.future[j]).size2()>30.||first.u.dot(other.axis[j])<.57||
      !sameSurface(lead.level[i],other.level[j]))continue;
   auto second=other.shape;second.p=other.future[j];second.u=other.axis[j];
   if(first.gap(second)<.19){
    hold=std::max(0.,ahead-first.length-second.length-1.1);
    return true;
   }
  }
 }
 return false;
}
// A tight right or left turn can swing across a stopped car between
// the coarse reservation samples. Check the actual curved centre line
// before entering and wait one car length back if the rear will pinch.
inline bool waitOutsideBend(const Intent& turning,const Intent& stopped,
                            const SeoulRoads::Path& lane,double at,double& hold){
 if(!turning.active||!stopped.active||!turning.hasProfile||turning.speed>8.||
    stopped.speed>.23||!sameSurface(turning.z,stopped.z))return false;
 XY separation=stopped.shape.p-turning.shape.p;
 double toward=turning.shape.u.dot(separation);
 if(toward<=.5||separation.size2()>16.*16.||
    std::abs(turning.shape.u.dot(stopped.shape.u))>.91||
    turning.shape.u.dot(turning.axis[7])>.94)return false;
 const double distance=std::min(12.,lane.length()-at);
 const double reach=std::hypot(turning.shape.length,turning.shape.width)+
                     std::hypot(stopped.shape.length,stopped.shape.width)+.32;
 for(double s=std::max(.2,toward-reach);s<=distance;s+=.25){
  auto nose=turning.shape;
  nose.p=lane.at(at+s).p;
  if((nose.p-stopped.shape.p).size2()>reach*reach)continue;
  nose.u=lane.heading(at+s);
  if(nose.gap(stopped.shape)<.32){
   hold=std::max(0.,s-4.95);
   return true;
  }
 }
 return false;
}
// A neighbour waiting at a red light is about to accelerate into
// the next lane section. Do not treat it as a stationary obstruction
// when planning a low-speed pass, even if the player has a green.
inline bool queuedAtSignal(const Body& player,const Body& waiting,int cause){
 if(cause!=-3||player.u.dot(waiting.u)<.72)return false;
 XY d=waiting.p-player.p;
 const double forward=player.u.dot(d);
 return forward>=-2.2&&forward<=12.&&std::abs(player.u.det(d))<=4.5;
}
// Reject traffic starts inside the protected approach. A route that begins
// after a measured line can otherwise acquire the far-side pole as its
// first red light and stop halfway across a split intersection.
inline bool entersPastStop(const Network& net,const std::vector<int>& path,double along){
 double ahead=-along;
 for(int k:path){
  const auto& e=net.links[k];
  const auto& a=net.nodes[e.a];
  if(ahead<=0.&&a.signal>=0&&ahead>-6.)return true;
  ahead+=e.len;
  if(ahead>Network::maxHoldMetres+4.99)break;
  if(net.nodes[e.b].signal>=0)return ahead<=net.barDistance(k)+SeoulRoads::MotorStop;
 }
 return false;
}

// A green approach does not have priority over traffic still clearing
// the previous phase. Use the path's actual signal stop, including the
// lane-specific setback. A bus pole without a stripe is a point inside
// the junction, so it uses the same setback as its service controller.
// A crossing can be a few metres downstream of the signal line. When
// pedestrians close it, stop at the first line while that is still
// possible. Otherwise a driver can straddle the line for a whole phase,
// then move off into a red light when the last pedestrian steps clear.
// Distances refer to the vehicle reference point after bumper offsets.
inline bool waitAtStripe(double toBar,double pedestrianLimit,double speed){
 // Prefer an earlier line only if we can still reach it under ordinary
 // braking. A late crossing request retains the actual pedestrian limit.
 double v=std::max(0.,speed);
 return toBar>=-.05&&toBar<52.&&pedestrianLimit>=toBar&&pedestrianLimit<=toBar+9.5&&
        std::max(0.,toBar)>=v*v/7.;
}
// Commit a feasible stop once. As a vehicle brakes, its remaining gap
// and speed change independently. Rechecking the original feasibility
// test at every step can release the stop before the crossing is clear.
// Track one specific approach. A new route, an empty crossing or a
// superseding signal ends the hold. Reading telemetry cannot advance it.
struct StripeHold {
 int group=-1,phase=-1,mark=-1;
 double station=0.;
 bool held()const{return group>=0;}
 // A pedestrian may arrive too late for a stop at the earlier traffic
 // bar. A car that stopped immediately beyond it can still be well
 // outside the intersection. Hold that same light until it next allows
 // entry. Never stop moving traffic across the box.
 // Lacking a surveyed phase is different from another arm's phase.
 // The active crossing has already limited this car's path. Only use
 // its geometry for a red hold if it is controlled, across our lane,
 // before the junction, and the car has not entered its paint. Do not
 // project the waiting area itself across the adjoining carriageway.
 static bool atUnboundStripe(WalkClock clock,bool controlled,double x,double y,double dx,double dy,
                             double half,double width){
  if(clock.group>=0||!controlled||!(std::abs(dx)>=.8&&width>=3.1))return false;
  const double metres=-x/dx;
  return metres>=2.3+width*.5&&metres<=10.&&std::abs(y+dy*metres)<=half;
 }
 // Keep the current minimum and its owner together. A tie between
 // different stripes cannot acquire an unrelated red-light latch.
 struct Limit {
  double gap=1.e6;
  WalkClock clock{};
  bool unbound=false;
  void consider(double candidate,WalkClock requestClock,bool controlled,double x,double y,double dx,double dy,
                double half,double width){
   if(candidate<gap){
    gap=candidate;clock=requestClock;
    unbound=gap<=.60&&atUnboundStripe(requestClock,controlled,x,y,dx,dy,half,width);
   }else if(candidate==gap){
    if(clock.group!=requestClock.group||clock.phase!=requestClock.phase)clock={};
    unbound=false;
   }
  }
 };
 // Return the reason used by the queue, or zero to release the latch.
 // Only an active pedestrian on this specific approach may initiate it.
 // A queued leader, unrelated stripe or a stale light cannot do so.
 int afterLine(const SeoulRoads::Stop& pole,double gap,double walk,double speed,double ahead,
               WalkClock stripe,SeoulRoads::Lamp lamp,bool ourStripe=false)const{
  if(pole.group<0||gap>=0.||gap< -1.5||ahead<12.||ahead>48.||std::abs(speed)>.10)return 0;
  const bool same=held()&&group==pole.group&&phase==pole.phase&&mark==pole.mark&&
                  std::abs(pole.s-station)<.01;
  const bool ours=stripe.group<0?ourStripe:(stripe.group==pole.group&&stripe.phase==pole.phase);
  if(walk<=.60&&ours&&(!held()||same))return -2;
  return same&&lamp!=SeoulRoads::Lamp::Green?-3:0;
 }
 StripeHold next(const SeoulRoads::Stop& pole,double gap,double pedestrians,double speed)const{
  bool same=held()&&group==pole.group&&phase==pole.phase&&mark==pole.mark&&
            std::abs(pole.s-station)<.01;
  if(!waitAtStripe(gap,pedestrians,same?0.:speed))return {};
  return {pole.group,pole.phase,pole.mark,pole.s};
 }
 // A green can last only a fraction of a second after a walk phase.
 // The vehicle then stops inside the extra queuing buffer, with its
 // front bumper still behind the signal. On the following green it can
 // still yield in place. Never tell a driver already crossing to stop.
 StripeHold motor(const SeoulRoads::Stop& pole,double distance,double pedestrians,double speed)const{
  double remaining=distance-SeoulRoads::MotorStop;
  if(remaining<0.&&distance>=SeoulRoads::DriverStop&&speed<=.1)
   return next(pole,0.,pedestrians,0.);
  return next(pole,remaining,pedestrians,speed);
 }
};
inline void limitCoach(double gap,int reason,double& limit,int& block){
 double distance=std::max(0.,gap);
 if(distance<limit||(distance==limit&&reason==-4)){limit=distance;block=reason;}
}
struct JunctionPass {
 int group=-1,phase=-1;
 double toLine=0.;
 bool inside=false;
};
// A human driving without GPS has no future stop list. Only claim
// the centre of the box in front of a conflicting approach. A hold on
// another deck is ruled out by holdForCrossTraffic below.
inline JunctionPass insideByPosition(const Network& net,int group,const Intent& driver){
 if(group<0||group>=int(net.lights.size())||!driver.active)return {};
 XY d=driver.shape.p-net.lights[group].p;
 double along=driver.shape.u.dot(d);
 if(along< -7.5||along>driver.shape.length+6.||std::abs(driver.shape.u.det(d))>8.)return {};
 return {group,net.phase(group,driver.shape.u),0.,true};
}
// The controller's reference point can sit at the first of several
// intersections. A car can have cleared that reference and still be
// crossing a second carriageway at the same signal. Use only vertices
// on the car's own path, never an unrelated approach to this group.
inline bool occupiesBox(const Network& net,const SeoulRoads::Path& path,double s,
                        const Intent& who,int group){
 const double exit=who.shape.length+8.;
 auto inside=[&](XY centre){
  XY d=who.shape.p-centre;
  return d.size2()<=29.*29.&&d.dot(who.shape.u)<exit;
 };
 if(inside(net.lights[group].p))return true;
 int edge=path.at(s).id;
 if(edge<0||edge>=int(net.links.size()))return false;
 const auto& arc=net.links[edge];
 for(int k:{arc.a,arc.b}){
  const auto& node=net.nodes[k];
  if(node.signal==group&&inside(node.p))return true;
 }
 return false;
}
struct JunctionWindow {
 JunctionPass entry,occupied;
 void observe(const Network& net,const SeoulRoads::Path& path,double s,const Intent& who,bool coach=false,double nose=0.){
  if(!who.active||path.track.empty())return;
  auto i=std::lower_bound(path.stops.begin(),path.stops.end(),s-67.,
                         [](const auto& stop,double q){return stop.s<q;});
  for(;i!=path.stops.end()&&i->s<s+42.;++i){
   const int group=i->group;
   if(group<0||group>=int(net.lights.size()))continue;
   // Reserve the same stopping place that the individual controller
   // uses. Otherwise an NPC given a green behind a crossing can creep
   // two metres forward, leaving the junction guard before the vehicle
   // from the previous phase (or its pedestrians) have cleared.
   const double limit=coach?net.coachFront(*i):nose>0.?nose:who.shape.length+.62;
   const double gap=i->s-s-limit;
   if(gap>=-.10){
    // A repeated stop in a split intersection is not a second
    // admission. The driver already in that box needs room to exit.
    if(occupied.group==group)continue;
    entry={group,i->phase,std::max(0.,gap),false};break;
   }
   // A driver who has already crossed cannot stop across the next
   // stream. Stop reserving the box once the rear clears the centre.
   if(occupiesBox(net,path,s,who,group))
    occupied={group,i->phase,0.,true};
  }
 }
};
// A vehicle waiting for people on the exit crossing still occupies
// the box. At a signal change, do not admit the perpendicular queue
// just because the walk interval lasted over three seconds. Limit the
// extra hold to the centre, excluding cars before their own crossing.
inline bool preservePassage(const Network& net,const JunctionPass& passage,const Intent& who,
                              int reason,double stationary){
 if(stationary<=3.)return true;
 if((reason!=-2&&reason!=-9)||!who.active||!passage.inside||
    passage.group<0||passage.group>=int(net.lights.size()))return false;
 auto d=who.shape.p-net.lights[passage.group].p;
 return d.size2()<=14.*14.&&d.dot(who.shape.u)>-7.;
}
inline bool holdForCrossTraffic(const Intent& incoming,const JunctionPass& approach,
                               const Intent& leaving,const JunctionPass& passage){
 if(approach.group<0||approach.group!=passage.group||!passage.inside||
    approach.phase==passage.phase||std::abs(incoming.shape.u.dot(leaving.shape.u))>.78||
    (incoming.shape.p-leaving.shape.p).size2()>42.*42.||!sameSurface(incoming.z,leaving.z,true))return false;
 // Do not interlock adjacent intersections, nor stop a vehicle already
 // committed to the gap at speed. Physical overlap guards still apply.
 return approach.toLine+.55>=incoming.speed*incoming.speed/10.;
}

// A car stopped for a pedestrian at the far exit can be fully past
// the arriving lane. Only remove the intersection-wide hold when the
// rear of that car is beyond every point of the known through path.
// The test is linear per segment. The circumscribed vehicle radius
// includes the nose at all bearings, even between the path vertices.
// Pairwise reservations, pedestrian checks and signal holds still run.
inline bool rearBeyondRoute(const Intent& arriving,const SeoulRoads::Path& path,double at,
                            const Intent& leaving,int reason,double still){
 if(reason!=-2||!(still>3.)||!arriving.active||!leaving.active||!arriving.hasProfile||
    !(leaving.speed<.11)||!(at>=0.)||path.track.size()<2)return false;
 const Body& a=arriving.shape;
 const Body& b=leaving.shape;
 const double ahead=(b.p-a.p).dot(a.u);
 if(!(ahead>0.&&ahead<42.)||!(std::abs(a.u.dot(b.u))<.42))return false;
 // Check well past the crossing. Do not use a truncated preview or
 // presume an approaching turn continues straight through the light.
 const double end=at+ahead+16.;
 if(!(end<=path.length()))return false;
 const double room=b.length+std::hypot(a.length,a.width)+2.0;
 auto clear=[&](XY p){return (b.p-p).dot(b.u)>room;};
 if(!clear(a.p)||!clear(path.at(at).p))return false;
 for(size_t i=path.upper(at);i<path.track.size()&&path.track[i].s<end;++i)
  if(!clear(path.track[i].p))return false;
 auto exit=path.at(end).p;
 return clear(exit)&&(exit-b.p).dot(a.u)>11.;
}

// A stopped queue has one front vehicle. The car behind it cannot
// also request an opening across the intersection. Retain the actual
// body and following-distance checks, and release the forecast only.
inline bool stackedBehind(const Intent& waiting,const Intent& front){
 if(!waiting.active||!front.active||!waiting.hasProfile||
    waiting.speed>.1||front.speed>.1||!sameSurface(waiting.z,front.z)||
    waiting.shape.u.dot(front.shape.u)<.945)return false;
 const XY d=front.shape.p-waiting.shape.p;
 const double ahead=waiting.shape.u.dot(d);
 if(ahead<=2.5||ahead>9.5||std::abs(waiting.shape.u.det(d))>1.4||
    std::abs(front.shape.u.det(d))>1.5)return false;
 return !canPass(front.shape,waiting,.28);
}
// Leave a gap in a slow continuous queue for a driver waiting to
// cross it. Reserve only before the conflicting footprints overlap.
// The waiting driver still observes the actual car and the signal.
inline bool leaveGap(const Intent& priority,const Intent& joining,double& hold){
 if(!priority.active||!joining.active||!priority.hasProfile||!joining.hasProfile||
    priority.speed>2.6||joining.speed>7.2||!sameSurface(priority.z,joining.z))return false;
 XY d=joining.shape.p-priority.shape.p;
 if(d.size2()>26.*26.||d.dot(joining.shape.u)>-2.1||
    std::abs(priority.shape.u.dot(joining.shape.u))>.67||
    !canPass(joining.shape,priority,.52))return false;
 for(int j=1;j<10;++j){
  auto coming=joining.shape;
  coming.p=joining.future[j];coming.u=joining.axis[j];
  if(!canPass(coming,priority,.48)){
   // A reservation is renewed several times per second. Quantising the
   // remaining distance to 1.6 m let it jump from 1.9 m to 0.3 m in
   // one frame. The braking test then withdrew the invitation entirely.
   // Refine the collision interval before computing a stop line. Judge
   // stopping distance at the actual protected envelope, so a following
   // driver can keep braking as the comfort buffer runs out.
   double before=0.,after=1.;
   for(int k=0;k<5;++k){
    const double t=(before+after)*.5;
    coming.p=joining.future[j-1]*(1.-t)+joining.future[j]*t;
    coming.u=(joining.axis[j-1]*(1.-t)+joining.axis[j]*t).unit();
    if(canPass(coming,priority,.52))before=t;else after=t;
   }
   const double safe=(j-1+before)*Intent::step;
   if(safe+.15<joining.speed*joining.speed/6.5)return false;
   hold=std::max(0.,safe-2.24);
   return true;
  }
 }
 return false;
}

struct Hold {
 int by=-1;
 double gap=1.e6;
 void consume(double advance){
  if(by>=0&&advance>0.)gap=std::max(0.,gap-advance);
 }
 void set(double distance,int who){
  if(distance<gap){gap=std::max(0.,distance);by=who;}
 }
};
// Reserve the rear overhang of a car that is about to turn. On a curved
// approach two cars may still fit side by side at red but cannot both
// leave on green. Only hold the following car as it closes the gap.
inline XY rollingHeading(XY from,XY target,double travel){
 if(travel<=0.)return from;
 constexpr double radius=4.65;
 const double maxYaw=travel/radius;
 const double change=std::atan2(from.det(target),from.dot(target));
 if(std::abs(change)<=maxYaw)return target;
 const double t=std::copysign(maxYaw,change);
 return {from.x*std::cos(t)-from.y*std::sin(t),from.y*std::cos(t)+from.x*std::sin(t)};
}
// At a skew merge the back of the leading car may swing into the
// corner of its stationary neighbour on the first steering input.
// Allow the car to roll straight first only when this improves clearance.
// The selected pose is still tested against every body in the scene.
inline bool leaveStraight(const Body& prior,const Body& next,const Body& neighbour){
 const XY travel=next.p-prior.p,d=neighbour.p-prior.p;
 if(prior.u.dot(d)>-2.8||prior.u.dot(neighbour.u)<.82||
    travel.dot(prior.u)<=0.||travel.size2()>.14*.14||
    std::abs(prior.u.det(travel))>.09*travel.dot(prior.u))return false;
 const double gap=prior.gap(neighbour);
 if(gap<.045||gap>.11||next.gap(neighbour)>=.045)return false;
 auto straight=next;straight.u=prior.u;
 return straight.gap(neighbour)>gap+1.e-6;
}
// A smoothed look-ahead can face the *next* lane while the centre is
// still moving down the approach. At a stopped skew merge use the
// current segment for the first steering input if (and only if) it
// increases clearance at the rear quarter. Every other guard still
// checks the steered body before a driver may move.
inline bool followApproach(const Body& prior,Body& next,const Body& rear,double distance){
 const XY delta=next.p-prior.p,offset=rear.p-prior.p;
 if(distance<=0.||distance>.14||delta.size2()<1.e-12||
    prior.u.dot(offset)>-2.8||prior.u.dot(rear.u)<.8)return false;
 const double gap=prior.gap(rear);
 if(gap<.045||gap>.115||next.gap(rear)>=gap-1.e-6)return false;
 const XY motion=delta.unit();
 if(motion.dot(prior.u)<.80||motion.dot(rear.u)<.99)return false;
 Body steered=next;
 steered.u=rollingHeading(prior.u,motion,distance);
 if(steered.gap(rear)<=gap+1.e-6)return false;
 next.u=steered.u;
 return true;
}
// A short edge transition may rotate the lead car's rear bumper before
// the first coarse forecast sample. Check its lane at close intervals
// only while closing in on a very near, diagonally adjacent motor.
template<class Sample>
inline bool closingCorner(const Body& prior,const Body& next,const Body& lead,double speed,Sample sample){
 const XY offset=lead.p-prior.p;
 const double ahead=prior.u.dot(offset),side=std::abs(prior.u.det(offset));
 if(ahead<2.2||ahead>6.2||side<1.45||side>3.08||speed>4.8||prior.u.dot(lead.u)<.86)return false;
 for(int i=1;i<=14;i++){
  const auto arc=sample(i*.09);
  const double gap=next.gap(arc);
  if(gap<.26&&gap<prior.gap(arc)-1.e-6)return true;
 }
 return false;
}
inline bool tailSwing(const Body& prior,const Body& next,const Intent& lead){
 if(!lead.active||!lead.hasProfile||lead.speed>5.||prior.u.dot(lead.shape.u)<.73)return false;
 XY offset=lead.shape.p-prior.p;
 double ahead=prior.u.dot(offset);
 if(ahead<.55||ahead>6.)return false;
 double lateral=lead.shape.u.det(offset);
 if(std::abs(lateral)>4.12||std::abs(lateral)<1.62)return false;
 for(int i=1;i<=4;++i){
  if(lead.shape.u.det(lead.axis[i])*lateral<.23)continue;
  Body arc=lead.shape;arc.p=lead.future[i];arc.u=lead.axis[i];
  double gap=next.gap(arc);
  if(gap<.31&&gap<prior.gap(arc)-1.e-5)return true;
 }
 return false;
}
// A motor merging diagonally toward a slow or stopped car can close
// the last half metre in one frame. Reserve the same corner clearance
// as for a shallow merge, only on the converging side. Do not hold a
// crossing driver moving away, or one already beyond the merging car's rear bumper.
inline double approachGap(const Body& next,const Body& driver,bool slow,bool forward){
 constexpr double hard=.045;
 if(!slow||!forward)return hard;
 auto d=driver.p-next.p;
 const double dot=next.u.dot(driver.u),side=driver.u.det(d),angle=driver.u.det(next.u);
 const double behind=d.dot(driver.u);
 if(dot>.55){if(behind<=-1.75)return hard;}
 else if(dot<=.25||behind<=-next.length-.68||!(angle*side>0.)||next.u.dot(d)<=0.)return hard;
 return .34+.34*std::abs(angle);
}
// Oblique merges can be closer than the normal reservation's sample
// spacing. Protect the leading vehicle's rear quarter while the other
// advances. Only one party has the other in front, so the car clearing
// the junction can still roll away. Never reduce the hard body margin.
inline double mergeGap(const Body& next,const Body& lead,double speed){
 const auto delta=lead.p-next.p;
 const double angle=next.u.dot(lead.u),ahead=next.u.dot(delta);
 if(speed>4.8||angle<=.25||angle>=.73||ahead<1.7||
    ahead<=-lead.u.dot(delta)+.22)return .045;
 // On a curved merge the branch tangent can already be aligned with
 // the back corner of the through car. Its centre is then less than
 // a half-car width to the side, although the two noses are still at
 // a pronounced angle. Keep space for the through car to straighten.
 return std::min(.49,approachGap(next,lead,true,true));
}
// Reserve the short area where two future paths actually overlap. Vehicles
// already traversing it have priority. Never stop both drivers for a tie.
inline void reserve(int j,const Intent& a,Hold& ah,int k,const Intent& b,Hold& bh){
 XY d=b.shape.p-a.shape.p;
 if(d.size2()>37.*37.)return;
 const double dot=a.shape.u.dot(b.shape.u);
 const bool together=sameSurface(a.z,b.z,a.shape.length>3.||b.shape.length>3.);
 // Two ramps can converge before their current wheel heights coincide.
 // Reserve only the footprint where the surfaces also converge. A road
 // that continues across a different level has no such conflict.
 if(!together&&(!a.hasProfile||!b.hasProfile||dot<.62||std::abs(a.z-b.z)>5.85))return;
 const double ahead=d.dot(a.shape.u),behind=d.dot(b.shape.u);
 if(together&&dot>.973&&std::abs(a.shape.u.det(d))<1.76&&std::abs(b.shape.u.det(d))<1.76)return;
 if(dot<.4&&(ahead< -5.2||behind>5.2))return;
 if(a.speed<.1&&b.speed<.1&&d.size2()>17.*17.)return;
 XY left=a.future[Intent::N-1]-a.future[0],right=b.future[Intent::N-1]-b.future[0];
 double c=a.shape.u.det(d),f=a.shape.u.det(d+right);
 if(std::abs(dot)>.993&&std::abs(a.shape.u.det(left))<.24&&std::abs(b.shape.u.det(right))<.24&&
    c*f>0.&&std::min(std::abs(c),std::abs(f))>a.shape.width+b.shape.width+.68)return;
 // Find each path's independent entry into the shared footprint. Test the
 // full rectangles for angled crossings and a coach's tail during a merge.
 int ia=Intent::N,ib=Intent::N;
 double radius=std::hypot(a.shape.length,a.shape.width)+std::hypot(b.shape.length,b.shape.width)+.21;
 for(int i=0;i<Intent::N&&i*Intent::step<=a.end+.01;i++){
  XY delta=b.shape.p-a.future[i];
  if(delta.size2()>31.*31.)continue;
  if(std::abs(b.shape.u.det(delta))>radius+.75&&std::abs(b.shape.u.det(right))<.3&&b.shape.u.dot(right)>21.)continue;
  for(int l=0;l<Intent::N&&l*Intent::step<=b.end+.01;l++){
   if(i>=ia&&l>=ib)break;
   if((a.future[i]-b.future[l]).size2()>radius*radius)continue;
   if(!together&&!sameSurface(a.level[i],b.level[l]))continue;
   Body ka=a.shape,kb=b.shape;
   ka.p=a.future[i];kb.p=b.future[l];ka.u=a.axis[i];kb.u=b.axis[l];
   if(ka.gap(kb)<.15){ia=std::min(ia,i);ib=std::min(ib,l);break;}
  }
  if(!ib&&ia<Intent::N)break;
 }
 if(ia==Intent::N)return;
 double u=ia*Intent::step,v=ib*Intent::step;
 // Never tell a driver who is already inside the crossing to stop to let
 // another one enter. The moving collision checks remain in force.
 if(!ia&&!ib)return;
 bool leading;
 if(!ia||!ib)leading=!ia;
 else if(dot>.63&&std::abs(ahead+behind)>3.)leading=ahead+behind<0.;
 else{
  double ta=u/std::max(2.1,a.speed),tb=v/std::max(2.1,b.speed);
  double window=2.05+(a.shape.length+b.shape.length-4.56)*.23;
  if(std::abs(ta-tb)>window&&std::min(u,v)>8.)return;
  leading=ta<tb-.24||(std::abs(ta-tb)<=.24&&j<k);
 }
 if(leading)bh.set(v-2.33,j);
 else ah.set(u-2.33,k);
}
} // namespace SeoulFlow
